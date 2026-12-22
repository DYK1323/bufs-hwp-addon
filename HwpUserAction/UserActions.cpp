#include "stdafx.h"
#include "document_style_match.h"

#include "native_presets.h"
#include "native_prompt.h"

#include "native_tables.h"
#include "native_caption_parser.h"
#include "native_date.h"
#include "native_linebreak.h"
#include "native_excel.h"
#include "native_regulation.h"
#include "../Objects/HwpObjects/CDHwpAction.h"


#include <vector>
#include <tuple>
#include <stdexcept>
#include <regex>
#include <algorithm>
#include <atlbase.h>
#include <msxml6.h>
#include <commctrl.h>
#include <commdlg.h>
#pragma comment(lib,"comdlg32.lib")
#pragma comment(lib,"comctl32.lib")

#include "native_diag.h"

BOOL OnInitialLoad(CHwpObject&) { DiagStage()=L"표 설정 읽기"; NativePresetNames(); DiagStage()=L"스타일 설정 만들기"; InitializeNativeStyleSets(); DiagStage()=L"번호박스 양식 만들기"; if(!InitializeNativeTitleBoxTemplate()) MessageBoxW(nullptr,L"기본 대제목 번호박스 양식을 사용자 설정 폴더에 만들지 못했습니다.",L"BUFS 추가기능",MB_OK|MB_ICONWARNING); return TRUE; }

BOOL OnLoad(CHwpObject& hwp) {

 CXHwpWindows windows; CXHwpWindow window; CXHwpToolbarLayout layout;

 DiagStage()=L"창 정보";
 windows.AttachDispatch(hwp.get_XHwpWindows(),TRUE);

 window.AttachDispatch(windows.get_Active_XHwpWindow(),TRUE);

 layout.AttachDispatch(window.get_XHwpToolbarLayout(),TRUE);

 CStringW layoutPath; layoutPath.Format(L"%s\\%lu", _T(USERACTION_SERIALIZE_PATH), GetCurrentProcessId());
 DiagStage()=L"도구상자 저장 경로";
 layout.ChangeSerializePath(layoutPath);

 if(!layout.IsNewSerializePath()) return TRUE;

 DiagStage()=L"BUFS 탭 만들기";
 CXHncToolBoxToolbar toolbox; toolbox.AttachDispatch(layout.GetToolBoxToolBar());

 CXHncToolBoxTab tab; tab.AttachDispatch(toolbox.InsertToolBoxTab(-1,_T(USERTOOLBOXTAB_UID),L"BUFS"));

 CXHncToolBox box; box.AttachDispatch(tab.InsertToolBox(-1,_T(USERTOOLBOX_UID),L"표 작업"));

 CXHncToolBoxLayout boxLayout; boxLayout.AttachDispatch(box.GetLayout(0));

 CXHncToolBoxGroup group; group.AttachDispatch(boxLayout.InsertGroup(-1,_T(USERTOOLBOXGROUP_UID),HFTBDT_GROUP_LARGEICON,1,5));

 const wchar_t* labels[]={L"표 설정",L"표 자동화",L"표 프리셋 ▾",L"Markdown/HTML → 표"};

 const wchar_t* ids[]={_T(BUFS_SETTINGS),_T(BUFS_AUTO),_T(BUFS_PRESET),_T(BUFS_MARKDOWN)};

 for(size_t i=0;i<NELEM(labels);++i){LPDISPATCH b=toolbox.CreateToolBoxItemButtonEx(labels[i],ids[i],STDTB_BTN,3);if(b){group.InsertItem(-1,b);b->Release();}}
 LPDISPATCH applyCaptionButton=toolbox.CreateToolBoxItemButtonEx(L"캡션 원클릭",_T(BUFS_CAPTION_APPLY),STDTB_BTN,3);
 if(applyCaptionButton){group.InsertItem(-1,applyCaptionButton);applyCaptionButton->Release();}
 CXHncToolBoxGroup numberGroup;numberGroup.AttachDispatch(boxLayout.InsertGroup(-1,_T(USERNUMBERGROUP_UID),HFTBDT_GROUP_ROW_COL,3,1));
 LPDISPATCH tableNumber=toolbox.CreateToolBoxItemButtonEx(L"표 번호",_T(BUFS_CAPTION_CHECK),STDTB_BTN,3);
 if(tableNumber){numberGroup.InsertItem(-1,tableNumber);tableNumber->Release();}
 LPDISPATCH figureNumber=toolbox.CreateToolBoxItemButtonEx(L"그림 번호",_T(BUFS_FIGURE_NUMBER),STDTB_BTN,3);
 if(figureNumber){numberGroup.InsertItem(-1,figureNumber);figureNumber->Release();}
 LPDISPATCH excelButton=toolbox.CreateToolBoxItemButtonEx(L"엑셀표 정리",_T(BUFS_EXCEL_CLEAN),STDTB_BTN,3);
 if(excelButton){numberGroup.InsertItem(-1,excelButton);excelButton->Release();}
 CXHncToolBoxGroup titleCellGroup;titleCellGroup.AttachDispatch(boxLayout.InsertGroup(-1,_T(USERTITLECELLGROUP_UID),HFTBDT_GROUP_ROW_COL,3,1));
 LPDISPATCH titleCellButton=toolbox.CreateToolBoxItemButtonEx(L"제목셀 자동화",_T(BUFS_TITLE_CELL),STDTB_BTN,3);
 if(titleCellButton){titleCellGroup.InsertItem(-1,titleCellButton);titleCellButton->Release();}
 CXHncToolBoxGroup marginGroup;marginGroup.AttachDispatch(boxLayout.InsertGroup(-1,_T(USERMARGINGROUP_UID),HFTBDT_GROUP_ROW_COL,3,1));
 const wchar_t* marginLabels[]={L"\uc5ec\ubc31 \uc124\uc815",L"\uc5ec\ubc31 \uc81c\uac70"};
 const wchar_t* marginIds[]={_T(BUFS_MARGIN_APPLY),_T(BUFS_MARGIN_CLEAR)};
 for(int i=0;i<2;++i){LPDISPATCH b=toolbox.CreateToolBoxItemButtonEx(marginLabels[i],marginIds[i],STDTB_BTN,3);if(b){marginGroup.InsertItem(-1,b);b->Release();}}


 DiagStage()=L"스타일 묶음";
 CXHncToolBox styleBox; styleBox.AttachDispatch(tab.InsertToolBox(0,_T(USERSTYLEBOX_UID),L"스타일"));
 CXHncToolBoxLayout styleLayout; styleLayout.AttachDispatch(styleBox.GetLayout(0));
 CXHncToolBoxGroup styleGroup; styleGroup.AttachDispatch(styleLayout.InsertGroup(-1,_T(USERSTYLEGROUP_UID),HFTBDT_GROUP_LARGEICON,1,2));
 LPDISPATCH batchButton=toolbox.CreateToolBoxItemButtonEx(L"일괄처리",_T(BUFS_BATCH_OUTLINE),STDTB_BTN,3);
 if(batchButton){styleGroup.InsertItem(-1,batchButton);batchButton->Release();}
 LPDISPATCH styleButton=toolbox.CreateToolBoxItemButtonEx(L"스타일 관리",_T(BUFS_STYLE_COMPARE),STDTB_BTN,3);
 if(styleButton){styleGroup.InsertItem(-1,styleButton);styleButton->Release();}
 CXHncToolBoxGroup promptGroup;promptGroup.AttachDispatch(styleLayout.InsertGroup(-1,_T(USERPROMPTGROUP_UID),HFTBDT_GROUP_ROW_COL,3,1));
 LPDISPATCH promptButton=toolbox.CreateToolBoxItemButtonEx(L"프롬프트 복사",_T(BUFS_PROMPT_COPY),STDTB_BTN,3);
 if(promptButton){promptGroup.InsertItem(-1,promptButton);promptButton->Release();}
 LPDISPATCH lineButton=toolbox.CreateToolBoxItemButtonEx(L"줄바꿈 정리",_T(BUFS_LINEBREAK),STDTB_BTN,3);
 if(lineButton){promptGroup.InsertItem(-1,lineButton);lineButton->Release();}
 LPDISPATCH terminologyButton=toolbox.CreateToolBoxItemButtonEx(L"용어통일",_T(BUFS_TERMINOLOGY),STDTB_BTN,3);
 if(terminologyButton){promptGroup.InsertItem(-1,terminologyButton);terminologyButton->Release();}
 CXHncToolBoxGroup logoGroup;logoGroup.AttachDispatch(styleLayout.InsertGroup(-1,_T(USERLOGOGROUP_UID),HFTBDT_GROUP_LARGEICON,1,1));
 LPDISPATCH logoButton=toolbox.CreateToolBoxItemButtonEx(L"\ub85c\uace0 \uc0bd\uc785",_T(BUFS_INSERT_LOGO),STDTB_BTN,3);
 if(logoButton){logoGroup.InsertItem(-1,logoButton);logoButton->Release();}


 DiagStage()=L"날짜 묶음";
 CXHncToolBox dateBox;dateBox.AttachDispatch(tab.InsertToolBox(-1,_T(USERDATEBOX_UID),L"날짜·요일"));
 CXHncToolBoxLayout dateLayout;dateLayout.AttachDispatch(dateBox.GetLayout(0));
 CXHncToolBoxGroup dateGroup;dateGroup.AttachDispatch(dateLayout.InsertGroup(-1,_T(USERDATEGROUP_UID),HFTBDT_GROUP_ROW_COL,3,2));
 const wchar_t* dateLabels[]={L"0000년 0월 0일",L"0000. 0. 0.",L"0000. 00. 00.",L"요일 추가",L"요일 제거"};
 const wchar_t* dateIds[]={_T(BUFS_DATE_KOREAN),_T(BUFS_DATE_DOT),_T(BUFS_DATE_PADDED),_T(BUFS_WEEKDAY_ADD),_T(BUFS_WEEKDAY_REMOVE)};
 for(int i=0;i<5;++i){LPDISPATCH b=toolbox.CreateToolBoxItemButtonEx(dateLabels[i],dateIds[i],STDTB_BTN,3);if(b){dateGroup.InsertItem(-1,b);b->Release();}}

 DiagStage()=L"문단 탭 묶음";
 CXHncToolBox tabBox;tabBox.AttachDispatch(tab.InsertToolBox(-1,_T(USERTABBOX_UID),L"\ubb38\ub2e8 \ud0ed"));
 CXHncToolBoxLayout tabLayout;tabLayout.AttachDispatch(tabBox.GetLayout(0));
 CXHncToolBoxGroup tabGroup;tabGroup.AttachDispatch(tabLayout.InsertGroup(-1,_T(USERTABGROUP_UID),HFTBDT_GROUP_ROW_COL,3,1));
 LPDISPATCH autoTab=toolbox.CreateToolBoxItemButtonEx(L"\uc624\ub978\ucabd \uc790\ub3d9\ud0ed",_T(BUFS_AUTO_RIGHT_TAB),STDTB_BTN,3);if(autoTab){tabGroup.InsertItem(-1,autoTab);autoTab->Release();}
 LPDISPATCH dottedTab=toolbox.CreateToolBoxItemButtonEx(L"\ubaa9\ucc28\u22ef\u22ef1",_T(BUFS_DOTTED_TAB),STDTB_BTN,3);if(dottedTab){tabGroup.InsertItem(-1,dottedTab);dottedTab->Release();}
 LPDISPATCH regulationButton=toolbox.CreateToolBoxItemButtonEx(L"\uaddc\uc815\uba85 \uad04\ud638",_T(BUFS_REGULATION),STDTB_BTN,3);if(regulationButton){tabGroup.InsertItem(-1,regulationButton);regulationButton->Release();}
 DiagStage()=L"그림 묶음";
 CXHncToolBox pictureBox;pictureBox.AttachDispatch(tab.InsertToolBox(-1,_T(USERPICTUREBOX_UID),L"\uadf8\ub9bc"));
 CXHncToolBoxLayout pictureLayout;pictureLayout.AttachDispatch(pictureBox.GetLayout(0));
 CXHncToolBoxGroup pictureGroup;pictureGroup.AttachDispatch(pictureLayout.InsertGroup(-1,_T(USERPICTUREGROUP_UID),HFTBDT_GROUP_ROW_COL,3,1));
 const wchar_t* pictureLabels[]={L"\uadf8\ub9bc \uc140 \ub9de\ucda4",L"\uc67c\ucabd 90\ub3c4",L"\uc624\ub978\ucabd 90\ub3c4"};
 const wchar_t* pictureIds[]={_T(BUFS_PICTURE_FIT),_T(BUFS_PICTURE_LEFT),_T(BUFS_PICTURE_RIGHT)};
 for(int i=0;i<3;++i){LPDISPATCH b=toolbox.CreateToolBoxItemButtonEx(pictureLabels[i],pictureIds[i],STDTB_BTN,3);if(b){pictureGroup.InsertItem(-1,b);b->Release();}}
 return TRUE;

}

BOOL OnUserAction1(CHwpObject&){return TRUE;}

