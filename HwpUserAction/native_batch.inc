#include "native_outline.h"
#include "native_inline.h"
#include "native_html_table.h"
#include <exception>
#include <set>
#include "../Objects/HwpObjects/CHAction.h"
#include "../Objects/HwpObjects/CHParameterSet.h"
#include "../Objects/HwpObjects/CHStyle.h"
#include "../Objects/HwpObjects/CHParaShape.h"
#include "../Objects/HwpObjects/CDHwpParameterSet.h"

namespace {
struct BatchPosition { long list=0,para=0,pos=0; };
struct BatchDocStyle { std::wstring name;long id=-1; };
bool batchRun(CHwpObject& hwp,LPCWSTR name){CHAction actions(hwp.get_HAction());return actions.Run(name)!=FALSE;}
bool batchSelected(CHwpObject& hwp,BatchPosition& start,BatchPosition& end){
 LPOLESTR name=const_cast<LPOLESTR>(L"GetSelectedPos");DISPID id=DISPID_UNKNOWN;
 if(!hwp.m_lpDispatch||FAILED(hwp.m_lpDispatch->GetIDsOfNames(IID_NULL,&name,1,LOCALE_USER_DEFAULT,&id)))return false;
 BOOL result=FALSE;static BYTE params[]=VTS_PI4 VTS_PI4 VTS_PI4 VTS_PI4 VTS_PI4 VTS_PI4;
 hwp.InvokeHelper(id,DISPATCH_METHOD,VT_BOOL,&result,params,&start.list,&start.para,&start.pos,&end.list,&end.para,&end.pos);
 if(!result)return false;if(std::tie(end.list,end.para,end.pos)<std::tie(start.list,start.para,start.pos))std::swap(start,end);
 return std::tie(start.list,start.para,start.pos)!=std::tie(end.list,end.para,end.pos);
}
bool batchInTable(CHwpObject& hwp){
 long a=0,b=0,c=0,d=0,e=0,f=0;short over=0;CComBSTR indicator;
 if(!hwp.KeyIndicator(&a,&b,&c,&d,&e,&f,&over,&indicator))throw std::runtime_error("KeyIndicator failed");
 std::wstring text=indicator?std::wstring(indicator,indicator.Length()):L"";
 return std::regex_search(text,std::wregex(L"\\([A-Za-z]+[0-9]+\\)"));
}
bool batchParagraph(CHwpObject& hwp,long list,long para,std::wstring& text){
 if(!hwp.SetPos(list,para,0))return false;
 COleVariant option((long)0),range((long)0x13),paragraph(para),zero((long)0);
 if(!hwp.InitScan(option,range,paragraph,zero,paragraph,zero))return false;
 try{for(int i=0;i<200;++i){CComBSTR part;long status=hwp.GetText(&part);if(part)text.append(part,part.Length());if(status==0||status==1||status==101||status==102||(status==3&&!part.Length()))break;}}
 catch(...){hwp.ReleaseScan();throw;}hwp.ReleaseScan();auto end=text.find_first_of(L"\r\n");if(end!=std::wstring::npos)text.resize(end);return true;
}
// Collect exactly one complete table from consecutive selected paragraphs.
bool batchTextTable(CHwpObject& hwp,const std::vector<BatchPosition>& targets,size_t first,
                    std::vector<std::wstring>& lines,size_t& last,std::vector<std::vector<std::wstring>>& rows,
                    std::vector<NativeHtmlTableMerge>& merges){
 lines.clear();rows.clear();merges.clear();last=first;
 if(first>=targets.size())return false;
 std::wstring initial;if(!batchParagraph(hwp,targets[first].list,targets[first].para,initial))return false;
 auto start=initial.find_first_not_of(L" \t\r\n");if(start==std::wstring::npos)return false;
 bool markdown=initial[start]==L'|';
 std::wstring prefix=initial.substr(start,6);std::transform(prefix.begin(),prefix.end(),prefix.begin(),[](wchar_t c){return (wchar_t)towlower(c);});
 bool html=prefix==L"<table";if(!markdown&&!html)return false;
 std::wstring combined;
 for(size_t i=first;i<targets.size();++i){
  if(targets[i].list!=targets[first].list||targets[i].para!=targets[first].para+static_cast<long>(i-first))break;
  std::wstring line;if(!batchParagraph(hwp,targets[i].list,targets[i].para,line))return false;
  auto p=line.find_first_not_of(L" \t\r\n");if(markdown&&(p==std::wstring::npos||line[p]!=L'|'))break;
  lines.push_back(line);last=i;
  if(html){if(!combined.empty())combined+=L'\n';combined+=line;
   std::wstring lower=line;std::transform(lower.begin(),lower.end(),lower.begin(),[](wchar_t c){return (wchar_t)towlower(c);});
   if(lower.find(L"</table")!=std::wstring::npos)return ParseNativeHtmlTable(combined,rows,&merges);
  }
 }
 return markdown&&ParseNativeBatchMarkdown(lines,rows);
}
bool batchTableWithinSelection(CHwpObject& hwp,const std::vector<BatchPosition>& targets,size_t first,size_t last,
                               const std::vector<std::wstring>& lines,long mode,const BatchPosition& start,const BatchPosition& end){
 if(mode==0)return true;
 BatchPosition a,b;
 if(!hwp.SetPos(targets[first].list,targets[first].para,0))return false;
 hwp.GetPos(&a.list,&a.para,&a.pos);
 if(!hwp.SetPos(targets[last].list,targets[last].para,0))return false;
 hwp.GetPos(&b.list,&b.para,&b.pos);
 return a.list==start.list&&b.list==end.list&&
  std::tie(a.para,a.pos)>=std::tie(start.para,start.pos)&&
  std::make_pair(b.para,b.pos+static_cast<long>(lines.back().size()))<=std::make_pair(end.para,end.pos);
}
bool batchStyles(CHwpObject& hwp,std::vector<BatchDocStyle>& output,bool character=false){
 COleVariant document(hwp.GetTextFile(L"HWPML2X",L""));if(document.vt!=VT_BSTR||!document.bstrVal)return false;
 CComPtr<IXMLDOMDocument> xml;if(FAILED(xml.CoCreateInstance(__uuidof(DOMDocument60))))return false;xml->put_async(VARIANT_FALSE);xml->put_resolveExternals(VARIANT_FALSE);xml->put_validateOnParse(VARIANT_FALSE);
 VARIANT_BOOL loaded=VARIANT_FALSE;if(FAILED(xml->loadXML(document.bstrVal,&loaded))||loaded!=VARIANT_TRUE)return false;
 CComPtr<IXMLDOMNodeList> styles;if(FAILED(xml->getElementsByTagName(CComBSTR(L"STYLE"),&styles))||!styles)return false;long count=0;styles->get_length(&count);
 for(long i=0;i<count;++i){CComPtr<IXMLDOMNode> node;styles->get_item(i,&node);CComQIPtr<IXMLDOMElement> element(node);if(!element)continue;CComVariant name,type,id;
  if(FAILED(element->getAttribute(CComBSTR(L"Name"),&name))||FAILED(element->getAttribute(CComBSTR(L"Type"),&type))||FAILED(element->getAttribute(CComBSTR(L"Id"),&id)))continue;
  if(name.vt!=VT_BSTR||!name.bstrVal||type.vt!=VT_BSTR||!type.bstrVal||wcscmp(type.bstrVal,character?L"Char":L"Para")!=0||id.vt!=VT_BSTR||!id.bstrVal)continue;
  wchar_t* end=nullptr;long value=wcstol(id.bstrVal,&end,10);if(!end||*end||value<0)continue;output.push_back({std::wstring(name.bstrVal,SysStringLen(name.bstrVal)),value});
 }return character||!output.empty();
}
const BatchDocStyle* batchResolve(const std::vector<BatchDocStyle>& styles,const std::wstring& name){
 const BatchDocStyle* found=nullptr;for(const auto& style:styles)if(style.name==name){if(found)return nullptr;found=&style;}if(found)return found;
 const auto key=NormalizeDocumentStyleName(name);for(const auto& style:styles)if(NormalizeDocumentStyleName(style.name)==key){if(found)return nullptr;found=&style;}return found;
}
// Python accepts an unavailable GetSelectedPos result, but rejects a reported mismatch.
enum class BatchSelectionCheck { Match, Mismatch, Unavailable };
BatchSelectionCheck batchSelectionCheck(CHwpObject& hwp,long list,long para,long start,long end){
 try{
  BatchPosition a,b;if(!batchSelected(hwp,a,b))return BatchSelectionCheck::Unavailable;
  return a.list==list&&b.list==list&&a.para==para&&b.para==para&&a.pos==start&&b.pos==end?BatchSelectionCheck::Match:BatchSelectionCheck::Mismatch;
 }catch(CException* error){error->Delete();return BatchSelectionCheck::Unavailable;}catch(...){return BatchSelectionCheck::Unavailable;}
}
bool batchSelectText(CHwpObject& hwp,long list,long para,long start,long end){
 batchRun(hwp,L"Cancel");if(!hwp.SetPos(list,para,start))return false;
 if(end<=start)return true;
 try{
  if(hwp.SelectText(para,start,para,end)&&batchSelectionCheck(hwp,list,para,start,end)!=BatchSelectionCheck::Mismatch)return true;
 }catch(CException* error){error->Delete();}catch(...){}
 batchRun(hwp,L"Cancel");if(!hwp.SetPos(list,para,start))return false;
 for(long pos=start;pos<end;++pos)if(!batchRun(hwp,L"MoveSelRight"))return false;
 return batchSelectionCheck(hwp,list,para,start,end)!=BatchSelectionCheck::Mismatch;
}
bool batchConvertBrackets(CHwpObject& hwp,const BatchPosition& target,const std::wstring& text){
 std::vector<wchar_t> expected;for(wchar_t c:text)if(c==L'「'||c==L'」')expected.push_back(c);
 if(expected.empty())return true;
 if(!hwp.SetPos(target.list,target.para,0))return false;
 BatchPosition start,end;hwp.GetPos(&start.list,&start.para,&start.pos);
 if(start.list!=target.list||start.para!=target.para||!batchRun(hwp,L"MoveParaEnd"))return false;
 hwp.GetPos(&end.list,&end.para,&end.pos);
 if(end.list!=start.list||end.para!=start.para||end.pos<start.pos||end.pos-start.pos>100000)return false;
 auto selected=[&](long pos)->std::wstring{
  if(!batchSelectText(hwp,start.list,start.para,pos,pos+1))throw std::runtime_error("bracket selection");
  COleVariant value(hwp.GetTextFile(L"TEXT",L"saveblock"));if(value.vt==VT_EMPTY||value.vt==VT_NULL||(value.vt==VT_BSTR&&!value.bstrVal))return {};if(value.vt!=VT_BSTR)throw std::runtime_error("bracket read");
  return RegulationSelectionText(std::wstring(value.bstrVal,SysStringLen(value.bstrVal)));
 };
 std::vector<std::pair<long,wchar_t>> positions;size_t index=0;
 for(size_t i=0;i<text.size();++i)if(text[i]==L'「'||text[i]==L'」'){
  long pos=start.pos+static_cast<long>(i);if(pos>=end.pos||selected(pos)!=std::wstring(1,text[i])){positions.clear();break;}positions.push_back({pos,text[i]});
 }
 if(positions.empty())for(long pos=start.pos;pos<end.pos && index<expected.size();++pos){auto value=selected(pos);if(value.size()==1&&(value[0]==L'「'||value[0]==L'」')){if(value[0]!=expected[index])return false;positions.push_back({pos,value[0]});++index;}}
 else index=positions.size();
 if(index!=expected.size())return false;
 for(auto it=positions.rbegin();it!=positions.rend();++it){
  if(selected(it->first)!=std::wstring(1,it->second)||!batchRun(hwp,L"Delete"))return false;
  CDHwpAction action(hwp.CreateAction(L"InsertText"));if(!action.m_lpDispatch)return false;CDHwpParameterSet set(action.CreateSet());if(!set.m_lpDispatch||!action.GetDefault(set))return false;
  COleVariant value(it->second==L'「'?L"｢":L"｣");set.SetItem(L"Text",value);if(!action.Execute(set))return false;
 }
 return true;
}
bool batchApplyStyle(CHwpObject& hwp,long id){CHAction action(hwp.get_HAction());CHParameterSet params(hwp.get_HParameterSet());CHStyle style(params.get_HStyle());CDHwpParameterSet set(style.get_HSet());if(!action.GetDefault(L"StyleEx",set))return false;style.put_Apply(id);return action.Execute(L"StyleEx",set)!=FALSE;}
std::wstring batchHeadingString(CHwpObject& hwp){
 try{LPOLESTR name=const_cast<LPOLESTR>(L"GetHeadingString");DISPID id=DISPID_UNKNOWN;if(!hwp.m_lpDispatch||FAILED(hwp.m_lpDispatch->GetIDsOfNames(IID_NULL,&name,1,LOCALE_USER_DEFAULT,&id)))return {};CStringW text;hwp.InvokeHelper(id,DISPATCH_METHOD,VT_BSTR,&text,nullptr);return std::wstring(text.GetString(),text.GetLength());}
 catch(CException* error){error->Delete();return {};}catch(...){return {};}
}
enum class BatchNumberResult { Applied, NotNumbered, Failed };
BatchNumberResult batchNumberParagraph(CHwpObject& hwp,long list,long para,bool restart){
 BatchPosition original;bool haveOriginal=false;BatchNumberResult result=BatchNumberResult::Failed;
 try{
  hwp.GetPos(&original.list,&original.para,&original.pos);haveOriginal=true;batchRun(hwp,L"Cancel");
  if(hwp.SetPos(list,para,0)){
   CHAction action(hwp.get_HAction());CHParameterSet params(hwp.get_HParameterSet());CHParaShape shape(params.get_HParaShape());CDHwpParameterSet set(shape.get_HSet());
   if(!action.GetDefault(L"ParagraphShape",set))throw std::runtime_error("paragraph shape unavailable");
   const auto headingType=shape.get_HeadingType();
   if(headingType==0||headingType==3){result=BatchNumberResult::NotNumbered;}
   else if(headingType==1||headingType==2){
   if(!restart&&!batchHeadingString(hwp).empty()){
    try{action.GetDefault(L"ParagraphShape",set);shape.put_HeadingType(0);action.Execute(L"ParagraphShape",set);}
    catch(CException* error){error->Delete();}catch(...){}
   }
   LPCWSTR name=restart?L"PutNewParaNumber":L"PutParaNumber";action.GetDefault(name,set);if(action.Execute(name,set)!=FALSE)result=BatchNumberResult::Applied;
   }
  }
 }catch(CException* error){error->Delete();}catch(...){}
 if(haveOriginal){try{hwp.SetPos(original.list,original.para,original.pos);}catch(CException* error){error->Delete();}catch(...){}}
 return result;
}

bool batchInlineOrigin(CHwpObject& hwp,long list,long para,long& origin){if(!hwp.SetPos(list,para,0))return false;BatchPosition actual;hwp.GetPos(&actual.list,&actual.para,&actual.pos);if(actual.list!=list||actual.para!=para)return false;origin=actual.pos;return true;}
void batchInline(CHwpObject& hwp,long list,long para,const NativeStyleSetData& set,const std::vector<BatchDocStyle>& styles,long& applied,long& failed,std::set<std::wstring>& missing,bool inTable){
 for(const auto& rule:set.rules){
  if(!rule.enabled||(inTable?rule.targetKey==L"body":rule.targetKey==L"table"))continue;const NativeStyleEntryData* entry=nullptr;
  for(const auto& candidate:set.characterEntries)if(std::find(candidate.roleValues.begin(),candidate.roleValues.end(),rule.role)!=candidate.roleValues.end()){entry=&candidate;break;}
  std::wstring text;if(!batchParagraph(hwp,list,para,text)){++failed;continue;}auto ranges=FindInlineRanges(text,rule,set);if(ranges.empty())continue;
  const auto* style=entry?batchResolve(styles,entry->name):nullptr;if(!style){missing.insert(entry?entry->name:rule.role);continue;}
  for(auto it=ranges.rbegin();it!=ranges.rend();++it){auto r=*it;long origin=0;if(!batchInlineOrigin(hwp,list,para,origin)){++failed;continue;}
   if(r.remove){if(!batchSelectText(hwp,list,para,origin+(long)r.markerEnd-2,origin+(long)r.markerEnd)||!batchRun(hwp,L"Delete")){++failed;continue;}if(!batchInlineOrigin(hwp,list,para,origin)||!batchSelectText(hwp,list,para,origin+(long)r.markerStart,origin+(long)r.markerStart+2)||!batchRun(hwp,L"Delete")){++failed;continue;}r.start-=2;r.end-=2;}
   if(!batchInlineOrigin(hwp,list,para,origin)||!batchSelectText(hwp,list,para,origin+(long)r.start,origin+(long)r.end)||!batchApplyStyle(hwp,style->id)){++failed;continue;}++applied;batchRun(hwp,L"Cancel");
  }
 }
}
struct BatchInlineGuard {CHwpObject& hwp;long list,para;const NativeStyleSetData& set;const std::vector<BatchDocStyle>& styles;long& applied;long& failed;std::set<std::wstring>& missing;bool inTable=false;bool active=true;~BatchInlineGuard(){if(!active||std::uncaught_exceptions())return;try{batchInline(hwp,list,para,set,styles,applied,failed,missing,inTable);}catch(CException* error){error->Delete();++failed;}catch(...){++failed;}}};
}
#include "native_title_box.inc"
#include "native_batch_cells.inc"
#include "native_report.inc"
namespace {
struct MarkdownCellContext {
 const NativeStyleSetData& set;const std::vector<BatchDocStyle>& styles;const std::vector<BatchDocStyle>& characters;
 long& changed;long& skipped;long& partial;long& inlineApplied;long& inlineFailed;std::set<std::wstring>& missingRoles;
 size_t rows,cols;
};
bool batchMarkdownCells(CHwpObject& hwp,void* opaque){
 auto& context=*static_cast<MarkdownCellContext*>(opaque);std::vector<BatchPosition> positions;long cells=0,unreadable=0;
 if(!cellCollectGrid(hwp,context.rows,context.cols,positions,cells,unreadable)||unreadable||cells==0)return false;
 CComPtr<IDispatch> returnPosition;returnPosition.Attach(hwp.GetPosBySet());if(!returnPosition)return false;
 for(const auto& target:positions){
  std::wstring text;if(!batchParagraph(hwp,target.list,target.para,text))return false;
  auto match=FindNativeOutlineRule(text,context.set,true);
  if(match.entry){
   const auto* style=batchResolve(context.styles,match.entry->name);
   if(style){
    if(!hwp.SetPos(target.list,target.para,0))return false;BatchPosition origin;hwp.GetPos(&origin.list,&origin.para,&origin.pos);
    if(origin.list!=target.list||origin.para!=target.para||!batchSelectText(hwp,target.list,target.para,origin.pos,origin.pos+(long)match.prefixLength)||!batchRun(hwp,L"Delete"))return false;
    ++context.partial;std::wstring remaining;if(!batchParagraph(hwp,target.list,target.para,remaining)||!hwp.SetPos(target.list,target.para,0))return false;
    BatchPosition updated;hwp.GetPos(&updated.list,&updated.para,&updated.pos);
    if(updated.list!=target.list||updated.para!=target.para||!batchSelectText(hwp,target.list,target.para,updated.pos,updated.pos+(long)remaining.size())||!batchApplyStyle(hwp,style->id))return false;
    --context.partial;++context.changed;
   }else ++context.skipped;
  }
  batchInline(hwp,target.list,target.para,context.set,context.characters,context.inlineApplied,context.inlineFailed,context.missingRoles,true);
 }
 batchRun(hwp,L"Cancel");return hwp.SetPosBySet(returnPosition)!=FALSE;
}
}
BOOL OnBatchOutline(CHwpObject& hwp){
 BatchPosition original;long changed=0,skipped=0,partial=0,styleOnly=0,boxes=0,markdownTables=0,numberRestarted=0,numberContinued=0,numberFailed=0,inlineApplied=0,inlineFailed=0;bool haveOriginal=false,followingBoxes=false,tableSelection=false;long selectedCells=0,cellsUnreadable=0;
 std::set<std::wstring> missingRoles;std::map<std::wstring,std::set<int>> seenLevels,resetLevels;std::map<std::wstring,int> lastLevels,continuedLevels;
 try{
  hwp.GetPos(&original.list,&original.para,&original.pos);haveOriginal=true;
  long mode=hwp.get_SelectionMode();tableSelection=(mode&0x0f)==3;std::vector<BatchPosition> targets;
  const bool tableTextSelection=!tableSelection&&mode!=0&&batchInTable(hwp);
  const bool tableRules=tableSelection||tableTextSelection;
  if(tableSelection&&!cellCollect(hwp,targets,selectedCells,cellsUnreadable)){MessageBoxW(nullptr,L"선택한 셀 주소 또는 위치를 확인하지 못해 일괄처리를 중단했습니다.",L"일괄처리",MB_OK|MB_ICONWARNING);return FALSE;}
  BatchPosition start=original,end=original;if(!tableSelection&&mode!=0&&!batchSelected(hwp,start,end)){MessageBoxW(nullptr,L"선택 범위를 확인하지 못했습니다.",L"일괄처리",MB_OK|MB_ICONWARNING);return FALSE;}
  BatchPosition selectionEnd=end;
  if(!tableSelection&&start.list!=end.list){MessageBoxW(nullptr,L"서로 다른 영역을 함께 처리할 수 없습니다.",L"일괄처리",MB_OK|MB_ICONWARNING);return FALSE;}
  if(!tableSelection){if(end.pos==0&&end.para>start.para)--end.para;if(end.para<start.para||end.para-start.para>10000)return FALSE;for(long para=start.para;para<=end.para;++para)targets.push_back({start.list,para,0});}
  size_t reportCount=0;std::vector<std::wstring> reportLines;
  if(!tableRules&&mode!=0&&start.list==0&&start.para==0){
   COleVariant selectedText(hwp.GetTextFile(L"TEXT",L"saveblock"));
   std::wstring selected=selectedText.vt==VT_BSTR&&selectedText.bstrVal?std::wstring(selectedText.bstrVal,SysStringLen(selectedText.bstrVal)):L"";
   const auto selectedLineEnd=selected.find_first_of(L"\r\n");
   const std::wstring selectedFirstLine=selected.substr(0,selectedLineEnd);
   std::set<std::wstring> keys;
   for(size_t i=0;i<targets.size()&&i<3;++i){
    std::wstring line;if(!batchParagraph(hwp,0,targets[i].para,line))throw std::runtime_error("report field read");
    if(i==0&&(line.empty()||selectedFirstLine!=line))break;
    auto split=line.find_first_of(L":：");if(split==std::wstring::npos)break;
    auto key=reportTrim(line.substr(0,split));
    if(key==L"문서제목")key=L"제목";else if(key==L"부서명")key=L"부서";
    if((key!=L"제목"&&key!=L"부서"&&key!=L"날짜")||!keys.insert(key).second)break;
    if(targets[i].para==selectionEnd.para){BatchPosition paragraphStart;if(!hwp.SetPos(0,targets[i].para,0))throw std::runtime_error("report paragraph position");hwp.GetPos(&paragraphStart.list,&paragraphStart.para,&paragraphStart.pos);if(selectionEnd.pos<paragraphStart.pos+(long)line.size())break;}
    reportLines.push_back(line);
   }
   std::wstring fieldsText;for(const auto& line:reportLines){if(!fieldsText.empty())fieldsText+=L"\n";fieldsText+=line;}
   std::map<std::wstring,std::wstring> fields;if(reportFields(fieldsText,fields))reportCount=reportLines.size();
  }
  auto set=LoadNativeStyleSet();std::vector<BatchDocStyle> styles;if(!batchStyles(hwp,styles)){MessageBoxW(nullptr,L"현재 문서의 문단 스타일을 읽지 못했습니다.",L"일괄처리",MB_OK|MB_ICONWARNING);return FALSE;}
  std::vector<BatchDocStyle> characterStyles;if(!batchStyles(hwp,characterStyles,true))return FALSE;
  NativePreset markdownPreset=NativeTableAutomationPreset();std::set<std::wstring> missingParagraph,missingCharacter;bool hasMarkdown=false;
  auto missingStyle=[](const std::vector<BatchDocStyle>& available,const std::wstring& name){return !name.empty()&&name!=L"(적용 안 함)"&&!batchResolve(available,name);};
  for(size_t i=0;i<targets.size();++i){
   if(i<reportCount)continue;
   const auto target=targets[i];if(!hwp.SetPos(target.list,target.para,0))throw std::runtime_error("preflight position failed");
   BatchPosition actual;hwp.GetPos(&actual.list,&actual.para,&actual.pos);if(actual.list!=target.list||actual.para!=target.para)throw std::runtime_error("preflight position mismatch");
   if(!tableRules&&batchInTable(hwp))continue;
   std::wstring text;if(!batchParagraph(hwp,target.list,target.para,text))throw std::runtime_error("preflight paragraph failed");
   if(!tableRules){
    std::vector<std::wstring> lines;size_t last=i;std::vector<std::vector<std::wstring>> rows;std::vector<NativeHtmlTableMerge> merges;
    if(batchTextTable(hwp,targets,i,lines,last,rows,merges)&&batchTableWithinSelection(hwp,targets,i,last,lines,mode,start,selectionEnd)){
     hasMarkdown=true;
     for(const auto& row:rows)for(const auto& cell:row){
      auto match=FindNativeOutlineRule(cell,set,true);if(match.entry&&missingStyle(styles,match.entry->name))missingParagraph.insert(match.entry->name);
      for(const auto& rule:set.rules){if(!rule.enabled||rule.targetKey==L"body"||FindInlineRanges(cell,rule,set).empty())continue;const NativeStyleEntryData* entry=nullptr;for(const auto& candidate:set.characterEntries)if(std::find(candidate.roleValues.begin(),candidate.roleValues.end(),rule.role)!=candidate.roleValues.end()){entry=&candidate;break;}if(!entry)missingCharacter.insert(L"역할: "+rule.role);else if(missingStyle(characterStyles,entry->name))missingCharacter.insert(entry->name);}
     }
     i=last;continue;
    }
   }
   auto match=FindNativeOutlineRule(text,set,tableRules);
   bool title=match.entry&&!tableRules&&std::find(match.entry->roleValues.begin(),match.entry->roleValues.end(),L"title_number_box")!=match.entry->roleValues.end()&&NativeTitleBoxEnabled();
   if(title)continue;
   if(match.entry&&missingStyle(styles,match.entry->name))missingParagraph.insert(match.entry->name);
   for(const auto& rule:set.rules){
    if(!rule.enabled||(tableRules?rule.targetKey==L"body":rule.targetKey==L"table")||FindInlineRanges(text,rule,set).empty())continue;
    const NativeStyleEntryData* entry=nullptr;for(const auto& candidate:set.characterEntries)if(std::find(candidate.roleValues.begin(),candidate.roleValues.end(),rule.role)!=candidate.roleValues.end()){entry=&candidate;break;}
    if(!entry)missingCharacter.insert(L"역할: "+rule.role);else if(missingStyle(characterStyles,entry->name))missingCharacter.insert(entry->name);
   }
  }
  if(hasMarkdown){
   auto prepareTableStyle=[&](std::wstring& name,const std::vector<BatchDocStyle>& available,std::set<std::wstring>& missing){if(name.empty()||name==L"(적용 안 함)")return;if(const auto* resolved=batchResolve(available,name))name=resolved->name;else{missing.insert(name);name.clear();}};
   if(markdownPreset.applyContentStyle)prepareTableStyle(markdownPreset.paragraphStyle,styles,missingParagraph);
   prepareTableStyle(markdownPreset.titleParagraphStyle,styles,missingParagraph);
   prepareTableStyle(markdownPreset.titleCharacterStyle,characterStyles,missingCharacter);
  }
  if(!missingParagraph.empty()||!missingCharacter.empty()){
   std::wstring prompt=L"현재 문서에 이번 작업에 필요한 스타일이 없습니다.";
   if(!missingParagraph.empty()){prompt+=L"\n\n문단 스타일:";for(const auto& name:missingParagraph)prompt+=L"\n- "+name;}
   if(!missingCharacter.empty()){prompt+=L"\n\n글자 스타일 또는 역할:";for(const auto& name:missingCharacter)prompt+=L"\n- "+name;}
   prompt+=L"\n\n누락된 스타일 적용을 건너뛰고 나머지 작업을 진행하시겠습니까?";
   if(MessageBoxW(GetForegroundWindow(),prompt.c_str(),L"일괄처리 - 스타일 확인",MB_YESNO|MB_ICONWARNING|MB_DEFBUTTON2)!=IDYES){
    batchRun(hwp,L"Cancel");if(!tableSelection&&mode!=0&&start.list==selectionEnd.list){hwp.SetPos(start.list,start.para,start.pos);hwp.SelectText(start.para,start.pos,selectionEnd.para,selectionEnd.pos);}else hwp.SetPos(original.list,original.para,original.pos);return FALSE;
   }
  }
  for(const auto& target:targets){
   if(!tableRules){if(!hwp.SetPos(target.list,target.para,0))throw std::runtime_error("bracket paragraph");if(batchInTable(hwp))continue;}
   std::wstring paragraph;if(!batchParagraph(hwp,target.list,target.para,paragraph)||!batchConvertBrackets(hwp,target,paragraph))throw std::runtime_error("bracket conversion");
  }
  for(auto& line:reportLines)for(auto& c:line){if(c==L'「')c=L'｢';else if(c==L'」')c=L'｣';}
  if(!tableSelection&&mode!=0&&!batchRun(hwp,L"Cancel"))return FALSE;
  // 표 너비는 현재 쪽 여백을 기준으로 계산하므로 보고서 양식의 여백을 먼저 적용한다.
  if(reportCount&&hasMarkdown&&markdownPreset.fitWidth){
   if(!InitializeNativeReportTitleTemplate())throw std::runtime_error("report template initialization");
   std::wstring fieldsText;for(const auto& line:reportLines){if(!fieldsText.empty())fieldsText+=L"\n";fieldsText+=line;}
   std::map<std::wstring,std::wstring> fields;if(!reportFields(fieldsText,fields))throw std::runtime_error("report fields");
   BoxFiles files;if(!files.create())throw std::runtime_error("temporary file");
   ReportMargins margins;std::wstring reason;
   if(!titlezip::buildReport(NativeConfigFolder()+L"\\templates\\builtin\\보고서_제목.hwpx",files.filled,fields,margins,reason)){MessageBoxW(nullptr,(L"보고서 양식을 준비하지 못했습니다. "+reason).c_str(),L"일괄처리",MB_OK|MB_ICONWARNING);return FALSE;}
   if(!hwp.SetPos(0,0,0)||!reportMargins(hwp,margins)){MessageBoxW(nullptr,L"보고서 쪽 여백을 적용하지 못해 일괄처리를 중단했습니다. 쪽 편집 용지를 확인해 주세요.",L"일괄처리",MB_OK|MB_ICONWARNING);return FALSE;}
  }
  bool batchAborted=false;
  for(size_t targetIndex=0;targetIndex<targets.size();++targetIndex){
   if(targetIndex<reportCount)continue;
   const auto target=targets[targetIndex];
   const long para=target.para,currentList=target.list;
   if(!hwp.SetPos(currentList,para,0)){++skipped;continue;}BatchPosition origin;hwp.GetPos(&origin.list,&origin.para,&origin.pos);if(origin.list!=currentList||origin.para!=para){++skipped;continue;}if(!tableRules&&batchInTable(hwp)){++skipped;continue;}
   std::wstring text;if(!batchParagraph(hwp,currentList,para,text)){++skipped;continue;}
   if(!tableRules){
    std::vector<std::wstring> lines;size_t last=targetIndex;
    std::vector<std::vector<std::wstring>> rows;std::vector<NativeHtmlTableMerge> merges;
    if(batchTextTable(hwp,targets,targetIndex,lines,last,rows,merges)&&batchTableWithinSelection(hwp,targets,targetIndex,last,lines,mode,start,selectionEnd)){
     const long endPara=targets[last].para;
     BatchPosition firstPos,lastPos;
     batchRun(hwp,L"Cancel");
     bool selected=hwp.SetPos(currentList,para,0)!=FALSE;
     if(selected){hwp.GetPos(&firstPos.list,&firstPos.para,&firstPos.pos);selected=firstPos.list==currentList&&firstPos.para==para;}
     if(selected)selected=hwp.SetPos(currentList,endPara,0)!=FALSE;
     if(selected){hwp.GetPos(&lastPos.list,&lastPos.para,&lastPos.pos);selected=lastPos.list==currentList&&lastPos.para==endPara;}
     if(selected)selected=hwp.SetPos(currentList,para,firstPos.pos)!=FALSE&&hwp.SelectText(para,firstPos.pos,endPara,lastPos.pos+static_cast<long>(lines.back().size()))!=FALSE;
     if(!selected){MessageBoxW(nullptr,L"텍스트 표 범위를 선택하지 못해 일괄처리를 중단했습니다.",L"일괄처리",MB_OK|MB_ICONWARNING);batchAborted=true;break;}
     BatchPosition selectedStart,selectedEnd;
     if(batchSelected(hwp,selectedStart,selectedEnd)&&(selectedStart.list!=currentList||selectedStart.para!=para||selectedStart.pos!=firstPos.pos||selectedEnd.list!=currentList||selectedEnd.para!=endPara||selectedEnd.pos!=lastPos.pos+static_cast<long>(lines.back().size()))){MessageBoxW(nullptr,L"텍스트 표의 선택 범위가 일치하지 않아 일괄처리를 중단했습니다.",L"일괄처리",MB_OK|MB_ICONWARNING);batchAborted=true;break;}
     MarkdownCellContext cellContext{set,styles,characterStyles,changed,skipped,partial,inlineApplied,inlineFailed,missingRoles,rows.size(),rows[0].size()};
     if(!ConvertNativeMarkdownRows(hwp,markdownPreset,rows,batchMarkdownCells,&cellContext,&merges)){MessageBoxW(nullptr,L"텍스트 표 변환이 완료되지 않아 일괄처리를 중단했습니다. 문서를 확인해 주세요.",L"일괄처리",MB_OK|MB_ICONWARNING);batchAborted=true;break;}
     ++markdownTables;long removed=static_cast<long>(last-targetIndex);for(size_t i=last+1;i<targets.size();++i)targets[i].para-=removed;
     if(selectionEnd.list==currentList&&selectionEnd.para>endPara)selectionEnd.para-=removed;
     targetIndex=last;continue;
    }
   }
   BatchInlineGuard inlineGuard{hwp,currentList,para,set,characterStyles,inlineApplied,inlineFailed,missingRoles,tableRules};
   auto match=FindNativeOutlineRule(text,set,tableRules);if(!match.entry)continue;
   const auto& entry=*match.entry;bool restart=false;int continuationLevel=0;
   if(!entry.numberingGroupKey.empty()&&entry.numberingLevelValue>0){auto it=continuedLevels.find(entry.numberingGroupKey);if(it!=continuedLevels.end()){continuationLevel=it->second;if(entry.numberingLevelValue<continuationLevel){continuedLevels.erase(it);continuationLevel=0;}}}
   if(!entry.numberingGroupKey.empty()&&entry.numberingLevelValue>0){auto& seen=seenLevels[entry.numberingGroupKey];auto& reset=resetLevels[entry.numberingGroupKey];int level=entry.numberingLevelValue,previous=lastLevels[entry.numberingGroupKey];restart=entry.numberingRestart&&(reset.count(level)||(previous>0&&previous<level));reset.erase(level);for(int old:seen)if(old>level)reset.insert(old);seen.insert(level);lastLevels[entry.numberingGroupKey]=level;}
   const bool titleRole=!tableRules&&std::find(entry.roleValues.begin(),entry.roleValues.end(),L"title_number_box")!=entry.roleValues.end()&&NativeTitleBoxEnabled();
   if(titleRole){
    inlineGuard.active=false;
    std::wstring title=boxTitle(text.substr(match.prefixLength));if(title.empty()){++skipped;continue;}
    auto configured=entry.templateFile;if(configured.empty()){auto it=set.roleTemplates.find(L"title_number_box");if(it!=set.roleTemplates.end())configured=it->second;}if(configured.empty())configured=NativeTitleBoxDefaultTemplate();
    configured=boxNormalizePath(configured);const std::wstring marker=boxMarker(configured),source=boxResolvePath(configured);
    std::vector<int> all,before;COleVariant xml(hwp.GetTextFile(L"HWPML2X",L""));if(!boxReadNumbers(xml,marker,all)){MessageBoxW(nullptr,L"기존 번호박스 목록을 읽지 못해 처리를 중단했습니다.",L"일괄처리",MB_OK|MB_ICONWARNING);batchAborted=true;break;}
    bool readBefore=boxNumbersBefore(hwp,currentList,para,marker,before);int number=1;if(restart)number=1;else if(readBefore&&!before.empty())number=before.back()+1;else if(!readBefore&&!all.empty())number=*std::max_element(all.begin(),all.end())+1;
    BoxFiles files;if(!boxPrepare(source,title,marker,number,files)){CStringW message;message.Format(L"번호박스 양식을 읽거나 준비하지 못해 해당 문단을 건너뛰었습니다.\n\n%s\n\n오류 내용:\n%s",source.c_str(),boxError(files).c_str());MessageBoxW(nullptr,message,L"일괄처리",MB_OK|MB_ICONWARNING);++skipped;continue;}
    if(!hwp.SetPos(currentList,para,0)){++skipped;continue;}hwp.GetPos(&origin.list,&origin.para,&origin.pos);
    if(origin.list!=currentList||origin.para!=para||!batchSelectText(hwp,currentList,para,origin.pos,origin.pos+(long)text.size())||!batchRun(hwp,L"Delete")){++skipped;continue;}
    ++partial;if(!hwp.SetPos(currentList,para,0)||!boxInsert(hwp,files.filled)){MessageBoxW(nullptr,L"번호박스 삽입이 실패하여 처리를 중단했습니다. 방금 문단을 확인하고 필요하면 실행 취소해 주세요.",L"일괄처리",MB_OK|MB_ICONWARNING);batchAborted=true;break;}
    --partial;++boxes;if(restart&&!entry.numberingGroupKey.empty()){++numberRestarted;continuedLevels[entry.numberingGroupKey]=entry.numberingLevelValue;}if(!all.empty()&&(!readBefore||all.size()>before.size()))followingBoxes=true;continue;
   }
   const auto* style=batchResolve(styles,match.entry->name);if(!style){++skipped;continue;}
   const long markerEnd=origin.pos+(long)match.prefixLength;
   bool deleted=batchSelectText(hwp,currentList,para,origin.pos,markerEnd)&&batchRun(hwp,L"Delete");
   if(deleted)++partial;
   std::wstring remaining;if(!batchParagraph(hwp,currentList,para,remaining)){batchRun(hwp,L"Cancel");if(!deleted)++skipped;continue;}
   if(!hwp.SetPos(currentList,para,0)){if(!deleted)++skipped;continue;}
   BatchPosition updated;hwp.GetPos(&updated.list,&updated.para,&updated.pos);
   if(updated.list!=currentList||updated.para!=para||!batchSelectText(hwp,currentList,para,updated.pos,updated.pos+(long)remaining.size())||!batchApplyStyle(hwp,style->id)){
    batchRun(hwp,L"Cancel");if(!deleted)++skipped;continue;
   }
   if(deleted){
    --partial;++changed;
    if(restart){auto result=batchNumberParagraph(hwp,currentList,para,true);if(result==BatchNumberResult::Applied){++numberRestarted;continuedLevels[entry.numberingGroupKey]=entry.numberingLevelValue;}else if(result==BatchNumberResult::Failed)++numberFailed;}
    else if(continuationLevel&&continuationLevel==entry.numberingLevelValue){auto result=batchNumberParagraph(hwp,currentList,para,false);if(result==BatchNumberResult::Applied)++numberContinued;else if(result==BatchNumberResult::Failed)++numberFailed;}
   }else ++styleOnly;
  }
  if(reportCount&&!batchAborted){
   for(size_t i=0;i<reportCount;++i){std::wstring current;if(!batchParagraph(hwp,0,(long)i,current)||current!=reportLines[i])throw std::runtime_error("report fields changed");}
   batchRun(hwp,L"Cancel");const long last=(long)reportCount-1;BatchPosition lastStart;
   if(!hwp.SetPos(0,last,0))throw std::runtime_error("report end position");hwp.GetPos(&lastStart.list,&lastStart.para,&lastStart.pos);
   const long lastEnd=lastStart.pos+(long)reportLines.back().size();
   if(lastStart.list!=0||lastStart.para!=last||!hwp.SetPos(0,0,start.pos)||!hwp.SelectText(0,start.pos,last,lastEnd))throw std::runtime_error("report selection");
   BatchPosition a,b;if(!batchSelected(hwp,a,b)||a.list!=0||a.para!=0||a.pos!=start.pos||b.list!=0||b.para!=last||b.pos!=lastEnd)throw std::runtime_error("report selection mismatch");
   COleVariant selected(hwp.GetTextFile(L"TEXT",L"saveblock"));std::wstring actual=selected.vt==VT_BSTR&&selected.bstrVal?std::wstring(selected.bstrVal,SysStringLen(selected.bstrVal)):L"";
   std::wistringstream lines(actual);std::wstring line;for(const auto& expected:reportLines){if(!std::getline(lines,line)||reportTrim(line)!=reportTrim(expected))throw std::runtime_error("report selected text mismatch");}while(std::getline(lines,line))if(!reportTrim(line).empty())throw std::runtime_error("extra report selection");
   if(!OnReportTitle(hwp))return FALSE;
  }else{batchRun(hwp,L"Cancel");hwp.SetPos(original.list,original.para,original.pos);}
  if(!skipped && !partial && !styleOnly && !numberFailed && !inlineFailed && !cellsUnreadable && !followingBoxes && missingRoles.empty() && missingParagraph.empty() && missingCharacter.empty())return TRUE;
  CStringW result,line;auto appendCount=[&](LPCWSTR label,long count){if(!count)return;line.Format(L"%s: %ld개\n",label,count);result+=line;};
  appendCount(L"건너뛴 문단",skipped);appendCount(L"처리가 완료되지 않은 문단",partial);appendCount(L"식별자를 제거하지 못한 문단",styleOnly);appendCount(L"번호 처리 실패",numberFailed);appendCount(L"인라인 처리 실패",inlineFailed);appendCount(L"읽지 못했거나 빈 셀",cellsUnreadable);
  if(followingBoxes)result+=L"\n기존 번호박스 앞에 삽입했습니다. 뒤쪽 번호를 확인해 주세요.\n";
  if(!missingRoles.empty()){result+=L"\n문서에 연결된 글자 스타일이 없는 역할:";for(const auto& role:missingRoles){result+=L"\n- ";result+=role.c_str();}}if(!missingParagraph.empty()){result+=L"\n\n건너뛴 문단 스타일:";for(const auto& name:missingParagraph){result+=L"\n- ";result+=name.c_str();}}if(!missingCharacter.empty()){result+=L"\n\n건너뛴 글자 스타일 또는 역할:";for(const auto& name:missingCharacter){result+=L"\n- ";result+=name.c_str();}}MessageBoxW(nullptr,result,L"일괄처리 결과",MB_OK|MB_ICONWARNING);return TRUE;
 }catch(CException* error){error->Delete();}catch(...){}
 try{batchRun(hwp,L"Cancel");if(haveOriginal)hwp.SetPos(original.list,original.para,original.pos);}catch(...){}
 CStringW error;error.Format(L"처리 중 오류가 발생했습니다. 적용 완료 %ld개, 식별자만 제거 %ld개, 스타일만 적용 %ld개입니다. 문서를 확인해 주세요.",changed,partial,styleOnly);MessageBoxW(nullptr,error,L"일괄처리 중단",MB_OK|MB_ICONWARNING);return FALSE;
}

