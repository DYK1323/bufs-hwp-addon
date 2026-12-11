// Modeless terminology UI. The owner and callbacks are supplied by the HWP
// integration layer; this window never retains the action's CHwpObject&.
#include "native_terminology.h"
#include <commctrl.h>
#include <string>
#include <vector>
#include <algorithm>
#include <climits>

struct NativeTerminologyUiResult {
 std::wstring source;
 std::wstring context;
 long page = 0; // 0 means unavailable.
 size_t token = 0;
 std::wstring preferred;
 size_t contextOffset = std::wstring::npos; // Offset of this occurrence in context.
};

struct NativeTerminologyUiCallbacks {
 void* context = nullptr;
 bool (*load)(void*, std::vector<NativeTerminologyGroup>&, std::wstring&) = nullptr;
 bool (*save)(void*, const std::vector<NativeTerminologyGroup>&, std::wstring&) = nullptr;
 bool (*search)(void*, const std::vector<NativeTerminologyGroup>&, std::vector<NativeTerminologyUiResult>&, std::wstring&) = nullptr;
 bool (*move)(void*, size_t, std::wstring&) = nullptr;
 void (*invalidate)(void*) = nullptr;
 void (*destroy)(void*) = nullptr;
};

namespace {
constexpr wchar_t terminologyUiClass[] = L"BUFSTerminologyAssistant";
enum { TermTabs=2100,TermGroupList,TermPreferred,TermSources,TermNew,TermSave,TermDelete,
 TermSearchGroup,TermSearch,TermFilter,TermResults,TermStatus };

struct TerminologyUiState {
 NativeTerminologyUiCallbacks callbacks;
 std::vector<NativeTerminologyGroup> groups;
 std::vector<NativeTerminologyUiResult> hits;
 std::vector<size_t> visibleHits;
 HWND window=nullptr,tabs=nullptr,groupList=nullptr,preferred=nullptr,sources=nullptr;
 HWND searchGroup=nullptr,filter=nullptr,results=nullptr,contextView=nullptr,status=nullptr;
 std::vector<HWND> dictionaryControls,searchControls;
 int editing=-1;
 bool storeReady=false,showingResults=false,resultsValid=false;
 unsigned long activationSerial=0;
 bool* creationAccepted=nullptr;
};
HWND terminologyUiWindow=nullptr;

std::wstring terminologyUiText(HWND h) {
 int n=GetWindowTextLengthW(h);std::wstring text(static_cast<size_t>(n)+1,L'\0');
 int copied=GetWindowTextW(h,&text[0],n+1);text.resize(static_cast<size_t>((std::max)(0,copied)));return text;
}
HWND terminologyUiControl(HWND parent,const wchar_t* cls,const wchar_t* text,DWORD style,
                          int x,int y,int w,int h,int id=0,DWORD ex=0){
 HWND result=CreateWindowExW(ex,cls,text,WS_CHILD|WS_VISIBLE|style,x,y,w,h,parent,
                             reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
 if(result)SendMessageW(result,WM_SETFONT,reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)),TRUE);
 return result;
}
void terminologyUiMessage(HWND parent,const std::wstring& message){
 MessageBoxW(parent,message.empty()?L"작업을 완료하지 못했습니다.":message.c_str(),L"용어통일 도우미",MB_OK|MB_ICONWARNING);
}
void terminologyUiStatus(TerminologyUiState& s,const std::wstring& text){SetWindowTextW(s.status,text.c_str());}
void terminologyUiClearHits(TerminologyUiState& s){
 if(s.resultsValid && s.callbacks.invalidate)s.callbacks.invalidate(s.callbacks.context);
 s.hits.clear();s.visibleHits.clear();s.resultsValid=false;SendMessageW(s.results,LB_RESETCONTENT,0,0);
 if(s.contextView)SetWindowTextW(s.contextView,L"");
 SendMessageW(s.filter,CB_RESETCONTENT,0,0);
}
std::vector<std::wstring> terminologyUiLines(const std::wstring& input){
 std::vector<std::wstring> lines;size_t start=0;
 while(start<=input.size()){
  size_t end=input.find_first_of(L"\r\n",start);if(end==std::wstring::npos)end=input.size();
  auto line=input.substr(start,end-start);if(!NativeTerminologyBlank(line))lines.push_back(line);
  if(end==input.size())break;start=end+1;if(input[end]==L'\r'&&start<input.size()&&input[start]==L'\n')++start;
 }
 return lines;
}
void terminologyUiEditor(TerminologyUiState& s,int index){
 s.editing=index;std::wstring preferred,sources;
 if(index>=0 && index<static_cast<int>(s.groups.size())){
  const auto& group=s.groups[static_cast<size_t>(index)];preferred=group.preferred;
  for(const auto& term:group.sources){if(!sources.empty())sources+=L"\r\n";sources+=term;}
 }
 SetWindowTextW(s.preferred,preferred.c_str());SetWindowTextW(s.sources,sources.c_str());
}
void terminologyUiRefreshGroups(TerminologyUiState& s,int selected){
 SendMessageW(s.groupList,LB_RESETCONTENT,0,0);SendMessageW(s.searchGroup,CB_RESETCONTENT,0,0);
 SendMessageW(s.searchGroup,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"전체 권장 용어"));
 for(const auto& group:s.groups){SendMessageW(s.groupList,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(group.preferred.c_str()));
  SendMessageW(s.searchGroup,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(group.preferred.c_str()));}
 if(selected>=0 && selected<static_cast<int>(s.groups.size())){
  SendMessageW(s.groupList,LB_SETCURSEL,selected,0);
 }
 SendMessageW(s.searchGroup,CB_SETCURSEL,0,0);
 terminologyUiEditor(s,selected);
}
void terminologyUiSwitchTab(TerminologyUiState& s){
 const bool first=TabCtrl_GetCurSel(s.tabs)==1;
 for(HWND h:s.dictionaryControls)ShowWindow(h,first?SW_SHOW:SW_HIDE);
 for(HWND h:s.searchControls)ShowWindow(h,first?SW_HIDE:SW_SHOW);
}
struct TerminologyUiSnippet { std::wstring text; size_t highlight=std::wstring::npos; size_t length=0; };
TerminologyUiSnippet terminologyUiSnippet(const NativeTerminologyUiResult& hit) {
 TerminologyUiSnippet snippet;
 size_t found=hit.contextOffset;
 if(found==std::wstring::npos || found>hit.context.size() || hit.context.compare(found,hit.source.size(),hit.source)!=0)
  found=hit.context.find(hit.source);
 size_t start=0, end=hit.context.size();
 if(found!=std::wstring::npos) {
  start=found>90?found-90:0;
  end=(std::min)(hit.context.size(),found+hit.source.size()+90);
  if(start>0 && start<hit.context.size() && hit.context[start]>=0xdc00 && hit.context[start]<=0xdfff)--start;
  if(end<hit.context.size() && end>0 && hit.context[end]>=0xdc00 && hit.context[end]<=0xdfff)++end;
 }
 std::wstring page=hit.page>0?std::to_wstring(hit.page)+L"?  ":L"? ?? ??  ";
 snippet.text=page+(start?L"?":L"")+hit.context.substr(start,end-start)+(end<hit.context.size()?L"?":L"");
 if(found!=std::wstring::npos){snippet.highlight=page.size()+(start?1:0)+found-start;snippet.length=hit.source.size();}
 return snippet;
}
struct TerminologyUiLine { size_t start,length; };
std::vector<TerminologyUiLine> terminologyUiWrap(HDC dc,const std::wstring& text,int width) {
 std::vector<TerminologyUiLine> lines;size_t pos=0;
 while(pos<text.size()) {
  size_t boundary=text.find_first_of(L"\r\n",pos);if(boundary==std::wstring::npos)boundary=text.size();
  if(boundary==pos){lines.push_back({pos,0});++pos;if(pos<text.size()&&text[pos-1]==L'\r'&&text[pos]==L'\n')++pos;continue;}
  int count=static_cast<int>((std::min)(boundary-pos,static_cast<size_t>(INT_MAX))),fit=0;SIZE size={};
  if(!GetTextExtentExPointW(dc,text.data()+pos,count,(std::max)(1,width),&fit,nullptr,&size)||fit<=0)fit=1;
  if(static_cast<size_t>(fit)<boundary-pos && text[pos+fit]>=0xdc00 && text[pos+fit]<=0xdfff) {if(fit>1)--fit;else ++fit;}
  lines.push_back({pos,static_cast<size_t>(fit)});pos+=static_cast<size_t>(fit);
  if(pos==boundary && pos<text.size()){++pos;if(pos<text.size()&&text[pos-1]==L'\r'&&text[pos]==L'\n')++pos;}
 }
 if(lines.empty())lines.push_back({0,0});return lines;
}
int terminologyUiItemHeight(HWND list,const NativeTerminologyUiResult& hit) {
 HDC dc=GetDC(list);if(!dc)return 60;HFONT font=reinterpret_cast<HFONT>(SendMessageW(list,WM_GETFONT,0,0));HGDIOBJ old=font?SelectObject(dc,font):nullptr;
 RECT rc={};GetClientRect(list,&rc);TEXTMETRICW metrics={};GetTextMetricsW(dc,&metrics);
 auto lines=terminologyUiWrap(dc,terminologyUiSnippet(hit).text,(std::max)(1,static_cast<int>(rc.right-rc.left-14)));
 int height=(std::min)(250,static_cast<int>(lines.size())*(static_cast<int>(metrics.tmHeight)+2)+12);
 if(old)SelectObject(dc,old);ReleaseDC(list,dc);return (std::max)(28,height);
}
void terminologyUiRenderHits(TerminologyUiState& s){
 const bool wasShowing=s.showingResults;s.showingResults=true;
 SendMessageW(s.results,LB_RESETCONTENT,0,0);s.visibleHits.clear();
 if(s.contextView)SetWindowTextW(s.contextView,L"");
 const int group=static_cast<int>(SendMessageW(s.searchGroup,CB_GETCURSEL,0,0));
 const int filter=static_cast<int>(SendMessageW(s.filter,CB_GETCURSEL,0,0));
 const std::wstring preferred=group>0 && static_cast<size_t>(group-1)<s.groups.size()?s.groups[static_cast<size_t>(group-1)].preferred:L"";
 std::wstring source;if(filter>0){int n=static_cast<int>(SendMessageW(s.filter,CB_GETLBTEXTLEN,filter,0));if(n>=0){source.resize(static_cast<size_t>(n)+1);SendMessageW(s.filter,CB_GETLBTEXT,filter,reinterpret_cast<LPARAM>(&source[0]));source.resize(static_cast<size_t>(n));}}
 for(size_t i=0;i<s.hits.size();++i){
  const auto& hit=s.hits[i];if((!preferred.empty()&&hit.preferred!=preferred)||(!source.empty()&&hit.source!=source))continue;
  auto snippet=terminologyUiSnippet(hit);
  LRESULT row=SendMessageW(s.results,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(snippet.text.c_str()));
  if(row==LB_ERR || row==LB_ERRSPACE)continue;
  s.visibleHits.push_back(i);
  SendMessageW(s.results,LB_SETITEMHEIGHT,static_cast<WPARAM>(row),terminologyUiItemHeight(s.results,hit));
 }
 s.showingResults=wasShowing;
}
void terminologyUiDrawResult(TerminologyUiState& s,const DRAWITEMSTRUCT& draw) {
 if(draw.itemID==static_cast<UINT>(-1)||draw.itemID>=s.visibleHits.size())return;
 const auto& hit=s.hits[s.visibleHits[draw.itemID]];auto snippet=terminologyUiSnippet(hit);
 HDC dc=draw.hDC;const bool selected=(draw.itemState&ODS_SELECTED)!=0;
 FillRect(dc,&draw.rcItem,GetSysColorBrush(selected?COLOR_3DFACE:COLOR_WINDOW));
 SetTextColor(dc,GetSysColor(COLOR_WINDOWTEXT));SetBkMode(dc,TRANSPARENT);
 RECT rc=draw.rcItem;InflateRect(&rc,-7,-5);TEXTMETRICW metrics={};GetTextMetricsW(dc,&metrics);
 auto lines=terminologyUiWrap(dc,snippet.text,(std::max)(1,static_cast<int>(rc.right-rc.left)));int y=rc.top;
 for(const auto& line:lines){
  if(y+metrics.tmHeight>draw.rcItem.bottom)break;
  const size_t lineEnd=line.start+line.length;const size_t markStart=snippet.highlight;
  const size_t markEnd=markStart==std::wstring::npos?0:markStart+snippet.length;
  if(markStart!=std::wstring::npos && markStart<lineEnd && markEnd>line.start){
   size_t a=(std::max)(line.start,markStart),b=(std::min)(lineEnd,markEnd);SIZE prefix={},marked={};
   GetTextExtentPoint32W(dc,snippet.text.data()+line.start,static_cast<int>(a-line.start),&prefix);
   GetTextExtentPoint32W(dc,snippet.text.data()+a,static_cast<int>(b-a),&marked);
   RECT highlight={rc.left+prefix.cx,y,rc.left+prefix.cx+marked.cx,y+metrics.tmHeight};
   HBRUSH brush=CreateSolidBrush(RGB(255,255,0));if(brush){FillRect(dc,&highlight,brush);DeleteObject(brush);}
  }
  ExtTextOutW(dc,rc.left,y,ETO_CLIPPED,&rc,snippet.text.data()+line.start,static_cast<UINT>(line.length),nullptr);
  y+=metrics.tmHeight+2;
 }
 if(draw.itemState&ODS_FOCUS)DrawFocusRect(dc,&draw.rcItem);
}
void terminologyUiRefreshFilter(TerminologyUiState& s){
 SendMessageW(s.filter,CB_RESETCONTENT,0,0);
 SendMessageW(s.filter,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"전체 표현"));
 int selected=static_cast<int>(SendMessageW(s.searchGroup,CB_GETCURSEL,0,0));
 for(size_t i=0;i<s.groups.size();++i){
  if(selected>0&&static_cast<size_t>(selected-1)!=i)continue;
  for(const auto& source:s.groups[i].sources)SendMessageW(s.filter,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(source.c_str()));
 }
 SendMessageW(s.filter,CB_SETCURSEL,0,0);
}
void terminologyUiSave(TerminologyUiState& s){
 if(!s.storeReady||!s.callbacks.save)return;
 NativeTerminologyGroup group;group.preferred=terminologyUiText(s.preferred);group.sources=terminologyUiLines(terminologyUiText(s.sources));
 if(s.editing>=0 && s.editing<static_cast<int>(s.groups.size()))group.adjustParticles=s.groups[static_cast<size_t>(s.editing)].adjustParticles;
 auto updated=s.groups;int selected=s.editing;
 if(selected>=0 && selected<static_cast<int>(updated.size()))updated[static_cast<size_t>(selected)]=group;
 else {selected=static_cast<int>(updated.size());updated.push_back(group);}
 auto validation=NativeValidateTerminology(updated);
 if(validation!=NativeTerminologyValidation::Valid){
  terminologyUiMessage(s.window,validation==NativeTerminologyValidation::Duplicate?L"같은 바꿀 표현은 여러 번 등록할 수 없습니다.":
   validation==NativeTerminologyValidation::Unchanged?L"권장 용어와 바꿀 표현이 같습니다.":L"권장 용어와 바꿀 표현을 입력해 주세요.");return;
 }
 // Different groups with the same preferred text make the selector ambiguous.
 for(size_t i=0;i<updated.size();++i)for(size_t j=i+1;j<updated.size();++j)
  if(updated[i].preferred==updated[j].preferred){terminologyUiMessage(s.window,L"이미 같은 권장 용어가 있습니다. 기존 묶음을 수정해 주세요.");return;}
 std::wstring error;if(!s.callbacks.save(s.callbacks.context,updated,error)){terminologyUiMessage(s.window,error);return;}
 s.groups.swap(updated);terminologyUiClearHits(s);terminologyUiRefreshGroups(s,selected);
 terminologyUiStatus(s,L"용어집을 저장했습니다. 이전 검색 결과는 지워졌습니다.");
}
void terminologyUiDelete(TerminologyUiState& s){
 if(!s.storeReady||!s.callbacks.save||s.editing<0||s.editing>=static_cast<int>(s.groups.size()))return;
 if(MessageBoxW(s.window,L"선택한 용어 묶음을 삭제하시겠습니까?",L"용어집 삭제",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES)return;
 auto updated=s.groups;updated.erase(updated.begin()+s.editing);std::wstring error;
 if(!s.callbacks.save(s.callbacks.context,updated,error)){terminologyUiMessage(s.window,error);return;}
 s.groups.swap(updated);terminologyUiClearHits(s);terminologyUiRefreshGroups(s,-1);terminologyUiStatus(s,L"용어 묶음을 삭제했습니다.");
}
void terminologyUiSearch(TerminologyUiState& s){
 if(s.groups.empty()||!s.callbacks.search){terminologyUiMessage(s.window,L"먼저 용어집에 용어를 등록해 주세요.");return;}
 const int selected=static_cast<int>(SendMessageW(s.searchGroup,CB_GETCURSEL,0,0));
 if(selected<0 || selected>static_cast<int>(s.groups.size())){terminologyUiMessage(s.window,L"검사할 권장 용어를 선택해 주세요.");return;}
 std::vector<NativeTerminologyGroup> targets;
 if(selected==0) targets=s.groups; else targets.push_back(s.groups[static_cast<size_t>(selected-1)]);
 terminologyUiClearHits(s);std::vector<NativeTerminologyUiResult> hits;std::wstring message;
 const unsigned long activationSerial=s.activationSerial;
 if(!s.callbacks.search(s.callbacks.context,targets,hits,message)){
  terminologyUiStatus(s,L"검사하지 못했습니다. 문서를 확인하고 다시 시도해 주세요.");terminologyUiMessage(s.window,message);return;
 }
 s.hits.swap(hits);s.resultsValid=(activationSerial==s.activationSerial);
 if(!s.resultsValid && s.callbacks.invalidate)s.callbacks.invalidate(s.callbacks.context);
 terminologyUiRefreshFilter(s);terminologyUiRenderHits(s);
 terminologyUiStatus(s,!s.resultsValid ? L"문서가 변경됐을 수 있습니다. 다시 검사한 뒤 이동해 주세요." : (message.empty() ? L"검사 결과입니다. 문서 변경 후에는 다시 검사해 주세요." : message));
}
void terminologyUiNavigate(TerminologyUiState& s,int row){
 if(s.showingResults||row<0||static_cast<size_t>(row)>=s.visibleHits.size())return;
 const auto& selected=s.hits[s.visibleHits[static_cast<size_t>(row)]];
 SetWindowTextW(s.contextView,selected.context.c_str());
 if(!s.callbacks.move)return;
 if(!s.resultsValid){terminologyUiStatus(s,L"문서가 변경됐을 수 있습니다. 다시 검사한 뒤 이동해 주세요.");return;}
 s.showingResults=true;std::wstring error;const size_t token=s.hits[s.visibleHits[static_cast<size_t>(row)]].token;
 bool ok=s.callbacks.move(s.callbacks.context,token,error);s.showingResults=false;
 if(!ok){terminologyUiClearHits(s);terminologyUiStatus(s,L"결과를 확인할 수 없습니다. 다시 검사해 주세요.");terminologyUiMessage(s.window,error);}
}
LRESULT CALLBACK terminologyUiProc(HWND window,UINT msg,WPARAM wp,LPARAM lp){
 auto* s=reinterpret_cast<TerminologyUiState*>(GetWindowLongPtrW(window,GWLP_USERDATA));
 if(msg==WM_NCCREATE){auto* cs=reinterpret_cast<CREATESTRUCTW*>(lp);s=static_cast<TerminologyUiState*>(cs->lpCreateParams);
  SetWindowLongPtrW(window,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(s));s->window=window;
  if(s->creationAccepted)*s->creationAccepted=true;}
 if(!s)return DefWindowProcW(window,msg,wp,lp);
 switch(msg){
 case WM_MEASUREITEM: {
  auto* measure=reinterpret_cast<MEASUREITEMSTRUCT*>(lp);
  if(measure->CtlID==TermResults){measure->itemHeight=60;return TRUE;}break;
 }
 case WM_DRAWITEM: {
  auto* draw=reinterpret_cast<DRAWITEMSTRUCT*>(lp);
  if(draw->CtlID==TermResults){terminologyUiDrawResult(*s,*draw);return TRUE;}break;
 }
 case WM_CTLCOLORSTATIC:
  if(reinterpret_cast<HWND>(lp)==s->contextView){
   SetTextColor(reinterpret_cast<HDC>(wp),GetSysColor(COLOR_WINDOWTEXT));
   SetBkColor(reinterpret_cast<HDC>(wp),GetSysColor(COLOR_WINDOW));
   return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_WINDOW));
  }
  break;
 case WM_ACTIVATE:
  if(LOWORD(wp)==WA_INACTIVE){
   ++s->activationSerial;
   if(s->resultsValid){
    s->resultsValid=false;
    if(s->callbacks.invalidate)s->callbacks.invalidate(s->callbacks.context);
    terminologyUiStatus(*s,L"문서가 변경됐을 수 있습니다. 다시 검사한 뒤 이동해 주세요.");
   }
  }
  break;
 case WM_CREATE:{
  INITCOMMONCONTROLSEX ic={sizeof(ic),ICC_TAB_CLASSES|ICC_LISTVIEW_CLASSES};InitCommonControlsEx(&ic);
  s->tabs=terminologyUiControl(window,WC_TABCONTROLW,L"",WS_TABSTOP,10,10,388,730,TermTabs);
  TCITEMW tab={};tab.mask=TCIF_TEXT;tab.pszText=const_cast<wchar_t*>(L"검사");TabCtrl_InsertItem(s->tabs,0,&tab);
  tab.pszText=const_cast<wchar_t*>(L"용어집 관리");TabCtrl_InsertItem(s->tabs,1,&tab);
  auto dict=[&](const wchar_t* cls,const wchar_t* text,DWORD style,int x,int y,int w,int h,int id=0,DWORD ex=0){HWND c=terminologyUiControl(window,cls,text,style,x,y,w,h,id,ex);s->dictionaryControls.push_back(c);return c;};
  dict(L"STATIC",L"등록된 권장 용어",0,24,55,350,22);s->groupList=dict(L"LISTBOX",L"",LBS_NOTIFY|WS_VSCROLL|WS_TABSTOP,24,80,358,165,TermGroupList,WS_EX_CLIENTEDGE);
  dict(L"STATIC",L"권장 용어",0,24,260,350,22);s->preferred=dict(L"EDIT",L"",WS_TABSTOP|ES_AUTOHSCROLL,24,283,358,26,TermPreferred,WS_EX_CLIENTEDGE);
  dict(L"STATIC",L"바꿀 표현 (한 줄에 하나씩)",0,24,326,350,22);s->sources=dict(L"EDIT",L"",WS_TABSTOP|WS_VSCROLL|ES_MULTILINE|ES_AUTOVSCROLL|ES_WANTRETURN,24,350,358,245,TermSources,WS_EX_CLIENTEDGE);
  dict(L"BUTTON",L"새 용어",WS_TABSTOP,24,610,105,31,TermNew);dict(L"BUTTON",L"저장",WS_TABSTOP,140,610,105,31,TermSave);dict(L"BUTTON",L"삭제",WS_TABSTOP,256,610,105,31,TermDelete);
  auto search=[&](const wchar_t* cls,const wchar_t* text,DWORD style,int x,int y,int w,int h,int id=0,DWORD ex=0){HWND c=terminologyUiControl(window,cls,text,style,x,y,w,h,id,ex);s->searchControls.push_back(c);return c;};
  search(L"STATIC",L"검사할 권장 용어를 선택하세요.",0,24,55,265,22);
  search(L"BUTTON",L"검사",WS_TABSTOP,282,51,100,29,TermSearch);
  search(L"STATIC",L"검사 대상 / 결과 표현",0,24,96,350,22);
  s->searchGroup=search(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP,24,120,173,220,TermSearchGroup);
  s->filter=search(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP,207,120,175,220,TermFilter);
  search(L"STATIC",L"검사 결과",0,24,160,350,22);
  s->results=search(L"LISTBOX",L"",LBS_NOTIFY|LBS_OWNERDRAWVARIABLE|LBS_HASSTRINGS|WS_VSCROLL|WS_TABSTOP,24,183,358,300,TermResults,WS_EX_CLIENTEDGE);
  search(L"STATIC",L"선택한 결과의 문맥",0,24,496,350,22);
  s->contextView=search(L"EDIT",L"",WS_TABSTOP|WS_VSCROLL|ES_MULTILINE|ES_AUTOVSCROLL|ES_READONLY,24,520,358,150,0,WS_EX_CLIENTEDGE);
  search(L"STATIC",L"일부 문서 영역은 검색되지 않을 수 있습니다.",0,24,685,358,22);
  s->status=terminologyUiControl(window,L"STATIC",L"",0,14,750,380,48,TermStatus);
  terminologyUiSwitchTab(*s);std::wstring error;
  s->storeReady=s->callbacks.load&&s->callbacks.load(s->callbacks.context,s->groups,error);
  if(!s->storeReady){terminologyUiStatus(*s,L"용어집을 읽지 못해 편집과 검색을 사용할 수 없습니다.");terminologyUiMessage(window,error);}
  else{terminologyUiRefreshGroups(*s,-1);terminologyUiRefreshFilter(*s);terminologyUiStatus(*s,L"검사할 권장 용어 또는 전체를 선택하세요.");}
  return 0;}
 case WM_NOTIFY:{auto* n=reinterpret_cast<NMHDR*>(lp);if(n->idFrom==TermTabs&&n->code==TCN_SELCHANGE){terminologyUiSwitchTab(*s);return 0;}
  break;}
 case WM_COMMAND:{int id=LOWORD(wp),notification=HIWORD(wp);
  if(id==TermGroupList&&notification==LBN_SELCHANGE){terminologyUiEditor(*s,static_cast<int>(SendMessageW(s->groupList,LB_GETCURSEL,0,0)));return 0;}
  if(id==TermNew&&notification==BN_CLICKED){SendMessageW(s->groupList,LB_SETCURSEL,static_cast<WPARAM>(-1),0);terminologyUiEditor(*s,-1);SetFocus(s->preferred);return 0;}
  if(id==TermSave&&notification==BN_CLICKED){terminologyUiSave(*s);return 0;}if(id==TermDelete&&notification==BN_CLICKED){terminologyUiDelete(*s);return 0;}
  if(id==TermSearch&&notification==BN_CLICKED){terminologyUiSearch(*s);return 0;}
  if(id==TermSearchGroup&&notification==CBN_SELCHANGE){terminologyUiClearHits(*s);terminologyUiRefreshFilter(*s);terminologyUiStatus(*s,L"검사 대상을 선택했습니다. 검사 버튼을 눌러 주세요.");return 0;}
  if(id==TermResults&&notification==LBN_SELCHANGE){terminologyUiNavigate(*s,static_cast<int>(SendMessageW(s->results,LB_GETCURSEL,0,0)));return 0;}
  if(id==TermFilter&&notification==CBN_SELCHANGE){terminologyUiRenderHits(*s);return 0;}break;}
 case WM_CLOSE:DestroyWindow(window);return 0;
 case WM_NCDESTROY:terminologyUiWindow=nullptr;SetWindowLongPtrW(window,GWLP_USERDATA,0);if(s->callbacks.destroy)s->callbacks.destroy(s->callbacks.context);delete s;return DefWindowProcW(window,msg,wp,lp);
 }
 return DefWindowProcW(window,msg,wp,lp);
}
}