BOOL OnPromptCopy(CHwpObject&){
 try {
  std::wstring text;if(!BuildNativeStylePrompt(LoadNativeStyleSet(),text))throw std::runtime_error("no outline markers");
  std::wstring windowsText;windowsText.reserve(text.size()+32);
  for(wchar_t ch:text){if(ch==L'\n')windowsText+=L'\r';windowsText+=ch;}
  HGLOBAL memory=GlobalAlloc(GMEM_MOVEABLE,(windowsText.size()+1)*sizeof(wchar_t));
  if(!memory)throw std::runtime_error("clipboard allocation");
  void* buffer=GlobalLock(memory);if(!buffer){GlobalFree(memory);throw std::runtime_error("clipboard lock");}
  memcpy(buffer,windowsText.c_str(),(windowsText.size()+1)*sizeof(wchar_t));GlobalUnlock(memory);
  if(!OpenClipboard(GetForegroundWindow())){GlobalFree(memory);throw std::runtime_error("clipboard open");}
  bool ok=EmptyClipboard()&&SetClipboardData(CF_UNICODETEXT,memory);CloseClipboard();
  if(!ok){GlobalFree(memory);throw std::runtime_error("clipboard write");}
  return TRUE;
 }catch(...){MessageBoxW(GetForegroundWindow(),L"프롬프트를 만들거나 복사하지 못했습니다. 현재 스타일 세트에 식별자가 설정된 문단 스타일이 있는지 확인해 주세요.",L"프롬프트 복사",MB_OK|MB_ICONWARNING);return FALSE;}
}

BOOL OnPRESET(CHwpObject& hwp){
 HWND owner=GetActiveWindow();
 if(!owner){
  owner=GetForegroundWindow();
  DWORD ownerProcess=0;
  if(!owner||!GetWindowThreadProcessId(owner,&ownerProcess)||ownerProcess!=GetCurrentProcessId())return FALSE;
 }
 const auto presets=NativeTablePresetEntries();
 if(presets.empty())return FALSE;

 CMenu menu;
 if(!menu.CreatePopupMenu())return FALSE;
 for(size_t i=0;i<presets.size();++i){
  std::wstring caption;
  for(wchar_t ch:presets[i].name){
   if(ch==L'&')caption.push_back(L'&');
   caption.push_back(ch==L'\t'||ch==L'\r'||ch==L'\n'?L' ':ch);
  }
  if(!menu.AppendMenu(MF_STRING,i+1,caption.c_str()))return FALSE;
 }

 RECT bounds{};
 if(!GetWindowRect(owner,&bounds))return FALSE;
 POINT point{};
 if(!GetCursorPos(&point)||!PtInRect(&bounds,point)){
  point={bounds.left+(bounds.right-bounds.left)/2,bounds.top+GetSystemMetrics(SM_CYCAPTION)};
 }
 const UINT alignment=GetSystemMetrics(SM_MENUDROPALIGNMENT)?TPM_RIGHTALIGN:TPM_LEFTALIGN;
 const UINT choice=static_cast<UINT>(::TrackPopupMenu(menu.GetSafeHmenu(),
  TPM_RETURNCMD|TPM_NONOTIFY|alignment,point.x,point.y,0,owner,nullptr));
 if(!choice)return TRUE;

 NativePreset preset;
 if(choice>presets.size()||!ReadNativeTablePreset(presets[choice-1].id,preset)){
  MessageBoxW(owner,L"선택한 표 프리셋을 찾을 수 없습니다.",L"표 프리셋",MB_OK|MB_ICONWARNING);
  return FALSE;
 }
 return ApplyNativeTable(hwp,preset);
}

BOOL OnSETTINGS(CHwpObject& hwp){
 std::vector<std::wstring> paragraphs, characters;
 COleVariant doc(hwp.GetTextFile(L"HWPML2X",L""));
 if(doc.vt==VT_BSTR && doc.bstrVal){
  std::wstring xml(doc.bstrVal);
  std::wregex tag(L"<STYLE\\s[^>]*>",std::regex::icase), attr(L"([A-Za-z]+)=\"([^\"]*)\"");
  for(std::wsregex_iterator i(xml.begin(),xml.end(),tag),end;i!=end;++i){
   std::wstring element=i->str(),name,type;
   for(std::wsregex_iterator a(element.begin(),element.end(),attr);a!=end;++a){
    if((*a)[1].str()==L"Name")name=(*a)[2].str();
    if((*a)[1].str()==L"Type")type=(*a)[2].str();
   }
   if(!name.empty()){if(type==L"Char")characters.push_back(name);else if(type==L"Para")paragraphs.push_back(name);}
  }
 }
 SetNativeDocumentStyles(paragraphs,characters);
 ManageNativePresets(GetForegroundWindow());return TRUE;
}

BOOL OnAUTO(CHwpObject& hwp){return ApplyNativeTable(hwp,NativeTableAutomationPreset());}
BOOL OnTitleCell(CHwpObject& hwp){return ApplyNativeTitleCells(hwp,NativeTableAutomationPreset());}

BOOL OnMarkdownWithRules(CHwpObject& hwp);
BOOL OnMARKDOWN(CHwpObject& hwp){return OnMarkdownWithRules(hwp);}

namespace {
struct StyleComparison {
 std::vector<NativeStyleSetData> sets;
 std::vector<NativeTablePresetEntry> tablePresets;
 std::wstring activeName;
 std::vector<std::wstring> paragraphs, characters;
 bool documentAvailable=false;
 CHwpObject* hwp=nullptr;
 HWND setsList=nullptr, tabs=nullptr, table=nullptr, setName=nullptr, tablePreset=nullptr;
 NativeStyleSettingsSnapshot snapshot;
};

bool parseDocumentStyles(BSTR document, StyleComparison& data){
 if(!document)return false;
 CComPtr<IXMLDOMDocument> xml;
 if(FAILED(xml.CoCreateInstance(__uuidof(DOMDocument60))))return false;
 xml->put_async(VARIANT_FALSE);
 xml->put_resolveExternals(VARIANT_FALSE);
 xml->put_validateOnParse(VARIANT_FALSE);
 VARIANT_BOOL loaded=VARIANT_FALSE;
 if(FAILED(xml->loadXML(document,&loaded))||loaded!=VARIANT_TRUE)return false;
 CComPtr<IXMLDOMNodeList> styles;
 if(FAILED(xml->getElementsByTagName(CComBSTR(L"STYLE"),&styles))||!styles)return false;
 long count=0;styles->get_length(&count);
 for(long i=0;i<count;++i){
  CComPtr<IXMLDOMNode> node;styles->get_item(i,&node);
  CComQIPtr<IXMLDOMElement> element(node);if(!element)continue;
  CComVariant name,type;
  if(FAILED(element->getAttribute(CComBSTR(L"Name"),&name))||FAILED(element->getAttribute(CComBSTR(L"Type"),&type)))continue;
  if(name.vt!=VT_BSTR||!name.bstrVal||type.vt!=VT_BSTR||!type.bstrVal)continue;
  if(wcscmp(type.bstrVal,L"Para")==0)data.paragraphs.emplace_back(name.bstrVal,SysStringLen(name.bstrVal));
  else if(wcscmp(type.bstrVal,L"Char")==0)data.characters.emplace_back(name.bstrVal,SysStringLen(name.bstrVal));
 }
 if(!data.paragraphs.empty()||!data.characters.empty())return true;
 CComPtr<IXMLDOMNodeList> containers;
 if(FAILED(xml->getElementsByTagName(CComBSTR(L"STYLES"),&containers))||!containers)return false;
 long containerCount=0;return SUCCEEDED(containers->get_length(&containerCount))&&containerCount>0;
}

bool readDocumentStyles(CHwpObject& hwp, StyleComparison& data){
 data.paragraphs.clear();data.characters.clear();
 try {COleVariant document(hwp.GetTextFile(L"HWPML2X",L""));return document.vt==VT_BSTR&&parseDocumentStyles(document.bstrVal,data);}
 catch(CException* error){error->Delete();return false;}catch(...){return false;}
}

bool readHwpxHeader(const std::wstring& path,std::wstring& xmlText){
 wchar_t system[MAX_PATH];if(!GetSystemDirectoryW(system,MAX_PATH))return false;
 std::wstring executable=std::wstring(system)+L"\\tar.exe";
 std::wstring command=L"\""+executable+L"\" -xOf \""+path+L"\" Contents/header.xml";
 SECURITY_ATTRIBUTES security={sizeof(security),nullptr,TRUE};HANDLE readPipe=nullptr,writePipe=nullptr;
 if(!CreatePipe(&readPipe,&writePipe,&security,0))return false;
 SetHandleInformation(readPipe,HANDLE_FLAG_INHERIT,0);
 HANDLE nullFile=CreateFileW(L"NUL",GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,&security,OPEN_EXISTING,0,nullptr);
 STARTUPINFOW startup={sizeof(startup)};startup.dwFlags=STARTF_USESTDHANDLES;startup.hStdOutput=writePipe;startup.hStdError=nullFile;startup.hStdInput=GetStdHandle(STD_INPUT_HANDLE);
 PROCESS_INFORMATION process={};std::vector<wchar_t> mutableCommand(command.begin(),command.end());mutableCommand.push_back(0);
 bool started=nullFile!=INVALID_HANDLE_VALUE&&CreateProcessW(executable.c_str(),mutableCommand.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW,nullptr,nullptr,&startup,&process);
 CloseHandle(writePipe);if(nullFile!=INVALID_HANDLE_VALUE)CloseHandle(nullFile);if(!started){CloseHandle(readPipe);return false;}
 std::string bytes;bool valid=true,finished=false;ULONGLONG deadline=GetTickCount64()+15000;
 while(valid){DWORD available=0;if(!PeekNamedPipe(readPipe,nullptr,0,nullptr,&available,nullptr)){valid=false;break;}
  if(available){char buffer[4096];DWORD got=0;if(!ReadFile(readPipe,buffer,(std::min)(available,(DWORD)sizeof(buffer)),&got,nullptr)){valid=false;break;}bytes.append(buffer,got);if(bytes.size()>8*1024*1024){valid=false;break;}continue;}
  if(WaitForSingleObject(process.hProcess,10)==WAIT_OBJECT_0){finished=true;break;}
  if(GetTickCount64()>deadline){valid=false;break;}
 }
 if(!finished)TerminateProcess(process.hProcess,1);WaitForSingleObject(process.hProcess,1000);DWORD exitCode=1;GetExitCodeProcess(process.hProcess,&exitCode);
 CloseHandle(process.hThread);CloseHandle(process.hProcess);CloseHandle(readPipe);
 if(!valid||exitCode!=0||bytes.empty())return false;
 int size=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,bytes.data(),(int)bytes.size(),nullptr,0);if(size<=0)return false;
 xmlText.resize(size);return MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,bytes.data(),(int)bytes.size(),&xmlText[0],size)==size;
}
bool readHwpxStyles(const std::wstring& path,std::vector<std::wstring>& paragraphs,std::vector<std::wstring>& characters){
 std::wstring header;if(!readHwpxHeader(path,header))return false;
 CComPtr<IXMLDOMDocument> xml;if(FAILED(xml.CoCreateInstance(__uuidof(DOMDocument60))))return false;
 xml->put_async(VARIANT_FALSE);xml->put_resolveExternals(VARIANT_FALSE);xml->put_validateOnParse(VARIANT_FALSE);
 VARIANT_BOOL loaded=VARIANT_FALSE;if(FAILED(xml->loadXML(CComBSTR(header.c_str()),&loaded))||loaded!=VARIANT_TRUE)return false;
 CComPtr<IXMLDOMNodeList> styles;if(FAILED(xml->getElementsByTagName(CComBSTR(L"hh:style"),&styles))||!styles)return false;
 long count=0;styles->get_length(&count);
 for(long i=0;i<count;++i){CComPtr<IXMLDOMNode> node;styles->get_item(i,&node);CComQIPtr<IXMLDOMElement> element(node);if(!element)continue;
  CComVariant id,name,type;if(FAILED(element->getAttribute(CComBSTR(L"id"),&id))||FAILED(element->getAttribute(CComBSTR(L"name"),&name))||FAILED(element->getAttribute(CComBSTR(L"type"),&type)))continue;
  if(id.vt!=VT_BSTR||name.vt!=VT_BSTR||!name.bstrVal||!SysStringLen(name.bstrVal)||type.vt!=VT_BSTR||!type.bstrVal)continue;
  if(wcscmp(type.bstrVal,L"PARA")==0)paragraphs.emplace_back(name.bstrVal,SysStringLen(name.bstrVal));else if(wcscmp(type.bstrVal,L"CHAR")==0)characters.emplace_back(name.bstrVal,SysStringLen(name.bstrVal));
 }
 return !paragraphs.empty()||!characters.empty();
}
HWND comparisonControl(HWND parent,const wchar_t* type,const wchar_t* text,DWORD style,int x,int y,int width,int height,int id=0){
 DWORD edge=(wcscmp(type,L"LISTBOX")==0||wcscmp(type,WC_LISTVIEWW)==0)?WS_EX_CLIENTEDGE:0;
 HWND control=CreateWindowExW(edge,type,text,WS_CHILD|WS_VISIBLE|style,x,y,width,height,parent,(HMENU)(INT_PTR)id,GetModuleHandleW(nullptr),nullptr);
 SendMessageW(control,WM_SETFONT,(WPARAM)GetStockObject(DEFAULT_GUI_FONT),TRUE);
 return control;
}

