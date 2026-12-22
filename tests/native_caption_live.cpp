#include "../HwpUserAction/stdafx.h"
#include "../Objects/HwpObjects/CHTableCreation.h"
#include "../Objects/HwpObjects/CXHwpDocuments.h"
#include "../Objects/HwpObjects/CXHwpDocument.h"
#include <algorithm>
#include <cstdio>
#include <stdexcept>
#include <tlhelp32.h>
#include <vector>

static std::vector<DWORD> hwpProcesses(){
 HANDLE snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
 if(snapshot==INVALID_HANDLE_VALUE)throw std::runtime_error("process snapshot");
 PROCESSENTRY32W entry={sizeof(entry)};std::vector<DWORD> result;
 if(Process32FirstW(snapshot,&entry))do{if(_wcsicmp(entry.szExeFile,L"Hwp.exe")==0)result.push_back(entry.th32ProcessID);}while(Process32NextW(snapshot,&entry));
 CloseHandle(snapshot);return result;
}
int WINAPI CaptionTestMessageBox(HWND,LPCWSTR message,LPCWSTR title,UINT){fwprintf(stderr,L"[%ls] %ls\n",title,message);return IDOK;}
#define MessageBoxW CaptionTestMessageBox
#include "../HwpUserAction/UserActions.cpp"
#undef MessageBoxW

int main(){
 const auto before=hwpProcesses();
 if(!AfxWinInit(GetModuleHandleW(nullptr),nullptr,GetCommandLineW(),0)||FAILED(CoInitialize(nullptr)))return 1;
 wchar_t temp[MAX_PATH];GetTempPathW(MAX_PATH,temp);std::wstring root=std::wstring(temp)+L"bufs-caption-live-"+std::to_wstring(GetCurrentProcessId());
 CreateDirectoryW(root.c_str(),nullptr);std::wstring settings=root+L"\\BUFS-HWP-Addon";CreateDirectoryW(settings.c_str(),nullptr);
 if(!CopyFileW(L"style-sets.json",(settings+L"\\style-sets.json").c_str(),FALSE))return 1;
 SetEnvironmentVariableW(L"APPDATA",root.c_str());
 CHwpObject hwp;DWORD ownedPid=0;int result=1;
 try{
  if(!hwp.CreateDispatch(L"HWPFrame.HwpObject"))throw std::runtime_error("CreateDispatch");
  auto after=hwpProcesses();std::vector<DWORD> added;
  for(auto pid:after)if(std::find(before.begin(),before.end(),pid)==before.end())added.push_back(pid);
  if(added.size()!=1)throw std::runtime_error("cannot identify isolated Hwp process");
  ownedPid=added[0];fprintf(stderr,"isolated Hwp PID=%lu\n",ownedPid);
  COleVariant text(L"앞 문장\r\n[표 1] 제목\r\n");
  if(!hwp.SetTextFile(text,L"TEXT",L"")||!batchRun(hwp,L"MoveDocEnd"))throw std::runtime_error("setup text");
  CHAction actions(hwp.get_HAction());CHParameterSet parameters(hwp.get_HParameterSet());CHTableCreation table(parameters.get_HTableCreation());CDHwpParameterSet set(table.get_HSet());
  if(!actions.GetDefault(L"TableCreate",set))throw std::runtime_error("table defaults");
  table.put_Rows(1);table.put_Cols(1);if(!actions.Execute(L"TableCreate",set))throw std::runtime_error("table create");
  if(!hwp.SetPos(0,1,0)||!hwp.SelectText(1,0,1,8))throw std::runtime_error("select title");
  if(!OnCaptionApply(hwp))throw std::runtime_error("caption action");
  COleVariant xml(hwp.GetTextFile(L"HWPML2X",L""));
  if(xml.vt!=VT_BSTR||!xml.bstrVal)throw std::runtime_error("document snapshot");
  std::wstring document(xml.bstrVal,SysStringLen(xml.bstrVal));
  FILE* trace=nullptr;if(_wfopen_s(&trace,L"test-output\\caption-live-result.xml",L"w, ccs=UTF-8")==0){fwprintf(trace,L"%ls",document.c_str());fclose(trace);}
  size_t paragraph=document.find(L"앞 문장"),tableAt=document.find(L"<TABLE",paragraph);
  if(paragraph==std::wstring::npos||tableAt==std::wstring::npos)throw std::runtime_error("snapshot content");
  size_t count=0;for(size_t p=paragraph;(p=document.find(L"<P ",p))!=std::wstring::npos&&p<tableAt;p+=3)++count;
  fprintf(stderr,"body paragraphs between preceding text and table: %zu\n",count);
  if(count!=1)throw std::runtime_error("empty paragraph remains before captioned table");
  CXHwpDocuments docs(hwp.get_XHwpDocuments());CXHwpDocument partial(docs.Add(FALSE));partial.SetActive_XHwpDocument();
  COleVariant partialText(L"앞 문장\r\n남은말 [표 1] 제목\r\n");
  if(!hwp.SetTextFile(partialText,L"TEXT",L"")||!batchRun(hwp,L"MoveDocEnd"))throw std::runtime_error("partial setup text");
  if(!actions.GetDefault(L"TableCreate",set))throw std::runtime_error("partial table defaults");
  table.put_Rows(1);table.put_Cols(1);if(!actions.Execute(L"TableCreate",set))throw std::runtime_error("partial table create");
  if(!hwp.SetPos(0,1,4)||!hwp.SelectText(1,4,1,12))throw std::runtime_error("select partial title");
  if(!OnCaptionApply(hwp))throw std::runtime_error("partial caption action");
  COleVariant partialXml(hwp.GetTextFile(L"HWPML2X",L""));
  if(partialXml.vt!=VT_BSTR||!partialXml.bstrVal)throw std::runtime_error("partial snapshot");
  std::wstring partialDoc(partialXml.bstrVal,SysStringLen(partialXml.bstrVal));
  size_t remaining=partialDoc.find(L"남은말"),partialTable=partialDoc.find(L"<TABLE",remaining);
  if(remaining==std::wstring::npos||partialTable==std::wstring::npos||partialDoc.find(L"<CAPTION",partialTable)==std::wstring::npos)throw std::runtime_error("partial text, table or caption lost");
  size_t partialCount=0;for(size_t p=remaining;(p=partialDoc.find(L"<P ",p))!=std::wstring::npos&&p<partialTable;p+=3)++partialCount;
  if(partialCount!=1)throw std::runtime_error("partial paragraph boundary changed");
  fprintf(stderr,"partial title: surrounding text, paragraph, table and caption preserved\n");
  result=0;
 }catch(CException* e){e->Delete();fprintf(stderr,"MFC exception\n");}catch(const std::exception& e){fprintf(stderr,"error: %s\n",e.what());}
 if(ownedPid){try{hwp.Quit();}catch(CException* e){e->Delete();}catch(...){}}
 hwp.ReleaseDispatch();CoUninitialize();
 if(ownedPid){HANDLE process=OpenProcess(SYNCHRONIZE|PROCESS_TERMINATE,FALSE,ownedPid);if(process){if(WaitForSingleObject(process,3000)==WAIT_TIMEOUT)TerminateProcess(process,0);CloseHandle(process);}}
 return result;
}