BOOL OnMarkdownWithRules(CHwpObject& hwp){
 try{
  if(hwp.get_SelectionMode()==0){MessageBoxW(nullptr,L"변환할 Markdown 또는 HTML 표 텍스트를 먼저 선택하세요.",L"텍스트 → 표",MB_OK|MB_ICONWARNING);return FALSE;}
  COleVariant selected(hwp.GetTextFile(L"TEXT",L"saveblock"));std::wstring text=selected.vt==VT_BSTR&&selected.bstrVal?std::wstring(selected.bstrVal,SysStringLen(selected.bstrVal)):L"";
  std::vector<std::vector<std::wstring>> rows;std::vector<NativeHtmlTableMerge> merges;
  if(!ParseNativeMarkdownText(text,rows)&&!ParseNativeHtmlTable(text,rows,&merges)){MessageBoxW(nullptr,L"Markdown 또는 HTML 표 전체를 선택하세요. 표 구조와 병합 범위를 확인해 주세요.",L"텍스트 → 표",MB_OK|MB_ICONWARNING);return FALSE;}
  auto set=LoadNativeStyleSet();std::vector<BatchDocStyle> styles,characters;
  if(!batchStyles(hwp,styles)||!batchStyles(hwp,characters,true)){MessageBoxW(nullptr,L"현재 문서의 스타일을 읽지 못했습니다.",L"텍스트 → 표",MB_OK|MB_ICONWARNING);return FALSE;}
  NativePreset preset=NativeTableAutomationPreset();std::set<std::wstring> missingParagraph,missingCharacter,missingRoles;
  auto missingStyle=[](const std::vector<BatchDocStyle>& available,const std::wstring& name){return !name.empty()&&name!=L"(적용 안 함)"&&!batchResolve(available,name);};
  for(const auto& row:rows)for(const auto& cell:row){
   auto match=FindNativeOutlineRule(cell,set,true);if(match.entry&&missingStyle(styles,match.entry->name))missingParagraph.insert(match.entry->name);
   for(const auto& rule:set.rules){if(!rule.enabled||rule.targetKey==L"body"||FindInlineRanges(cell,rule,set).empty())continue;const NativeStyleEntryData* entry=nullptr;for(const auto& candidate:set.characterEntries)if(std::find(candidate.roleValues.begin(),candidate.roleValues.end(),rule.role)!=candidate.roleValues.end()){entry=&candidate;break;}if(!entry)missingCharacter.insert(L"역할: "+rule.role);else if(missingStyle(characters,entry->name))missingCharacter.insert(entry->name);}
  }
  auto prepare=[&](std::wstring& name,const std::vector<BatchDocStyle>& available,std::set<std::wstring>& missing){if(name.empty()||name==L"(적용 안 함)")return;if(const auto* resolved=batchResolve(available,name))name=resolved->name;else{missing.insert(name);name.clear();}};
  if(preset.applyContentStyle)prepare(preset.paragraphStyle,styles,missingParagraph);
  prepare(preset.titleParagraphStyle,styles,missingParagraph);prepare(preset.titleCharacterStyle,characters,missingCharacter);
  if(!missingParagraph.empty()||!missingCharacter.empty()){
   std::wstring prompt=L"현재 문서에 이번 작업에 필요한 스타일이 없습니다.";
   if(!missingParagraph.empty()){prompt+=L"\n\n문단 스타일:";for(const auto& name:missingParagraph)prompt+=L"\n- "+name;}
   if(!missingCharacter.empty()){prompt+=L"\n\n글자 스타일 또는 역할:";for(const auto& name:missingCharacter)prompt+=L"\n- "+name;}
   prompt+=L"\n\n누락된 스타일 적용을 건너뛰고 나머지 작업을 진행하시겠습니까?";
   if(MessageBoxW(GetForegroundWindow(),prompt.c_str(),L"텍스트 → 표 - 스타일 확인",MB_YESNO|MB_ICONWARNING|MB_DEFBUTTON2)!=IDYES)return FALSE;
  }
  long changed=0,skipped=0,partial=0,inlineApplied=0,inlineFailed=0;
  MarkdownCellContext context{set,styles,characters,changed,skipped,partial,inlineApplied,inlineFailed,missingRoles,rows.size(),rows[0].size()};
  if(!ConvertNativeMarkdownRows(hwp,preset,rows,batchMarkdownCells,&context,&merges))return FALSE;
  if(skipped||partial||inlineFailed||!missingRoles.empty()){MessageBoxW(nullptr,L"표는 만들었지만 일부 셀의 스타일을 적용하지 못했습니다. 문서와 스타일 설정을 확인해 주세요.",L"텍스트 → 표",MB_OK|MB_ICONWARNING);}
  return TRUE;
 }catch(CException* error){error->Delete();}catch(...){}
 MessageBoxW(nullptr,L"텍스트 표 처리 중 오류가 발생했습니다. 문서를 확인해 주세요.",L"텍스트 → 표",MB_OK|MB_ICONWARNING);return FALSE;
}