void addColumn(HWND table,int index,const wchar_t* label,int width){
 LVCOLUMNW column={};column.mask=LVCF_TEXT|LVCF_WIDTH|LVCF_SUBITEM;column.pszText=const_cast<wchar_t*>(label);column.cx=width;column.iSubItem=index;
 ListView_InsertColumn(table,index,&column);
}
void addRow(HWND table,const std::vector<std::wstring>& cells){
 LVITEMW item={};item.mask=LVIF_TEXT;item.iItem=ListView_GetItemCount(table);item.pszText=const_cast<wchar_t*>(cells[0].c_str());
 int row=ListView_InsertItem(table,&item);
 for(size_t i=1;i<cells.size();++i)ListView_SetItemText(table,row,(int)i,const_cast<wchar_t*>(cells[i].c_str()));
}
void refreshStyleTable(StyleComparison& data){
 ListView_DeleteAllItems(data.table);
 while(Header_GetItemCount(ListView_GetHeader(data.table))>0)ListView_DeleteColumn(data.table,0);
 int selected=(int)SendMessageW(data.setsList,LB_GETCURSEL,0,0);
 if(selected<0||selected>=(int)data.sets.size())return;
 const auto& set=data.sets[selected];
 if(TabCtrl_GetCurSel(data.tabs)==1){
  const wchar_t* labels[]={L"규칙 이름",L"찾을 형식",L"대상",L"글자 역할",L"옵션"};
  int widths[]={180,250,90,120,180};
  for(int i=0;i<5;++i)addColumn(data.table,i,labels[i],widths[i]);
  for(const auto& rule:set.rules)addRow(data.table,{rule.name,rule.type,rule.target,rule.role,rule.options});
  return;
 }
 const wchar_t* labels[]={L"스타일 이름",L"구분",L"표",L"캡션",L"식별자",L"역할",L"번호그룹",L"수준",L"새번호",L"문서에 없음"};
 int widths[]={180,50,35,45,125,110,85,45,55,110};
 for(int i=0;i<10;++i)addColumn(data.table,i,labels[i],widths[i]);
 for(int kind=0;kind<2;++kind){
  const auto& entries=kind?set.characterEntries:set.paragraphEntries;
  const auto& document=kind?data.characters:data.paragraphs;
  const auto& other=kind?data.paragraphs:data.characters;
  for(const auto& entry:entries){
   auto match=MatchDocumentStyle(entry.name,document,other,data.documentAvailable);
   std::wstring missing;
   switch(match){case DocumentStyleMatch::Exact:break;case DocumentStyleMatch::Normalized:missing=L"이름 정규화 일치";break;case DocumentStyleMatch::Missing:missing=L"✓";break;case DocumentStyleMatch::WrongType:missing=L"유형 다름";break;case DocumentStyleMatch::Ambiguous:missing=L"후보 중복";break;case DocumentStyleMatch::Unavailable:missing=L"확인 불가";break;}
   addRow(data.table,{entry.name,kind?L"글자":L"문단",entry.tableStyle?L"✓":L"",entry.captionStyle?L"✓":L"",entry.markers,entry.roles,entry.numberingGroup,entry.numberingLevel,entry.numberingRestart?L"✓":L"",missing});
  }
 }
}

void refreshStyleTablePreset(StyleComparison& data){
 const auto index=SendMessageW(data.setsList,LB_GETCURSEL,0,0);
 const bool hasSet=index>=0&&static_cast<size_t>(index)<data.sets.size();
 EnableWindow(data.tablePreset,hasSet);
 if(!hasSet){
  SendMessageW(data.tablePreset,CB_SETCURSEL,-1,0);
  return;
 }
 const auto& id=data.sets[index].tablePresetId;
 const auto preset=std::find_if(data.tablePresets.begin(),data.tablePresets.end(),
   [&](const NativeTablePresetEntry& entry){return entry.id==id;});
 const auto item=preset==data.tablePresets.end()?0:preset-data.tablePresets.begin()+1;
 SendMessageW(data.tablePreset,CB_SETCURSEL,item,0);
}

void refreshSetSelection(StyleComparison& data,const std::wstring& desired){
 SendMessageW(data.setsList,LB_RESETCONTENT,0,0);int selected=0;
 for(size_t i=0;i<data.sets.size();++i){SendMessageW(data.setsList,LB_ADDSTRING,0,(LPARAM)data.sets[i].name.c_str());if(data.sets[i].name==desired)selected=(int)i;}
 SendMessageW(data.setsList,LB_SETCURSEL,selected,0);
 if(!data.sets.empty())SetWindowTextW(data.setName,data.sets[selected].name.c_str());refreshStyleTable(data);
 refreshStyleTablePreset(data);
}