// Ownership of callbacks.context transfers to this function on every path.
// caller must pass the actual HWP top-level owner from the current UI thread,
// not merely whichever application currently has foreground focus.
bool ShowNativeTerminologyUi(HWND owner,NativeTerminologyUiCallbacks callbacks){
 if(terminologyUiWindow && IsWindow(terminologyUiWindow)){
  if(callbacks.destroy)callbacks.destroy(callbacks.context);ShowWindow(terminologyUiWindow,SW_RESTORE);SetForegroundWindow(terminologyUiWindow);return true;
 }
 DWORD pid=0;DWORD thread=owner?GetWindowThreadProcessId(owner,&pid):0;
 if(!owner||!IsWindow(owner)||GetAncestor(owner,GA_ROOT)!=owner||pid!=GetCurrentProcessId()||thread!=GetCurrentThreadId()){
  if(callbacks.destroy)callbacks.destroy(callbacks.context);return false;
 }
 HMODULE module=nullptr;
 // Keeping the DLL loaded prevents callbacks/window procedures into unloaded code.
 if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
    reinterpret_cast<LPCWSTR>(&terminologyUiProc),&module)){if(callbacks.destroy)callbacks.destroy(callbacks.context);return false;}
 WNDCLASSW wc={};wc.lpfnWndProc=terminologyUiProc;wc.hInstance=module;wc.lpszClassName=terminologyUiClass;
 wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_BTNFACE+1);
 if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS){if(callbacks.destroy)callbacks.destroy(callbacks.context);return false;}
 bool accepted=false;auto* state=new TerminologyUiState;state->callbacks=callbacks;state->creationAccepted=&accepted;
 HWND window=CreateWindowExW(WS_EX_TOOLWINDOW,terminologyUiClass,L"용어통일 도우미",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,
   CW_USEDEFAULT,CW_USEDEFAULT,420,850,owner,nullptr,module,state);
 if(!window){if(!accepted){if(callbacks.destroy)callbacks.destroy(callbacks.context);delete state;}return false;}
 state->creationAccepted=nullptr;
 terminologyUiWindow=window;ShowWindow(window,SW_SHOWNOACTIVATE);return true;
}
