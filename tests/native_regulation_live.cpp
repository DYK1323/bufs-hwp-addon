#include "../HwpUserAction/stdafx.h"
#include <cstdio>
#include <tlhelp32.h>
#include "../Objects/HwpObjects/CXHwpDocuments.h"
#include "../Objects/HwpObjects/CXHwpDocument.h"
int WINAPI RegulationTestMessageBox(HWND,LPCWSTR message,LPCWSTR,UINT){fwprintf(stderr,L"%ls\n",message);return IDOK;}
#define MessageBoxW RegulationTestMessageBox
#include "../HwpUserAction/UserActions.cpp"
#undef MessageBoxW

static std::set<DWORD> hwpProcesses(){
 HANDLE snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
 if(snapshot==INVALID_HANDLE_VALUE)throw std::runtime_error("process snapshot");
 PROCESSENTRY32W entry={sizeof(entry)};
 std::set<DWORD> processes;
 if(Process32FirstW(snapshot,&entry))do{
  if(_wcsicmp(entry.szExeFile,L"Hwp.exe")==0)processes.insert(entry.th32ProcessID);
 }while(Process32NextW(snapshot,&entry));
 CloseHandle(snapshot);
 return processes;
}

static void checkNumberedSelection(CHwpObject& hwp,short headingType,bool alreadyWrapped){
 CXHwpDocuments docs(hwp.get_XHwpDocuments());
 CXHwpDocument doc(docs.Add(FALSE));
 doc.SetActive_XHwpDocument();
 BatchPosition origin;
 hwp.GetPos(&origin.list,&origin.para,&origin.pos);
 const std::wstring prefix=L"절차 ",suffix=L" 이후",selected=L"마련";
 const auto paragraph=prefix+(alreadyWrapped?L"「"+selected+L"」":selected)+suffix;
 if(!captionInsertText(hwp,paragraph))throw std::runtime_error("insert fixture");
 CDHwpAction shape(hwp.CreateAction(L"ParagraphShape"));
 CDHwpParameterSet params(shape.CreateSet());
 COleVariant type(headingType);
 if(!shape.GetDefault(params))throw std::runtime_error("paragraph shape defaults");
 params.SetItem(L"HeadingType",type);
 if(!shape.Execute(params))throw std::runtime_error("paragraph heading");
 const auto start=origin.pos+static_cast<long>(prefix.size())+(alreadyWrapped?1:0);
 const auto end=start+static_cast<long>(selected.size());
 if(!batchSelectText(hwp,origin.list,origin.para,start,end))throw std::runtime_error("numbered selection");
 COleVariant exported(hwp.GetTextFile(L"TEXT",L"saveblock"));
 if(exported.vt!=VT_BSTR||!exported.bstrVal||SysStringLen(exported.bstrVal)<=selected.size())
  throw std::runtime_error("fixture export must include the generated heading");
 std::wstring scanned;
 if(!regulationScanSelectionText(hwp,selected.size(),scanned)||scanned!=selected)
  throw std::runtime_error("scan included characters outside the selection");
 if(!OnRegulationWrap(hwp))throw std::runtime_error("wrap within a list paragraph");
 const auto expected=prefix+L"｢"+selected+L"｣"+suffix;
 if(!batchSelectText(hwp,origin.list,origin.para,origin.pos,origin.pos+static_cast<long>(expected.size()))||
    !regulationScanSelectionText(hwp,expected.size(),scanned)||scanned!=expected)
  throw std::runtime_error("surrounding text or bracket formatting changed unexpectedly");
 doc.Close(FALSE);
}

int wmain(int argc,wchar_t** argv){
 if(argc>2 || !AfxWinInit(GetModuleHandleW(nullptr),nullptr,GetCommandLineW(),0) || FAILED(CoInitialize(nullptr)))return 1;
 CHwpObject hwp;int result=1;bool isolated=false;
 try{
  const auto beforePids=hwpProcesses();
  if(!hwp.CreateDispatch(L"HWPFrame.HwpObject"))throw std::runtime_error("create");
  size_t newProcesses=0;
  for(DWORD pid:hwpProcesses())if(!beforePids.count(pid))++newProcesses;
  if(newProcesses!=1)throw std::runtime_error("could not identify isolated Hancom instance");
  isolated=true;
  checkNumberedSelection(hwp,2,false);
  checkNumberedSelection(hwp,2,true);
  checkNumberedSelection(hwp,3,false);
  puts("Numbered and bulleted selections, surrounding text and adjacent brackets passed.");
  if(argc==2){
  COleVariant format(L"HWPX"),options(L"forceopen:true");
  if(!hwp.Open(argv[1],format,options))throw std::runtime_error("open");
  const std::wstring name=L"대학교육 및 행정서비스 환류 체계(CQI) 운영에 관한 규정";
  std::wstring before;if(!batchParagraph(hwp,0,17,before)||before.find(L'「')==std::wstring::npos)throw std::runtime_error("fixture");
  if(!hwp.SetPos(0,17,6)||!OnBatchOutline(hwp))throw std::runtime_error("batch bracket conversion");
  std::wstring converted;if(!batchParagraph(hwp,0,17,converted)||converted.find_first_of(L"「」")!=std::wstring::npos||converted.find(L'｢')==std::wstring::npos||converted.find(L'｣')==std::wstring::npos)throw std::runtime_error("batch output");
  if(!hwp.SetPos(0,17,6) || !hwp.SelectText(17,6,17,6+(long)name.size()))throw std::runtime_error("select");
  if(!OnRegulationWrap(hwp))throw std::runtime_error("action");
  std::wstring paragraph;if(!batchParagraph(hwp,0,17,paragraph))throw std::runtime_error("read");
  if(paragraph.find(L"｢"+name+L"｣")==std::wstring::npos)throw std::runtime_error("unexpected output");
  }
  result=0;
 }catch(CException* e){e->Delete();}catch(const std::exception& e){fprintf(stderr,"%s\n",e.what());}
 try{if(isolated){hwp.SetMessageBoxMode(0x20000);hwp.Quit();}}catch(CException* e){e->Delete();}
 hwp.ReleaseDispatch();
 CoUninitialize();return result;
}