void saveStyleTablePreset(HWND window,StyleComparison& data){
 const auto setIndex=SendMessageW(data.setsList,LB_GETCURSEL,0,0);
 const auto item=SendMessageW(data.tablePreset,CB_GETCURSEL,0,0);
 if(setIndex<0||static_cast<size_t>(setIndex)>=data.sets.size()||
    item<0||static_cast<size_t>(item)>data.tablePresets.size())return;
 auto& set=data.sets[setIndex];
 const auto presetId=item==0?std::wstring():data.tablePresets[item-1].id;
 if(presetId==set.tablePresetId)return;
 const auto result=SaveNativeStyleSetTablePreset(data.snapshot,set.name,presetId);
 if(result==NativeStyleSaveResult::Saved){
  set.tablePresetId=presetId;
  return;
 }
 refreshStyleTablePreset(data);
 if(result==NativeStyleSaveResult::Conflict){
  if(MessageBoxW(window,L"다른 프로그램에서 설정을 변경했습니다. 설정을 다시 읽으시겠습니까?",L"설정 변경 확인",MB_YESNO|MB_ICONWARNING)!=IDYES)return;
  try{
   data.snapshot=ReadNativeStyleSettingsSnapshot();
   data.sets=LoadNativeStyleSets();
   data.activeName=LoadNativeStyleSet().name;
   refreshSetSelection(data,data.activeName);
  }catch(...){
   MessageBoxW(window,L"설정을 다시 읽지 못했습니다.",L"오류",MB_OK|MB_ICONERROR);
  }
  return;
 }
 MessageBoxW(window,L"양식의 기본 표 프리셋을 저장하지 못했습니다.",L"저장 실패",MB_OK|MB_ICONERROR);
}
void changeStyleSet(HWND window,StyleComparison& data,NativeStyleSetOperation operation){
 int index=(int)SendMessageW(data.setsList,LB_GETCURSEL,0,0);if(index<0||index>=(int)data.sets.size())return;
 std::wstring oldName=data.sets[index].name,name;
 if(operation==NativeStyleSetOperation::Add){name=L"새 세트";for(int n=2;;++n){bool exists=false;for(const auto& set:data.sets)if(set.name==name){exists=true;break;}if(!exists)break;name=L"새 세트 "+std::to_wstring(n);}}
 else if(operation==NativeStyleSetOperation::Rename){int length=GetWindowTextLengthW(data.setName);std::vector<wchar_t> buffer(length+1);GetWindowTextW(data.setName,buffer.data(),(int)buffer.size());name=buffer.data();}
 else {if(data.sets.size()<=1){MessageBoxW(window,L"스타일 세트는 최소 1개가 필요합니다.",L"삭제 불가",MB_OK|MB_ICONWARNING);return;}if(MessageBoxW(window,(L"'"+oldName+L"' 세트를 삭제하시겠습니까?").c_str(),L"세트 삭제",MB_YESNO|MB_ICONQUESTION)!=IDYES)return;}
 auto result=ChangeNativeStyleSet(data.snapshot,operation,oldName,name);
 if(result==NativeStyleSaveResult::Conflict){
  if(MessageBoxW(window,L"다른 프로그램에서 설정을 변경했습니다. 설정을 다시 읽으시겠습니까?",L"설정 변경 확인",MB_YESNO|MB_ICONWARNING)==IDYES){
   try{data.snapshot=ReadNativeStyleSettingsSnapshot();data.sets=LoadNativeStyleSets();data.activeName=LoadNativeStyleSet().name;refreshSetSelection(data,data.activeName);}catch(...){MessageBoxW(window,L"설정을 다시 읽지 못했습니다.",L"오류",MB_OK|MB_ICONERROR);}
  }return;
 }
 if(result==NativeStyleSaveResult::InvalidPatch){MessageBoxW(window,L"이름이 비어 있거나 중복되었는지 확인해 주세요. 같은 이름의 세트가 여러 개면 변경할 수 없습니다.",L"세트 변경 불가",MB_OK|MB_ICONWARNING);return;}
 if(result!=NativeStyleSaveResult::Saved){MessageBoxW(window,L"설정을 저장하지 못했습니다. 다시 시도해 주세요.",L"저장 실패",MB_OK|MB_ICONERROR);return;}
 try{data.sets=LoadNativeStyleSets();data.activeName=LoadNativeStyleSet().name;refreshSetSelection(data,data.activeName);}catch(...){MessageBoxW(window,L"저장 후 설정을 다시 읽지 못했습니다. 창을 닫고 다시 열어 주세요.",L"오류",MB_OK|MB_ICONERROR);}
}
void saveImportedStyles(HWND window,StyleComparison& data,const std::vector<std::wstring>& paragraphs,const std::vector<std::wstring>& characters,const std::wstring& base,const std::wstring& path){
 std::wstring name=base;
 for(int n=2;;++n){bool exists=false;for(const auto& set:data.sets)if(set.name==name){exists=true;break;}if(!exists)break;name=base+L" "+std::to_wstring(n);}
 auto result=ImportNativeStyleSet(data.snapshot,name,paragraphs,characters,path);
 if(result==NativeStyleSaveResult::Conflict){
  if(MessageBoxW(window,L"다른 프로그램에서 설정을 변경했습니다. 설정을 다시 읽으시겠습니까?",L"설정 변경 확인",MB_YESNO|MB_ICONWARNING)==IDYES){try{data.snapshot=ReadNativeStyleSettingsSnapshot();data.sets=LoadNativeStyleSets();data.activeName=LoadNativeStyleSet().name;refreshSetSelection(data,data.activeName);}catch(...){MessageBoxW(window,L"설정을 다시 읽지 못했습니다.",L"오류",MB_OK|MB_ICONERROR);}}return;
 }
 if(result!=NativeStyleSaveResult::Saved){MessageBoxW(window,L"스타일 세트를 저장하지 못했습니다. 다시 시도해 주세요.",L"가져오기 실패",MB_OK|MB_ICONERROR);return;}
 try{data.sets=LoadNativeStyleSets();data.activeName=LoadNativeStyleSet().name;refreshSetSelection(data,data.activeName);}catch(...){MessageBoxW(window,L"저장 후 설정을 다시 읽지 못했습니다. 창을 닫고 다시 열어 주세요.",L"오류",MB_OK|MB_ICONERROR);}
}
void importCurrentDocument(HWND window,StyleComparison& data){
 data.documentAvailable=readDocumentStyles(*data.hwp,data);refreshStyleTable(data);
 if(!data.documentAvailable||(data.paragraphs.empty()&&data.characters.empty())){MessageBoxW(window,L"현재 문서에서 스타일을 읽지 못했습니다.",L"가져오기 실패",MB_OK|MB_ICONWARNING);return;}
 saveImportedStyles(window,data,data.paragraphs,data.characters,L"현재 문서",L"");
}
void importHwpxFile(HWND window,StyleComparison& data){
 wchar_t file[32768]={};OPENFILENAMEW dialog={sizeof(dialog)};dialog.hwndOwner=window;dialog.lpstrFilter=L"HWPX 문서 (*.hwpx)\0*.hwpx\0\0";dialog.lpstrFile=file;dialog.nMaxFile=32768;dialog.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;dialog.lpstrTitle=L"스타일을 가져올 HWPX 파일 선택";
 if(!GetOpenFileNameW(&dialog))return;
 std::vector<std::wstring> paragraphs,characters;if(!readHwpxStyles(file,paragraphs,characters)){MessageBoxW(window,L"HWPX 파일에서 스타일을 읽지 못했습니다.",L"가져오기 실패",MB_OK|MB_ICONWARNING);return;}
 std::wstring path=file;auto slash=path.find_last_of(L"\\/");std::wstring base=path.substr(slash==std::wstring::npos?0:slash+1);auto dot=base.find_last_of(L'.');if(dot!=std::wstring::npos)base.resize(dot);if(base.empty())base=L"가져온 스타일";
 saveImportedStyles(window,data,paragraphs,characters,base,path);
}
struct StyleEntryEditor {
 StyleComparison* comparison=nullptr;std::wstring setName,originalName,initialRole;bool character=false,adding=false,changed=false,roleChanged=false;
 NativeStyleEntryData entry;HWND name=nullptr,kind=nullptr,table=nullptr,caption=nullptr,markers=nullptr,roles=nullptr,group=nullptr,level=nullptr,restart=nullptr,templateFile=nullptr,templateBrowse=nullptr;
};
std::wstring controlText(HWND control){int length=GetWindowTextLengthW(control);std::vector<wchar_t> buffer(length+1);GetWindowTextW(control,buffer.data(),(int)buffer.size());return buffer.data();}
std::vector<std::wstring> commaValues(const std::wstring& text){std::vector<std::wstring> result;size_t start=0;while(start<=text.size()){size_t end=text.find(L',',start);auto item=text.substr(start,end==std::wstring::npos?end:end-start);size_t a=item.find_first_not_of(L" \t\r\n"),b=item.find_last_not_of(L" \t\r\n");if(a!=std::wstring::npos){item=item.substr(a,b-a+1);if(std::find(result.begin(),result.end(),item)==result.end())result.push_back(item);}if(end==std::wstring::npos)break;start=end+1;}return result;}
void selectComboText(HWND combo,const std::wstring& value){
 LRESULT index=SendMessageW(combo,CB_FINDSTRINGEXACT,(WPARAM)-1,(LPARAM)value.c_str());
 if(index==CB_ERR)index=SendMessageW(combo,CB_ADDSTRING,0,(LPARAM)value.c_str());SendMessageW(combo,CB_SETCURSEL,index,0);
}
void updateStyleTemplateControls(StyleEntryEditor& editor){
 bool enabled=SendMessageW(editor.kind,CB_GETCURSEL,0,0)==0&&controlText(editor.roles)==L"title_number_box";
 EnableWindow(editor.templateFile,enabled);EnableWindow(editor.templateBrowse,enabled);
}
void populateStyleRoles(StyleEntryEditor& editor,const std::wstring& value){
 SendMessageW(editor.roles,CB_RESETCONTENT,0,0);SendMessageW(editor.roles,CB_ADDSTRING,0,(LPARAM)L"(없음)");
 if(SendMessageW(editor.kind,CB_GETCURSEL,0,0)==1){SendMessageW(editor.roles,CB_ADDSTRING,0,(LPARAM)L"body_bold");SendMessageW(editor.roles,CB_ADDSTRING,0,(LPARAM)L"table_bold");}
 else SendMessageW(editor.roles,CB_ADDSTRING,0,(LPARAM)L"title_number_box");
 selectComboText(editor.roles,value.empty()?L"(없음)":value);updateStyleTemplateControls(editor);
}
LRESULT CALLBACK styleEntryProc(HWND window,UINT message,WPARAM wparam,LPARAM lparam){
 auto editor=reinterpret_cast<StyleEntryEditor*>(GetWindowLongPtrW(window,GWLP_USERDATA));
 if(message==WM_CREATE){editor=static_cast<StyleEntryEditor*>(reinterpret_cast<CREATESTRUCTW*>(lparam)->lpCreateParams);SetWindowLongPtrW(window,GWLP_USERDATA,(LONG_PTR)editor);
  auto label=[&](const wchar_t* text,int y){comparisonControl(window,L"STATIC",text,0,14,y,110,22);};
  auto edit=[&](const std::wstring& value,int y){return comparisonControl(window,L"EDIT",value.c_str(),WS_BORDER|WS_TABSTOP|ES_AUTOHSCROLL,125,y,330,23);};
  label(L"스타일 이름",15);editor->name=edit(editor->entry.name,12);
  label(L"구분",45);editor->kind=comparisonControl(window,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,125,42,150,200,201);SendMessageW(editor->kind,CB_ADDSTRING,0,(LPARAM)L"문단");SendMessageW(editor->kind,CB_ADDSTRING,0,(LPARAM)L"글자");SendMessageW(editor->kind,CB_SETCURSEL,editor->character?1:0,0);if(!editor->adding)EnableWindow(editor->kind,FALSE);
  editor->table=comparisonControl(window,L"BUTTON",L"표 스타일",BS_AUTOCHECKBOX|WS_TABSTOP,125,73,110,22);editor->caption=comparisonControl(window,L"BUTTON",L"캡션 스타일",BS_AUTOCHECKBOX|WS_TABSTOP,245,73,120,22);
  SendMessageW(editor->table,BM_SETCHECK,editor->entry.tableStyle?BST_CHECKED:BST_UNCHECKED,0);SendMessageW(editor->caption,BM_SETCHECK,editor->entry.captionStyle?BST_CHECKED:BST_UNCHECKED,0);
  label(L"식별자 (쉼표)",105);editor->markers=edit(editor->entry.markers,102);
  label(L"역할",135);editor->roles=comparisonControl(window,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,125,132,230,180,202);
  label(L"번호 그룹",165);editor->group=comparisonControl(window,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,125,162,180,220);
  const wchar_t* groups[]={L"",L"본문",L"표",L"주석",L"증빙",L"별첨",L"기타1",L"기타2"};for(const auto* value:groups)SendMessageW(editor->group,CB_ADDSTRING,0,(LPARAM)value);
  selectComboText(editor->group,editor->entry.numberingGroup);label(L"번호 수준",195);editor->level=edit(editor->entry.numberingLevel,192);
  editor->restart=comparisonControl(window,L"BUTTON",L"상위 수준 뒤 새 번호",BS_AUTOCHECKBOX|WS_TABSTOP,125,222,220,22);SendMessageW(editor->restart,BM_SETCHECK,editor->entry.numberingRestart?BST_CHECKED:BST_UNCHECKED,0);
  label(L"번호박스 템플릿",255);editor->templateFile=comparisonControl(window,L"EDIT",editor->entry.templateFile.c_str(),WS_BORDER|WS_TABSTOP|ES_AUTOHSCROLL,125,252,240,23);
  editor->templateBrowse=comparisonControl(window,L"BUTTON",L"찾아보기",WS_TABSTOP,370,250,85,26,203);
  editor->initialRole=editor->entry.roleValues.empty()?L"":editor->entry.roleValues[0];populateStyleRoles(*editor,editor->initialRole);
  comparisonControl(window,L"BUTTON",L"저장",BS_DEFPUSHBUTTON|WS_TABSTOP,265,292,90,30,IDOK);comparisonControl(window,L"BUTTON",L"취소",WS_TABSTOP,365,292,90,30,IDCANCEL);return 0;
 }
 if(editor&&message==WM_COMMAND&&LOWORD(wparam)==201&&HIWORD(wparam)==CBN_SELCHANGE){editor->roleChanged=true;populateStyleRoles(*editor,L"");return 0;}
 if(editor&&message==WM_COMMAND&&LOWORD(wparam)==202&&HIWORD(wparam)==CBN_SELCHANGE){editor->roleChanged=true;updateStyleTemplateControls(*editor);return 0;}
 if(editor&&message==WM_COMMAND&&LOWORD(wparam)==203&&HIWORD(wparam)==BN_CLICKED){
  wchar_t path[32768]={};OPENFILENAMEW dialog={sizeof(dialog)};dialog.hwndOwner=window;dialog.lpstrFilter=L"한글 문서 (*.hwpx;*.hwp)\0*.hwpx;*.hwp\0HWPX (*.hwpx)\0*.hwpx\0HWP (*.hwp)\0*.hwp\0\0";dialog.lpstrFile=path;dialog.nMaxFile=32768;dialog.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;dialog.lpstrTitle=L"번호박스 템플릿 선택";if(GetOpenFileNameW(&dialog))SetWindowTextW(editor->templateFile,path);return 0;
 }
 if(editor&&message==WM_COMMAND&&LOWORD(wparam)==IDOK){
  auto entry=editor->entry;entry.name=controlText(editor->name);entry.tableStyle=SendMessageW(editor->table,BM_GETCHECK,0,0)==BST_CHECKED;entry.captionStyle=SendMessageW(editor->caption,BM_GETCHECK,0,0)==BST_CHECKED;entry.markerValues=commaValues(controlText(editor->markers));if(editor->roleChanged){entry.roleValues.clear();auto role=controlText(editor->roles);if(role!=L"(없음)"&&!role.empty())entry.roleValues.push_back(role);}entry.numberingGroupKey=controlText(editor->group);entry.templateFile=controlText(editor->templateFile);entry.numberingRestart=SendMessageW(editor->restart,BM_GETCHECK,0,0)==BST_CHECKED;
  auto level=controlText(editor->level);entry.numberingLevelValue=0;try{if(!level.empty()){size_t end=0;entry.numberingLevelValue=std::stoi(level,&end);if(end!=level.size()||entry.numberingLevelValue<0)throw 1;}}catch(...){MessageBoxW(window,L"번호 수준은 0 이상의 정수여야 합니다.",L"입력 확인",MB_OK|MB_ICONWARNING);return 0;}
  bool character=SendMessageW(editor->kind,CB_GETCURSEL,0,0)==1;auto result=SaveNativeStyleEntry(editor->comparison->snapshot,editor->setName,character,editor->originalName,entry,false);
  if(result==NativeStyleSaveResult::Conflict){MessageBoxW(window,L"다른 프로그램에서 설정이 변경되었습니다. 편집을 취소하고 스타일 관리 창을 다시 열어 주세요.",L"설정 변경",MB_OK|MB_ICONWARNING);return 0;}
  if(result!=NativeStyleSaveResult::Saved){MessageBoxW(window,L"스타일 이름과 중복 여부를 확인해 주세요. 저장에 실패했다면 다시 시도해 주세요.",L"저장 실패",MB_OK|MB_ICONWARNING);return 0;}
  editor->changed=true;DestroyWindow(window);return 0;
 }
 if(message==WM_COMMAND&&LOWORD(wparam)==IDCANCEL){DestroyWindow(window);return 0;}if(message==WM_CLOSE){DestroyWindow(window);return 0;}return DefWindowProcW(window,message,wparam,lparam);
}
void editStyleEntry(HWND parent,StyleComparison& data,int action){
 if(TabCtrl_GetCurSel(data.tabs)!=0){MessageBoxW(parent,L"스타일 탭에서 사용해 주세요.",L"스타일 편집",MB_OK);return;}
 int setIndex=(int)SendMessageW(data.setsList,LB_GETCURSEL,0,0);if(setIndex<0||setIndex>=(int)data.sets.size())return;const auto& set=data.sets[setIndex];
 int row=ListView_GetNextItem(data.table,-1,LVNI_SELECTED);StyleEntryEditor editor;editor.comparison=&data;editor.setName=set.name;editor.adding=action==0;
 if(action!=0){if(row<0){MessageBoxW(parent,L"목록에서 스타일을 선택해 주세요.",L"스타일 편집",MB_OK);return;}editor.character=row>=(int)set.paragraphEntries.size();size_t index=editor.character?row-set.paragraphEntries.size():row;const auto& entries=editor.character?set.characterEntries:set.paragraphEntries;if(index>=entries.size())return;editor.entry=entries[index];editor.originalName=editor.entry.name;}
 if(action==2){if(MessageBoxW(parent,(L"'"+editor.originalName+L"' 스타일을 세트에서 삭제하시겠습니까?").c_str(),L"스타일 삭제",MB_YESNO|MB_ICONQUESTION)!=IDYES)return;auto result=SaveNativeStyleEntry(data.snapshot,editor.setName,editor.character,editor.originalName,editor.entry,true);if(result!=NativeStyleSaveResult::Saved){MessageBoxW(parent,L"설정을 저장하지 못했습니다. 외부 변경이 있었다면 창을 다시 열어 주세요.",L"삭제 실패",MB_OK|MB_ICONWARNING);return;}editor.changed=true;}
 else {HMODULE module=nullptr;GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,reinterpret_cast<LPCWSTR>(&styleEntryProc),&module);WNDCLASSW wc={};wc.lpfnWndProc=styleEntryProc;wc.hInstance=module;wc.lpszClassName=L"BUFSStyleEntryEditor";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hbrBackground=(HBRUSH)(COLOR_BTNFACE+1);if(!RegisterClassW(&wc))return;HWND window=CreateWindowExW(WS_EX_DLGMODALFRAME,wc.lpszClassName,action==0?L"스타일 추가":L"스타일 수정",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU,CW_USEDEFAULT,CW_USEDEFAULT,490,370,parent,nullptr,module,&editor);if(window){EnableWindow(parent,FALSE);ShowWindow(window,SW_SHOW);MSG msg;while(IsWindow(window)&&GetMessageW(&msg,nullptr,0,0)>0){if(!IsDialogMessageW(window,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}}EnableWindow(parent,TRUE);SetForegroundWindow(parent);}UnregisterClassW(wc.lpszClassName,module);}
 if(editor.changed){try{data.sets=LoadNativeStyleSets();data.activeName=LoadNativeStyleSet().name;refreshSetSelection(data,editor.setName);}catch(...){MessageBoxW(parent,L"저장 후 설정을 다시 읽지 못했습니다.",L"오류",MB_OK|MB_ICONERROR);}}
}

struct InlineRuleEditor {
 StyleComparison* comparison=nullptr;std::wstring setName;NativeInlineRuleData original,rule;std::vector<std::wstring> roles;
 bool adding=false,changed=false;HWND name=nullptr,type=nullptr,target=nullptr,role=nullptr,wrapper=nullptr,markers=nullptr,enabled=nullptr;
};
LRESULT CALLBACK inlineRuleProc(HWND window,UINT message,WPARAM wparam,LPARAM lparam){
 auto editor=reinterpret_cast<InlineRuleEditor*>(GetWindowLongPtrW(window,GWLP_USERDATA));
 if(message==WM_CREATE){editor=static_cast<InlineRuleEditor*>(reinterpret_cast<CREATESTRUCTW*>(lparam)->lpCreateParams);SetWindowLongPtrW(window,GWLP_USERDATA,(LONG_PTR)editor);
  auto label=[&](const wchar_t* text,int y){comparisonControl(window,L"STATIC",text,0,14,y,100,22);};
  label(L"규칙 이름",16);editor->name=comparisonControl(window,L"EDIT",editor->rule.name.c_str(),WS_BORDER|WS_TABSTOP|ES_AUTOHSCROLL,120,13,310,23);
  label(L"찾을 형식",50);editor->type=comparisonControl(window,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,120,47,310,180);
  const wchar_t* types[]={L"첫머리 괄호 키워드",L"첫머리 콜론 앞",L"마크다운 굵게"};for(auto* value:types)SendMessageW(editor->type,CB_ADDSTRING,0,(LPARAM)value);selectComboText(editor->type,editor->rule.type.empty()?types[0]:editor->rule.type);
  label(L"대상",84);editor->target=comparisonControl(window,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,120,81,160,180);
  for(auto* value:{L"본문",L"표",L"본문+표"})SendMessageW(editor->target,CB_ADDSTRING,0,(LPARAM)value);selectComboText(editor->target,editor->rule.target.empty()?L"본문":editor->rule.target);
  label(L"글자 역할",118);editor->role=comparisonControl(window,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,120,115,200,180);
  for(const auto& role:editor->roles)SendMessageW(editor->role,CB_ADDSTRING,0,(LPARAM)role.c_str());
  if(!editor->rule.role.empty())selectComboText(editor->role,editor->rule.role);else if(!editor->roles.empty())SendMessageW(editor->role,CB_SETCURSEL,0,0);
  editor->wrapper=comparisonControl(window,L"BUTTON",L"괄호 포함",BS_AUTOCHECKBOX|WS_TABSTOP,120,150,105,22);
  editor->markers=comparisonControl(window,L"BUTTON",L"표식 삭제",BS_AUTOCHECKBOX|WS_TABSTOP,230,150,105,22);
  editor->enabled=comparisonControl(window,L"BUTTON",L"사용",BS_AUTOCHECKBOX|WS_TABSTOP,340,150,80,22);
  SendMessageW(editor->wrapper,BM_SETCHECK,editor->rule.includeWrapper?BST_CHECKED:BST_UNCHECKED,0);SendMessageW(editor->markers,BM_SETCHECK,editor->rule.removeMarkers?BST_CHECKED:BST_UNCHECKED,0);SendMessageW(editor->enabled,BM_SETCHECK,editor->rule.enabled?BST_CHECKED:BST_UNCHECKED,0);
  comparisonControl(window,L"BUTTON",L"저장",BS_DEFPUSHBUTTON|WS_TABSTOP,240,190,90,30,IDOK);comparisonControl(window,L"BUTTON",L"취소",WS_TABSTOP,340,190,90,30,IDCANCEL);return 0;
 }
 if(editor&&message==WM_COMMAND&&LOWORD(wparam)==IDOK){
  auto rule=editor->rule;rule.name=controlText(editor->name);auto type=controlText(editor->type);
  if(type==L"첫머리 괄호 키워드")rule.typeKey=L"leading_parenthesized_after_identifier";else if(type==L"첫머리 콜론 앞")rule.typeKey=L"leading_text_before_colon_after_identifier";else if(type==L"마크다운 굵게")rule.typeKey=L"markdown_bold";else rule.typeKey=type;
  auto target=controlText(editor->target);rule.targetKey=target==L"표"?L"table":target==L"본문+표"?L"all":L"body";rule.role=controlText(editor->role);
  rule.includeWrapper=SendMessageW(editor->wrapper,BM_GETCHECK,0,0)==BST_CHECKED;rule.removeMarkers=SendMessageW(editor->markers,BM_GETCHECK,0,0)==BST_CHECKED;rule.enabled=SendMessageW(editor->enabled,BM_GETCHECK,0,0)==BST_CHECKED;
  auto result=SaveNativeInlineRule(editor->comparison->snapshot,editor->setName,editor->adding?nullptr:&editor->original,rule,false);
  if(result==NativeStyleSaveResult::Conflict){MessageBoxW(window,L"다른 프로그램에서 설정이 변경되었습니다. 편집을 취소하고 스타일 관리 창을 다시 열어 주세요.",L"설정 변경",MB_OK|MB_ICONWARNING);return 0;}
  if(result!=NativeStyleSaveResult::Saved){MessageBoxW(window,L"규칙 이름과 중복 여부를 확인하고, 현재 세트의 글자 스타일에 등록된 역할을 선택해 주세요.",L"저장 실패",MB_OK|MB_ICONWARNING);return 0;}
  editor->changed=true;DestroyWindow(window);return 0;
 }
 if(message==WM_COMMAND&&LOWORD(wparam)==IDCANCEL){DestroyWindow(window);return 0;}if(message==WM_CLOSE){DestroyWindow(window);return 0;}return DefWindowProcW(window,message,wparam,lparam);
}
void editInlineRule(HWND parent,StyleComparison& data,int action){
 int setIndex=(int)SendMessageW(data.setsList,LB_GETCURSEL,0,0);if(setIndex<0||setIndex>=(int)data.sets.size())return;const auto& set=data.sets[setIndex];
 InlineRuleEditor editor;editor.comparison=&data;editor.setName=set.name;editor.adding=action==0;
 for(const auto& entry:set.characterEntries)for(const auto& role:entry.roleValues)if(std::find(editor.roles.begin(),editor.roles.end(),role)==editor.roles.end())editor.roles.push_back(role);
 if(action!=0){int row=ListView_GetNextItem(data.table,-1,LVNI_SELECTED);if(row<0||row>=(int)set.rules.size()){MessageBoxW(parent,L"목록에서 규칙을 선택해 주세요.",L"규칙 편집",MB_OK);return;}editor.original=set.rules[row];editor.rule=editor.original;}
 if(action==2){if(MessageBoxW(parent,(L"'"+editor.original.name+L"' 규칙을 삭제하시겠습니까?").c_str(),L"규칙 삭제",MB_YESNO|MB_ICONQUESTION)!=IDYES)return;auto result=SaveNativeInlineRule(data.snapshot,editor.setName,&editor.original,editor.rule,true);if(result!=NativeStyleSaveResult::Saved){MessageBoxW(parent,L"설정을 저장하지 못했습니다. 외부 변경이 있었다면 창을 다시 열어 주세요.",L"삭제 실패",MB_OK|MB_ICONWARNING);return;}editor.changed=true;}
 else {HMODULE module=nullptr;GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,reinterpret_cast<LPCWSTR>(&inlineRuleProc),&module);WNDCLASSW wc={};wc.lpfnWndProc=inlineRuleProc;wc.hInstance=module;wc.lpszClassName=L"BUFSInlineRuleEditor";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hbrBackground=(HBRUSH)(COLOR_BTNFACE+1);if(!RegisterClassW(&wc))return;HWND window=CreateWindowExW(WS_EX_DLGMODALFRAME,wc.lpszClassName,editor.adding?L"규칙 추가":L"규칙 수정",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU,CW_USEDEFAULT,CW_USEDEFAULT,470,270,parent,nullptr,module,&editor);if(window){EnableWindow(parent,FALSE);ShowWindow(window,SW_SHOW);MSG msg;while(IsWindow(window)&&GetMessageW(&msg,nullptr,0,0)>0){if(!IsDialogMessageW(window,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}}EnableWindow(parent,TRUE);SetForegroundWindow(parent);}UnregisterClassW(wc.lpszClassName,module);}
 if(editor.changed){try{data.sets=LoadNativeStyleSets();data.activeName=LoadNativeStyleSet().name;refreshSetSelection(data,editor.setName);}catch(...){MessageBoxW(parent,L"저장 후 설정을 다시 읽지 못했습니다.",L"오류",MB_OK|MB_ICONERROR);}}
}
LRESULT CALLBACK comparisonProc(HWND window,UINT message,WPARAM wparam,LPARAM lparam){
 auto data=reinterpret_cast<StyleComparison*>(GetWindowLongPtrW(window,GWLP_USERDATA));
 if(message==WM_CREATE){
  data=static_cast<StyleComparison*>(reinterpret_cast<CREATESTRUCTW*>(lparam)->lpCreateParams);
  SetWindowLongPtrW(window,GWLP_USERDATA,(LONG_PTR)data);
  comparisonControl(window,L"STATIC",L"스타일 세트",0,12,14,180,22);
  data->setsList=comparisonControl(window,L"LISTBOX",L"",LBS_NOTIFY|WS_VSCROLL|WS_TABSTOP,12,38,175,324,101);
  comparisonControl(window,L"STATIC",L"기본 표 프리셋",0,12,367,175,20);
  data->tablePreset=comparisonControl(window,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP,12,388,175,230,114);
  SendMessageW(data->tablePreset,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(L"공용 기본값"));
  for(const auto& preset:data->tablePresets)
   SendMessageW(data->tablePreset,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(preset.name.c_str()));
  data->setName=comparisonControl(window,L"EDIT",L"",WS_TABSTOP|WS_BORDER|ES_AUTOHSCROLL,12,425,175,25,105);
  SendMessageW(data->setName,EM_SETLIMITTEXT,200,0);
  comparisonControl(window,L"BUTTON",L"추가",WS_TABSTOP,12,458,53,28,106);
  comparisonControl(window,L"BUTTON",L"이름 변경",WS_TABSTOP,69,458,66,28,107);
  comparisonControl(window,L"BUTTON",L"삭제",WS_TABSTOP,139,458,48,28,108);
  comparisonControl(window,L"BUTTON",L"현재 문서에서 가져오기",WS_TABSTOP,12,492,175,28,109);
  comparisonControl(window,L"BUTTON",L"HWPX 파일에서 가져오기",WS_TABSTOP,12,525,175,28,110);
  data->tabs=comparisonControl(window,WC_TABCONTROLW,L"",WS_TABSTOP,200,14,1000,475,102);
  TCITEMW tab={};tab.mask=TCIF_TEXT;tab.pszText=const_cast<wchar_t*>(L"스타일");TabCtrl_InsertItem(data->tabs,0,&tab);
  tab.pszText=const_cast<wchar_t*>(L"규칙");TabCtrl_InsertItem(data->tabs,1,&tab);
  data->table=comparisonControl(window,WC_LISTVIEWW,L"",LVS_REPORT|LVS_SINGLESEL|LVS_SHOWSELALWAYS|WS_TABSTOP,210,44,980,435,103);
  ListView_SetExtendedListViewStyle(data->table,LVS_EX_FULLROWSELECT|LVS_EX_GRIDLINES|LVS_EX_DOUBLEBUFFER);
  comparisonControl(window,L"BUTTON",L"추가",WS_TABSTOP,210,495,105,30,111);
  comparisonControl(window,L"BUTTON",L"수정",WS_TABSTOP,320,495,75,30,112);
  comparisonControl(window,L"BUTTON",L"삭제",WS_TABSTOP,400,495,75,30,113);
  comparisonControl(window,L"BUTTON",L"문서 새로고침",WS_TABSTOP,950,495,130,30,104);
  comparisonControl(window,L"BUTTON",L"닫기",WS_TABSTOP|BS_DEFPUSHBUTTON,1090,495,100,30,IDCANCEL);
  refreshSetSelection(*data,data->activeName);return 0;
 }
 if(data&&message==WM_COMMAND&&LOWORD(wparam)==114&&HIWORD(wparam)==CBN_SELCHANGE){saveStyleTablePreset(window,*data);return 0;}
 if(data&&message==WM_COMMAND&&HIWORD(wparam)==BN_CLICKED&&LOWORD(wparam)>=111&&LOWORD(wparam)<=113){int action=(int)LOWORD(wparam)-111;if(TabCtrl_GetCurSel(data->tabs)==1)editInlineRule(window,*data,action);else editStyleEntry(window,*data,action);return 0;}
 if(data&&message==WM_COMMAND&&LOWORD(wparam)==110&&HIWORD(wparam)==BN_CLICKED){importHwpxFile(window,*data);return 0;}
 if(data&&message==WM_COMMAND&&LOWORD(wparam)==109&&HIWORD(wparam)==BN_CLICKED){importCurrentDocument(window,*data);return 0;}
 if(data&&message==WM_COMMAND&&HIWORD(wparam)==BN_CLICKED&&LOWORD(wparam)>=106&&LOWORD(wparam)<=108){changeStyleSet(window,*data,LOWORD(wparam)==106?NativeStyleSetOperation::Add:LOWORD(wparam)==107?NativeStyleSetOperation::Rename:NativeStyleSetOperation::Delete);return 0;}
 if(data&&message==WM_COMMAND&&LOWORD(wparam)==104&&HIWORD(wparam)==BN_CLICKED){data->documentAvailable=readDocumentStyles(*data->hwp,*data);refreshStyleTable(*data);return 0;}
 if(data&&message==WM_COMMAND&&LOWORD(wparam)==101&&HIWORD(wparam)==LBN_SELCHANGE){
  int index=(int)SendMessageW(data->setsList,LB_GETCURSEL,0,0);
  if(index>=0&&index<(int)data->sets.size()){
   const auto name=data->sets[index].name;
   if(name!=data->activeName){
    auto result=SelectNativeStyleSet(data->snapshot,name);
    if(result!=NativeStyleSaveResult::Saved){
     MessageBoxW(window,result==NativeStyleSaveResult::Conflict?L"다른 프로그램에서 설정이 변경되었습니다. 창을 닫고 다시 열어 주세요.":L"스타일 세트 선택을 저장하지 못했습니다.",L"저장 실패",MB_OK|MB_ICONWARNING);
     refreshSetSelection(*data,data->activeName);return 0;
    }
    data->activeName=name;
   }
   SetWindowTextW(data->setName,name.c_str());
  }
  refreshStyleTable(*data);refreshStyleTablePreset(*data);return 0;
 }
 if(data&&message==WM_NOTIFY&&reinterpret_cast<NMHDR*>(lparam)->idFrom==102&&reinterpret_cast<NMHDR*>(lparam)->code==TCN_SELCHANGE){refreshStyleTable(*data);return 0;}
 if(message==WM_COMMAND&&LOWORD(wparam)==IDCANCEL){DestroyWindow(window);return 0;}
 if(message==WM_CLOSE){DestroyWindow(window);return 0;}
 return DefWindowProcW(window,message,wparam,lparam);
}
}

BOOL OnStyleCompare(CHwpObject& hwp){
 StyleComparison data;data.hwp=&hwp;data.snapshot=ReadNativeStyleSettingsSnapshot();data.sets=LoadNativeStyleSets();data.activeName=LoadNativeStyleSet().name;data.tablePresets=NativeTablePresetEntries();
 data.documentAvailable=readDocumentStyles(hwp,data);
 INITCOMMONCONTROLSEX controls={sizeof(controls),ICC_LISTVIEW_CLASSES|ICC_TAB_CLASSES};
 if(!InitCommonControlsEx(&controls))return FALSE;
 HMODULE module=nullptr;
 if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,reinterpret_cast<LPCWSTR>(&comparisonProc),&module))return FALSE;
 WNDCLASSW wc={};wc.lpfnWndProc=comparisonProc;wc.hInstance=module;wc.lpszClassName=L"BUFSStyleComparison";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hbrBackground=(HBRUSH)(COLOR_BTNFACE+1);
 if(!RegisterClassW(&wc))return FALSE;
 HWND owner=GetForegroundWindow();
 HWND window=CreateWindowExW(WS_EX_DLGMODALFRAME,wc.lpszClassName,L"스타일 관리",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU,CW_USEDEFAULT,CW_USEDEFAULT,1235,615,owner,nullptr,module,&data);
 if(!window){UnregisterClassW(wc.lpszClassName,module);return FALSE;}
 if(owner)EnableWindow(owner,FALSE);
 ShowWindow(window,SW_SHOW);
 MSG message;
 while(IsWindow(window)&&GetMessageW(&message,nullptr,0,0)>0){if(!IsDialogMessageW(window,&message)){TranslateMessage(&message);DispatchMessageW(&message);}}
 if(owner){EnableWindow(owner,TRUE);SetForegroundWindow(owner);}
 UnregisterClassW(wc.lpszClassName,module);
 return TRUE;
}



BOOL Pick0(CHwpObject&){return TRUE;}

BOOL Pick1(CHwpObject&){return TRUE;}

BOOL Pick2(CHwpObject&){return TRUE;}

BOOL Pick3(CHwpObject&){return TRUE;}

BOOL Pick4(CHwpObject&){return TRUE;}

BOOL Pick5(CHwpObject&){return TRUE;}

BOOL Pick6(CHwpObject&){return TRUE;}

BOOL Pick7(CHwpObject&){return TRUE;}

BOOL Pick8(CHwpObject&){return TRUE;}

BOOL Pick9(CHwpObject&){return TRUE;}

BOOL Pick10(CHwpObject&){return TRUE;}

BOOL Pick11(CHwpObject&){return TRUE;}

BOOL Pick12(CHwpObject&){return TRUE;}

BOOL Pick13(CHwpObject&){return TRUE;}

BOOL Pick14(CHwpObject&){return TRUE;}

BOOL Pick15(CHwpObject&){return TRUE;}

#include "native_batch.inc"
#include "native_terminology_action.inc"
#include "native_paragraph_tabs.inc"
#include "../Objects/HwpObjects/CDHwpCtrlCode.h"

namespace {
BOOL insertCaptionNumber(CHwpObject& hwp,long numberType,const wchar_t* title){
 try{
  BatchPosition first,last;
  if((hwp.get_SelectionMode()&0x0f)==3||batchSelected(hwp,first,last)){
   MessageBoxW(nullptr,L"선택을 해제하고 번호를 넣을 위치에 커서를 놓아 주세요.",title,MB_OK|MB_ICONWARNING);return FALSE;
  }
  CDHwpAction action(hwp.CreateAction(L"NewNumber"));
  if(!action.m_lpDispatch)throw std::runtime_error("AutoNum action");
  CDHwpParameterSet set(action.CreateSet());
  if(!set.m_lpDispatch||!action.GetDefault(set))throw std::runtime_error("AutoNum parameter set");
  COleVariant type(numberType);set.SetItem(L"NumType",type);
  CComVariant params(set.m_lpDispatch);
  CDHwpCtrlCode inserted(hwp.InsertCtrl(L"atno",params));
  if(!inserted.m_lpDispatch){MessageBoxW(nullptr,L"번호 개체를 넣지 못했습니다.",title,MB_OK|MB_ICONWARNING);return FALSE;}
  return TRUE;
 }catch(CException* e){e->Delete();}catch(...){}
 MessageBoxW(nullptr,L"번호 개체를 넣지 못했습니다. 문서에서 실행 취소가 필요한지 확인해 주세요.",title,MB_OK|MB_ICONWARNING);return FALSE;
}
}
BOOL OnCaptionCheck(CHwpObject& hwp){return insertCaptionNumber(hwp,4,L"표 번호");}
BOOL OnFigureNumber(CHwpObject& hwp){return insertCaptionNumber(hwp,3,L"그림 번호");}

namespace {
bool captionInsertText(CHwpObject& hwp,const std::wstring& value){
 if(value.empty())return true;
 CDHwpAction action(hwp.CreateAction(L"InsertText"));if(!action.m_lpDispatch)return false;
 CDHwpParameterSet set(action.CreateSet());if(!set.m_lpDispatch||!action.GetDefault(set))return false;
 COleVariant text(value.c_str());set.SetItem(L"Text",text);return action.Execute(set)!=FALSE;
}
struct DateReplacement {long list,para,start,end;std::wstring before,after;};
bool restoreDateCells(CHwpObject& hwp,const CellSelectionSnapshot& selection){
 batchRun(hwp,L"Cancel");if(!selection.first||!hwp.SetPosBySet(selection.first))return false;
 CellAddress actual;if(!cellReadAddress(hwp,actual)||actual!=selection.topLeft)return false;
 if(!batchRun(hwp,L"TableCellBlock"))return false;
 int dx=selection.bottomRight.first-selection.topLeft.first,dy=selection.bottomRight.second-selection.topLeft.second;
 if(dx||dy){if(!batchRun(hwp,L"TableCellBlockExtend"))return false;for(int i=0;i<dx;++i)if(!batchRun(hwp,L"TableRightCell"))return false;for(int i=0;i<dy;++i)if(!batchRun(hwp,L"TableLowerCell"))return false;}
 if((hwp.get_SelectionMode()&0x0f)!=3)return false;
 CHAction action(hwp.get_HAction());CHParameterSet parameters(hwp.get_HParameterSet());CHFieldCtrl field(parameters.get_HFieldCtrl());CDHwpParameterSet set(field.get_HSet());if(!action.GetDefault(L"TableFormula",set))return false;
 CStringW command=field.get_Command();auto addresses=cellFormulaAddresses(std::wstring(command.GetString(),command.GetLength()));return std::set<CellAddress>(addresses.begin(),addresses.end())==selection.addresses;
}
bool restoreDateText(CHwpObject& hwp,const BatchPosition& start,const BatchPosition& end){
 batchRun(hwp,L"Cancel");if(!hwp.SetPos(start.list,start.para,start.pos)||!hwp.SelectText(start.para,start.pos,end.para,end.pos))return false;
 BatchPosition actualStart,actualEnd;if(!batchSelected(hwp,actualStart,actualEnd))return false;
 return std::tie(actualStart.list,actualStart.para,actualStart.pos,actualEnd.list,actualEnd.para,actualEnd.pos)==std::tie(start.list,start.para,start.pos,end.list,end.para,end.pos);
}
BOOL applyDateOperation(CHwpObject& hwp,NativeDateMode mode){
 bool changed=false;
 try{
  const bool cells=(hwp.get_SelectionMode()&0x0f)==3;BatchPosition start,end;CellSelectionSnapshot selection;std::vector<BatchPosition> targets;
  if(cells){long selected=0,unreadable=0;if(!cellCollect(hwp,targets,selected,unreadable,true,&selection)||unreadable)throw std::runtime_error("cells unavailable");}
  else{
   if(!batchSelected(hwp,start,end)||start.list!=end.list||end.para-start.para>10000)throw std::runtime_error("selection unavailable");
   for(long para=start.para;para<=end.para;++para)targets.push_back({start.list,para,0});
  }
  std::vector<DateReplacement> replacements;
  for(const auto& target:targets){
   std::wstring paragraph;if(!batchParagraph(hwp,target.list,target.para,paragraph))throw std::runtime_error("read failed");
   size_t from=0,to=paragraph.size();
   if(!cells&&target.para==start.para)from=(size_t)start.pos;
   if(!cells&&target.para==end.para)to=(size_t)end.pos;
   if(from>to||to>paragraph.size())throw std::runtime_error("complex text");
   const std::wstring selected=paragraph.substr(from,to-from);
   for(const auto& edit:NativeDateEdits(selected,mode))replacements.push_back({target.list,target.para,(long)(from+edit.start),(long)(from+edit.start+edit.length),selected.substr(edit.start,edit.length),edit.value});
  }
  // Validate every range before changing the document: HWP positions can include controls.
  for(const auto& item:replacements){
   if(!batchSelectText(hwp,item.list,item.para,item.start,item.end))throw std::runtime_error("selection failed");
   COleVariant raw(hwp.GetTextFile(L"TEXT",L"saveblock"));
   if(raw.vt!=VT_BSTR||!raw.bstrVal||std::wstring(raw.bstrVal,SysStringLen(raw.bstrVal))!=item.before)throw std::runtime_error("selection mismatch");
  }
  BatchPosition newEnd=end;if(!cells)for(const auto& item:replacements)if(item.para==end.para)newEnd.pos+=(long)item.after.size()-(long)item.before.size();
  for(auto it=replacements.rbegin();it!=replacements.rend();++it){
   if(!batchSelectText(hwp,it->list,it->para,it->start,it->end))throw std::runtime_error("selection failed");
   COleVariant raw(hwp.GetTextFile(L"TEXT",L"saveblock"));
   if(raw.vt!=VT_BSTR||!raw.bstrVal||std::wstring(raw.bstrVal,SysStringLen(raw.bstrVal))!=it->before)throw std::runtime_error("selection mismatch");
   if(!batchRun(hwp,L"Delete"))throw std::runtime_error("delete failed");changed=true;
   if(!captionInsertText(hwp,it->after))throw std::runtime_error("insert failed");
  }
  if(!(cells?restoreDateCells(hwp,selection):restoreDateText(hwp,start,newEnd))){MessageBoxW(GetForegroundWindow(),L"변환은 완료했지만 원래 선택 범위를 복원하지 못했습니다. 선택 범위를 다시 지정해 주세요.",L"날짜·요일",MB_OK|MB_ICONWARNING);return FALSE;}
  return TRUE;
 }catch(CException* error){error->Delete();}catch(...){}
 MessageBoxW(GetForegroundWindow(),changed?L"일부 날짜를 변경한 뒤 작업이 중단됐습니다. 문서를 확인하고 필요하면 실행 취소해 주세요.":L"선택한 텍스트 또는 셀 범위를 확인하지 못했습니다. 날짜가 포함된 텍스트나 표 셀을 선택해 주세요.",L"날짜·요일",MB_OK|MB_ICONWARNING);return FALSE;
}
bool linebreakClipboard(const std::wstring& text){
 std::wstring windows;for(wchar_t c:text){if(c==L'\n')windows+=L'\r';windows+=c;}
 HGLOBAL data=GlobalAlloc(GMEM_MOVEABLE,(windows.size()+1)*sizeof(wchar_t));if(!data)return false;
 void* memory=GlobalLock(data);if(!memory){GlobalFree(data);return false;}
 memcpy(memory,windows.c_str(),(windows.size()+1)*sizeof(wchar_t));GlobalUnlock(data);
 if(!OpenClipboard(nullptr)){GlobalFree(data);return false;}
 bool success=EmptyClipboard()&&SetClipboardData(CF_UNICODETEXT,data);CloseClipboard();if(!success)GlobalFree(data);return success;
}
BOOL applyLineBreakCleanup(CHwpObject& hwp){
 bool changed=false;
 try{
  const bool cells=(hwp.get_SelectionMode()&0x0f)==3;BatchPosition start,end;CellSelectionSnapshot selection;
  if(cells){
   long selected=0,unreadable=0;std::vector<BatchPosition> targets;
   if(!cellCollect(hwp,targets,selected,unreadable,true,&selection)||unreadable)throw std::runtime_error("cells unavailable");
   struct CellEdit{BatchPosition first,last;std::wstring before,after;};std::vector<CellEdit> edits;
   std::map<long,std::pair<long,long>> ranges;for(const auto& target:targets){auto found=ranges.find(target.list);if(found==ranges.end())ranges[target.list]={target.para,target.para};else{found->second.first=(std::min)(found->second.first,target.para);found->second.second=(std::max)(found->second.second,target.para);}}
   for(const auto& range:ranges){std::wstring lastText;if(!batchParagraph(hwp,range.first,range.second.second,lastText))throw std::runtime_error("read failed");
    BatchPosition first{range.first,range.second.first,0},last{range.first,range.second.second,(long)lastText.size()};
    if(!restoreDateText(hwp,first,last))throw std::runtime_error("selection failed");COleVariant cellXml(hwp.GetTextFile(L"HWPML2X",L"saveblock"));if(cellXml.vt!=VT_BSTR||!cellXml.bstrVal)throw std::runtime_error("read failed");
    std::wstring markup(cellXml.bstrVal,SysStringLen(cellXml.bstrVal));if(std::regex_search(markup,std::wregex(L"<(?:TABLE|PICTURE)(?:\\s|>)",std::regex::icase)))throw std::runtime_error("complex cell");
    COleVariant raw(hwp.GetTextFile(L"TEXT",L"saveblock"));if(raw.vt!=VT_BSTR||!raw.bstrVal)throw std::runtime_error("read failed");
    std::wstring source(raw.bstrVal,SysStringLen(raw.bstrVal));if(source.find(L'\t')!=std::wstring::npos)throw std::runtime_error("complex cell");
    std::wstring output=NativeCleanLineBreaks(source);if(source!=output)edits.push_back({first,last,source,output});}
   for(auto it=edits.rbegin();it!=edits.rend();++it){if(!restoreDateText(hwp,it->first,it->last))throw std::runtime_error("selection failed");
    COleVariant raw(hwp.GetTextFile(L"TEXT",L"saveblock"));if(raw.vt!=VT_BSTR||!raw.bstrVal||std::wstring(raw.bstrVal,SysStringLen(raw.bstrVal))!=it->before)throw std::runtime_error("selection mismatch");
    if(!linebreakClipboard(it->after)||!batchRun(hwp,L"Paste"))throw std::runtime_error("paste failed");changed=true;}
   if(!restoreDateCells(hwp,selection)){MessageBoxW(GetForegroundWindow(),L"처리는 완료했지만 셀 선택을 복원하지 못했습니다.",L"줄바꿈 정리",MB_OK|MB_ICONWARNING);return FALSE;}
   return TRUE;
  }
  if(!batchSelected(hwp,start,end)||start.list!=end.list)throw std::runtime_error("selection unavailable");
  COleVariant xml(hwp.GetTextFile(L"HWPML2X",L"saveblock"));if(xml.vt!=VT_BSTR||!xml.bstrVal)throw std::runtime_error("selection unavailable");
  std::wstring markup(xml.bstrVal,SysStringLen(xml.bstrVal));if(std::regex_search(markup,std::wregex(L"<(?:TABLE|PICTURE)(?:\\s|>)",std::regex::icase)))throw std::runtime_error("object selected");
  COleVariant raw(hwp.GetTextFile(L"TEXT",L"saveblock"));if(raw.vt!=VT_BSTR||!raw.bstrVal)throw std::runtime_error("selection unavailable");
  std::wstring source(raw.bstrVal,SysStringLen(raw.bstrVal));if(source.find(L'\t')!=std::wstring::npos)throw std::runtime_error("tab selected");
  std::wstring output=NativeCleanLineBreaks(source);if(output==source)return TRUE;
  if(!linebreakClipboard(output))throw std::runtime_error("clipboard unavailable");
  if(!batchRun(hwp,L"Paste"))throw std::runtime_error("paste failed");changed=true;
  BatchPosition finish;hwp.GetPos(&finish.list,&finish.para,&finish.pos);
  if(!restoreDateText(hwp,start,finish)){MessageBoxW(GetForegroundWindow(),L"처리는 완료했지만 선택 범위를 복원하지 못했습니다.",L"줄바꿈 정리",MB_OK|MB_ICONWARNING);return FALSE;}
  return TRUE;
 }catch(CException* error){error->Delete();}catch(...){}
 MessageBoxW(GetForegroundWindow(),changed?L"작업이 일부 진행된 뒤 중단됐습니다. 필요하면 실행 취소해 주세요.":L"선택한 글자 또는 셀 범위를 확인하지 못했습니다. 표나 그림을 제외한 글자를 선택해 주세요.",L"줄바꿈 정리",MB_OK|MB_ICONWARNING);return FALSE;
}

}

#include "native_logo.inc"
#include "native_picture_fit.inc"
BOOL OnDateKorean(CHwpObject& hwp){return applyDateOperation(hwp,NativeDateMode::Korean);}
BOOL OnDateDot(CHwpObject& hwp){return applyDateOperation(hwp,NativeDateMode::Dot);}
BOOL OnDatePadded(CHwpObject& hwp){return applyDateOperation(hwp,NativeDateMode::Padded);}
BOOL OnWeekdayAdd(CHwpObject& hwp){return applyDateOperation(hwp,NativeDateMode::AddWeekday);}
BOOL OnWeekdayRemove(CHwpObject& hwp){return applyDateOperation(hwp,NativeDateMode::RemoveWeekday);}
BOOL OnLineBreakCleanup(CHwpObject& hwp){return applyLineBreakCleanup(hwp);}

namespace {
bool regulationScanSelectionText(CHwpObject& hwp,size_t expected,std::wstring& text){
 // TEXT saveblock can prepend the paragraph's generated list number.
 COleVariant option(0L),range(0x00ffL),zero(0L);
 bool scanning=false;
 try{
  scanning=hwp.InitScan(option,range,zero,zero,zero,zero)!=FALSE;
  if(!scanning)return false;
  std::wstring result;
  bool complete=false;
  for(;;){
   CComBSTR part;
   const long status=hwp.GetText(&part);
   if(status<0||status>100||part.Length()>expected-result.size())break;
   if(part)result.append(part,part.Length());
   if(status==0||status==1){complete=true;break;}
   if(!part.Length())break;
  }
  hwp.ReleaseScan();
  if(!complete||result.size()!=expected||result.find_first_of(L"\r\n\t")!=std::wstring::npos)return false;
  text.swap(result);
  return true;
 }catch(CException* error){error->Delete();}catch(...){}
 if(scanning){try{hwp.ReleaseScan();}catch(CException* error){error->Delete();}catch(...){}}
 return false;
}
bool regulationSelectionXmlText(CHwpObject& hwp,size_t expected,std::wstring& text){
 COleVariant raw(hwp.GetTextFile(L"HWPML2X",L"saveblock"));
 if(raw.vt!=VT_BSTR||!raw.bstrVal)return false;
 CComPtr<IXMLDOMDocument> doc;if(FAILED(doc.CoCreateInstance(__uuidof(DOMDocument60))))return false;
 doc->put_async(VARIANT_FALSE);doc->put_resolveExternals(VARIANT_FALSE);doc->put_validateOnParse(VARIANT_FALSE);
 VARIANT_BOOL loaded=VARIANT_FALSE;if(FAILED(doc->loadXML(raw.bstrVal,&loaded))||loaded!=VARIANT_TRUE)return false;
 auto nodes=[&](const wchar_t* path,CComPtr<IXMLDOMNodeList>& out)->long{
  if(FAILED(doc->selectNodes(CComBSTR(path),&out))||!out)return -1;long count=0;return SUCCEEDED(out->get_length(&count))?count:-1;
 };
 CComPtr<IXMLDOMNodeList> paragraphs,other,chars;
 if(nodes(L"/HWPML/BODY/SECTION/P",paragraphs)!=1||
    nodes(L"/HWPML/BODY/SECTION/P/TEXT/*[not(self::CHAR)] | /HWPML/BODY/SECTION/P/TEXT/CHAR/*",other)!=0)return false;
 long count=nodes(L"/HWPML/BODY/SECTION/P/TEXT/CHAR",chars);if(count<1)return false;
 std::wstring result;
 for(long i=0;i<count;++i){CComPtr<IXMLDOMNode> node;CComBSTR value;if(FAILED(chars->get_item(i,&node))||!node||FAILED(node->get_text(&value)))return false;if(value)result.append(value,value.Length());}
 if(result.size()!=expected||result.find_first_of(L"\r\n\t")!=std::wstring::npos)return false;
 text.swap(result);return true;
}
}

BOOL OnRegulationWrap(CHwpObject& hwp){
 BatchPosition start,end;bool changed=false,captured=false;
 std::wstring reason=L"선택한 규정명을 처리하지 못했습니다.";
 try{
  if((hwp.get_SelectionMode()&0x0f)==3 || !batchSelected(hwp,start,end) || start.list!=end.list || start.para!=end.para) throw std::runtime_error("selection");
  captured=true;
  const size_t length=static_cast<size_t>(end.pos-start.pos);
  auto selectedText=[&](size_t expected){
   std::wstring text;
   if(regulationScanSelectionText(hwp,expected,text)||regulationSelectionXmlText(hwp,expected,text))return text;
   COleVariant raw(hwp.GetTextFile(L"TEXT",L"saveblock"));
   if(raw.vt==VT_BSTR&&raw.bstrVal)
    text=RegulationSelectionText(std::wstring(raw.bstrVal,SysStringLen(raw.bstrVal)),expected);
   if(text.size()==expected&&text.find_first_of(L"\r\n\t")==std::wstring::npos)return text;
   throw std::runtime_error("selection text");
  };
  std::wstring text=selectedText(length);
  if(text.size()!=length || text.find_first_of(L"\r\n\t")!=std::wstring::npos) throw std::runtime_error("complex selection");
  long base=start.pos;size_t first=0;
  auto neighbor=[&](long a,long b)->std::wstring{try{if(batchSelectText(hwp,start.list,start.para,a,b))return selectedText(static_cast<size_t>(b-a));}catch(CException* e){e->Delete();}catch(...){}return {};};
  if(start.pos>0){std::wstring before=neighbor(start.pos-1,start.pos);if(before==L"「" || before==L"｢"){text.insert(0,before);--base;++first;}}
  std::wstring after=neighbor(end.pos,end.pos+1);if(after==L"」" || after==L"｣")text+=after;
  std::vector<RegulationEdit> edits;if(!RegulationSelectionEdits(text,first,first+length,edits)) throw std::runtime_error("empty");
  long delta=0;
  for(const auto& edit:edits){
   long begin=base+(long)edit.start,finish=base+(long)edit.end;
   if(!batchSelectText(hwp,start.list,start.para,begin,finish)) throw std::runtime_error("select edit");
   if(finish>begin){
    if(selectedText(static_cast<size_t>(finish-begin))!=text.substr(edit.start,edit.end-edit.start)||
       batchSelectionCheck(hwp,start.list,start.para,begin,finish)!=BatchSelectionCheck::Match)
     throw std::runtime_error("edit mismatch");
    if(!batchRun(hwp,L"Delete"))throw std::runtime_error("delete");
    changed=true;
   }
   if(!captionInsertText(hwp,edit.value)) throw std::runtime_error("insert");
   changed=true;delta+=(long)edit.value.size()-(long)(edit.end-edit.start);
  }
  batchSelectText(hwp,start.list,start.para,start.pos,end.pos+delta);
  return TRUE;
 }catch(CException* e){e->Delete();reason=L"한글에서 선택 범위 또는 문서 내용을 읽지 못했습니다.";}catch(const std::exception& e){
  const std::string detail=e.what();
  if(detail=="selection")reason=L"한 문단 또는 한 셀 안에서 규정명 글자만 선택해 주세요.";
  else if(detail=="selection text"||detail=="complex selection")reason=L"한글에서 선택한 글자를 정확히 읽지 못했습니다. 한 문단이나 한 셀 안에서 규정명 글자만 선택해 주세요.";
  else if(detail=="empty")reason=L"선택한 규정명의 괄호 범위를 확인하지 못했습니다.";
  else if(detail=="select edit"||detail=="edit mismatch")reason=L"바꿀 괄호의 위치 또는 내용을 확인하지 못했습니다.";
  else if(detail=="delete"||detail=="insert")reason=L"괄호를 문서에 적용하지 못했습니다.";
 }catch(...){}
 if(captured&&!changed){try{batchSelectText(hwp,start.list,start.para,start.pos,end.pos);}catch(CException* e){e->Delete();}catch(...){}}
 if(changed)reason+=L"\n\n괄호가 일부만 적용됐을 수 있습니다. 확인 후 필요하면 실행 취소해 주세요.";
 MessageBoxW(GetForegroundWindow(),reason.c_str(),L"규정명 괄호",MB_OK|MB_ICONWARNING);
 return FALSE;
}

namespace {
BOOL applyObjectMargins(CHwpObject& hwp,bool clear){
 try{
  CComPtr<IDispatch> selected;selected.Attach(hwp.get_CurSelectedCtrl());
  if(!selected){if(!batchInTable(hwp)||!batchRun(hwp,L"SelectCtrlReverse"))throw std::runtime_error("no object");selected.Attach(hwp.get_CurSelectedCtrl());}
  if(!selected)throw std::runtime_error("no object");
  CDHwpCtrlCode ctrl;ctrl.AttachDispatch(selected.Detach());std::wstring id=static_cast<LPCWSTR>(ctrl.get_CtrlID()),desc=static_cast<LPCWSTR>(ctrl.get_UserDesc());std::transform(desc.begin(),desc.end(),desc.begin(),towlower);
  const bool table=id==L"tbl"||desc.find(L"table")!=std::wstring::npos||desc.find(L"\ud45c")!=std::wstring::npos;
  const bool picture=id==L"pic"||id==L"pict"||id==L"img"||desc.find(L"picture")!=std::wstring::npos||desc.find(L"image")!=std::wstring::npos||desc.find(L"\uadf8\ub9bc")!=std::wstring::npos;
  if((!table&&!picture)||!ApplyNativeObjectMargins(hwp,NativeTableAutomationPreset(),clear,table))throw std::runtime_error("margin apply failed");
  return TRUE;
 }catch(CException* e){e->Delete();}catch(...){}
 MessageBoxW(GetForegroundWindow(),L"\ud45c \ub610\ub294 \uadf8\ub9bc\uc744 \uc120\ud0dd\ud558\uac70\ub098 \ud45c \uc140 \uc548\uc5d0 \ucee4\uc11c\ub97c \ub450\uace0 \ub2e4\uc2dc \uc2e4\ud589\ud574 \uc8fc\uc138\uc694.",L"\ubc14\uae65 \uc5ec\ubc31",MB_OK|MB_ICONWARNING);return FALSE;
}
}
BOOL OnMarginApply(CHwpObject& hwp){return applyObjectMargins(hwp,false);}
BOOL OnMarginClear(CHwpObject& hwp){return applyObjectMargins(hwp,true);}

BOOL OnCaptionApply(CHwpObject& hwp){
 BatchPosition start,end,originalEnd;bool captured=false,changed=false;
 auto restore=[&](){if(!captured)return;try{batchRun(hwp,L"Cancel");if(hwp.SetPos(start.list,start.para,start.pos))hwp.SelectText(start.para,start.pos,originalEnd.para,originalEnd.pos);}catch(CException* e){e->Delete();}catch(...){}};
 auto fail=[&](const wchar_t* reason){restore();std::wstring message=reason;if(changed)message+=L"\n\n\uc81c\ubaa9\uc744 \uc798\ub77c\ub0b8 \ud6c4 \uc911\ub2e8\ub410\uc2b5\ub2c8\ub2e4. \ud544\uc694\ud558\uba74 \uc2e4\ud589 \ucde8\uc18c\ub85c \ubcf5\uc6d0\ud574 \uc8fc\uc138\uc694.";MessageBoxW(nullptr,message.c_str(),L"\ucea1\uc158 \uc6d0\ud074\ub9ad",MB_OK|MB_ICONWARNING);return FALSE;};
 try{
  if((hwp.get_SelectionMode()&0x0f)==3||!batchSelected(hwp,start,end)||start.list!=end.list)return fail(L"\ud45c\ub098 \uadf8\ub9bc \ubc14\ub85c \uc704 \ucea1\uc158 \uc81c\ubaa9 \ud55c \uc904\ub9cc \uc120\ud0dd\ud574 \uc8fc\uc138\uc694.");
  originalEnd=end;captured=true;
  // Selecting a complete line can include the following paragraph boundary.
  if(start.para!=end.para){
   if(end.para!=start.para+1 || end.pos!=0)return fail(L"\ucea1\uc158 \uc81c\ubaa9 \ud55c \ubb38\ub2e8\ub9cc \uc120\ud0dd\ud574 \uc8fc\uc138\uc694.");
   long origin=0;std::wstring paragraph;
   if(!batchInlineOrigin(hwp,start.list,start.para,origin)||!batchParagraph(hwp,start.list,start.para,paragraph)||start.pos<origin)return fail(L"\ucea1\uc158 \uc81c\ubaa9 \uc704\uce58\ub97c \ud655\uc778\ud558\uc9c0 \ubabb\ud588\uc2b5\ub2c8\ub2e4.");
   end.para=start.para;end.pos=origin+static_cast<long>(paragraph.size());
   if(end.pos<=start.pos||!batchSelectText(hwp,start.list,start.para,start.pos,end.pos))return fail(L"\ucea1\uc158 \uc81c\ubaa9\uc744 \ub2e4\uc2dc \uc120\ud0dd\ud558\uc9c0 \ubabb\ud588\uc2b5\ub2c8\ub2e4.");
  }
  CComPtr<IDispatch> selectedCtrl;selectedCtrl.Attach(hwp.get_CurSelectedCtrl());if(selectedCtrl)return fail(L"제목 텍스트만 선택해 주세요.");
  COleVariant selectionXml(hwp.GetTextFile(L"HWPML2X",L"saveblock"));if(selectionXml.vt!=VT_BSTR||!selectionXml.bstrVal)return fail(L"선택 영역을 확인하지 못했습니다.");
  std::wstring selectedXml(selectionXml.bstrVal,SysStringLen(selectionXml.bstrVal));if(std::regex_search(selectedXml,std::wregex(L"<(?:TABLE|PICTURE)(?:\\s|>)",std::regex::icase)))return fail(L"개체를 제외하고 제목 텍스트만 선택해 주세요.");
  COleVariant value(hwp.GetTextFile(L"TEXT",L"saveblock"));std::wstring source=value.vt==VT_BSTR&&value.bstrVal?std::wstring(value.bstrVal,SysStringLen(value.bstrVal)):L"";
  NativeCaptionParts parts;if(!ParseNativeCaption(source,parts))return fail(L"표 또는 그림과 번호가 포함된 캡션 제목을 인식하지 못했습니다.");
  // Only remove the old paragraph when the selection covers all its text.
  long origin=0;std::wstring paragraph;
  bool wholeParagraph=batchInlineOrigin(hwp,start.list,start.para,origin)&&batchParagraph(hwp,start.list,start.para,paragraph)&&
   start.pos==origin&&end.pos==origin+static_cast<long>(paragraph.size())&&paragraph==source;
  if(!batchSelectText(hwp,start.list,start.para,start.pos,end.pos))return fail(L"제목 선택을 복원하지 못했습니다.");
  auto styleSet=LoadNativeStyleSet();std::vector<BatchDocStyle> styles;bool stylesRead=batchStyles(hwp,styles);
  if(!batchRun(hwp,L"Cut"))return fail(L"\uc81c\ubaa9\uc744 \uc798\ub77c\ub0b4\uc9c0 \ubabb\ud588\uc2b5\ub2c8\ub2e4.");
  changed=true;captured=false;batchRun(hwp,L"Cancel");
  CComPtr<IDispatch> target;std::wstring kind;
  for(int i=0;i<8;++i){bool moved=batchRun(hwp,L"MoveDown");batchRun(hwp,L"SelectCtrlReverse");CComPtr<IDispatch> candidate;candidate.Attach(hwp.get_CurSelectedCtrl());
   if(candidate){CDHwpCtrlCode ctrl;ctrl.AttachDispatch(candidate.Detach());std::wstring id=static_cast<LPCWSTR>(ctrl.get_CtrlID()),desc=static_cast<LPCWSTR>(ctrl.get_UserDesc());std::transform(desc.begin(),desc.end(),desc.begin(),towlower);
    if(id==L"tbl"||desc.find(L"table")!=std::wstring::npos||desc.find(L"표")!=std::wstring::npos)kind=L"표";
    else if(id==L"pic"||id==L"pict"||id==L"img"||desc.find(L"picture")!=std::wstring::npos||desc.find(L"image")!=std::wstring::npos||desc.find(L"그림")!=std::wstring::npos)kind=L"그림";
    if(!kind.empty()){target.Attach(ctrl.DetachDispatch());break;}}
   batchRun(hwp,L"Cancel");if(!moved)break;
  }
  if(!target)return fail(L"아래에서 표 또는 그림을 찾지 못했습니다.");
  if(kind!=parts.kind)return fail(L"\uc81c\ubaa9 \uc544\ub798\uc5d0\uc11c \uac19\uc740 \uc885\ub958\uc758 \uac1c\uccb4\ub97c \ucc3e\uc9c0 \ubabb\ud588\uc2b5\ub2c8\ub2e4.");
  if(!batchRun(hwp,L"ShapeObjCaption"))return fail(L"\ucea1\uc158\uc744 \ub9cc\ub4e4\uc9c0 \ubabb\ud588\uc2b5\ub2c8\ub2e4.");
  batchRun(hwp,L"CaptionPosTop");
  const bool gapApplied=SetNativeCaptionGap(hwp,kind==L"표");
  const int labelLength=kind==L"\uadf8\ub9bc"?3:2;
  if(!batchRun(hwp,L"DeleteBack")||(!parts.suffix.empty()&&!captionInsertText(hwp,parts.suffix))||!batchRun(hwp,L"MoveLineBegin"))return fail(L"\ucea1\uc158 \ub4b7\ubd80\ubd84\uc744 \uc870\ub9bd\ud558\uc9c0 \ubabb\ud588\uc2b5\ub2c8\ub2e4.");
  for(int i=0;i<labelLength;++i)if(!batchRun(hwp,L"Delete"))return fail(L"\ucea1\uc158 \uae30\ubcf8 \ud45c\uae30\ub97c \ubc14\afb8\uc9c0 \ubabb\ud588\uc2b5\ub2c8\ub2e4.");
  if(!parts.prefix.empty()&&!captionInsertText(hwp,parts.prefix))return fail(L"\ucea1\uc158 \uc55e\ubd80\ubd84\uc744 \uc870\ub9bd\ud558\uc9c0 \ubabb\ud588\uc2b5\ub2c8\ub2e4.");
  bool styleApplied=false;if(stylesRead){for(const auto& entry:styleSet.paragraphEntries)if(entry.captionStyle){if(const auto* match=batchResolve(styles,entry.name)){styleApplied=batchApplyStyle(hwp,match->id);break;}}}
  if(wholeParagraph){
   CComPtr<IDispatch> captionPosition;captionPosition.Attach(hwp.GetPosBySet());
   std::wstring remaining;
   if(captionPosition&&batchParagraph(hwp,start.list,start.para,remaining)&&remaining.empty()&&
      hwp.SetPos(start.list,start.para,origin)&&hwp.SelectText(start.para,origin,start.para+1,0)){
    BatchPosition a,b;COleVariant boundary(hwp.GetTextFile(L"HWPML2X",L"saveblock"));
    if(batchSelected(hwp,a,b)&&a.list==start.list&&a.para==start.para&&a.pos==origin&&
       b.list==start.list&&b.para==start.para+1&&b.pos==0&&boundary.vt==VT_BSTR&&boundary.bstrVal){
     std::wstring xml(boundary.bstrVal,SysStringLen(boundary.bstrVal));
     if(!std::regex_search(xml,std::wregex(L"<(?:TABLE|PICTURE|FIELD|AUTONUM|BOOKMARK|CTRL)(?:\\s|>)",std::regex::icase)))batchRun(hwp,L"Delete");
    }
   }
   batchRun(hwp,L"Cancel");if(captionPosition)hwp.SetPosBySet(captionPosition);
  }
  if(!gapApplied)MessageBoxW(nullptr,L"캡션은 만들었지만 개체와의 간격을 2mm로 설정하지 못했습니다.",L"캡션 원클릭",MB_OK|MB_ICONWARNING);
  if(!styleApplied)MessageBoxW(nullptr,L"캡션은 만들었지만 캡션 스타일을 적용하지 못했습니다. 문서와 스타일 설정을 확인해 주세요.",L"캡션 원클릭",MB_OK|MB_ICONWARNING);return TRUE;
 }catch(CException* e){e->Delete();}catch(...){}
 return fail(L"캡션 처리 중 오류가 발생했습니다.");
}
BOOL OnExcelCleanup(CHwpObject& hwp){
 bool changed=false;CellSelectionSnapshot selection;
 try{
  if((hwp.get_SelectionMode()&0x0f)!=3)throw std::runtime_error("select cells");
  long selected=0,unreadable=0;std::vector<BatchPosition> targets;
  if(!cellCollect(hwp,targets,selected,unreadable,true,&selection)||unreadable)throw std::runtime_error("cell read failure");
  struct Padding{long list,para;std::wstring text;};std::vector<Padding> edits;
  for(const auto& target:targets){std::wstring text;if(!batchParagraph(hwp,target.list,target.para,text))throw std::runtime_error("paragraph read failure");size_t count=ExcelNumericPadding(text);if(count)edits.push_back({target.list,target.para,text.substr(0,count)});}
  for(const auto& edit:edits){if(!batchSelectText(hwp,edit.list,edit.para,0,(long)edit.text.size()))throw std::runtime_error("selection failure");COleVariant raw(hwp.GetTextFile(L"TEXT",L"saveblock"));if(raw.vt!=VT_BSTR||!raw.bstrVal||std::wstring(raw.bstrVal,SysStringLen(raw.bstrVal))!=edit.text)throw std::runtime_error("text mismatch");}
  for(auto it=edits.rbegin();it!=edits.rend();++it){if(!batchSelectText(hwp,it->list,it->para,0,(long)it->text.size()))throw std::runtime_error("selection failure");COleVariant raw(hwp.GetTextFile(L"TEXT",L"saveblock"));if(raw.vt!=VT_BSTR||!raw.bstrVal||std::wstring(raw.bstrVal,SysStringLen(raw.bstrVal))!=it->text)throw std::runtime_error("text mismatch");if(!batchRun(hwp,L"Delete"))throw std::runtime_error("delete failure");changed=true;}
  std::wstring failures;const wchar_t* names[]={L"표내용-중간 스타일",L"흰색 배경",L"검정 글자",L"얇은 테두리"};
  for(int i=0;i<4;++i){if(!restoreDateCells(hwp,selection))throw std::runtime_error("cell restore failed");if(!NativeExcelFormat(hwp,i)){if(!failures.empty())failures+=L", ";failures+=names[i];}else changed=true;}
  if(!restoreDateCells(hwp,selection))throw std::runtime_error("cell restore failed");
  if(!failures.empty()){MessageBoxW(GetForegroundWindow(),(L"다음 항목을 적용하지 못했습니다: "+failures+L"\n문서에서 결과를 확인하세요.").c_str(),L"엑셀표 정리",MB_OK|MB_ICONWARNING);return FALSE;}return TRUE;
 }catch(CException* e){e->Delete();}catch(...){}
 MessageBoxW(GetForegroundWindow(),changed?L"일부 작업 후 중단됐습니다. 문서를 확인하고 필요하면 실행 취소하세요.":L"표에서 정리할 셀을 블록 선택해 주세요. 읽을 수 없는 셀이 있으면 중단합니다.",L"엑셀표 정리",MB_OK|MB_ICONWARNING);return FALSE;
}
