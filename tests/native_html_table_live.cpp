#include "../HwpUserAction/stdafx.h"
#include "../Objects/HwpObjects/CXHwpDocuments.h"
#include "../Objects/HwpObjects/CXHwpDocument.h"
#include <cstdio>
#include <algorithm>
#include <vector>
#include <stdexcept>
#include <tlhelp32.h>
std::vector<DWORD> hwpProcesses(){HANDLE s=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);if(s==INVALID_HANDLE_VALUE)throw std::runtime_error("process snapshot");PROCESSENTRY32W e={sizeof(e)};std::vector<DWORD> found;if(Process32FirstW(s,&e)){do{if(_wcsicmp(e.szExeFile,L"Hwp.exe")==0)found.push_back(e.th32ProcessID);}while(Process32NextW(s,&e));}CloseHandle(s);return found;}
int WINAPI HtmlTestMessageBox(HWND,LPCWSTR message,LPCWSTR title,UINT){fwprintf(stderr,L"[%s] %s\n",title,message);return IDYES;}
#define MessageBoxW HtmlTestMessageBox
#include "../HwpUserAction/UserActions.cpp"
#undef MessageBoxW

bool has(CHwpObject& hwp,const wchar_t* format,const wchar_t* value){COleVariant data(hwp.GetTextFile(format,L""));return data.vt==VT_BSTR&&data.bstrVal&&std::wstring(data.bstrVal).find(value)!=std::wstring::npos;}
bool selectAll(CHwpObject& hwp){return batchRun(hwp,L"SelectAll");}
bool setText(CHwpObject& hwp,const wchar_t* text){COleVariant value(text);return hwp.SetTextFile(value,L"TEXT",L"")!=FALSE;}
int main(){
 const auto before=hwpProcesses();
 if(!AfxWinInit(GetModuleHandleW(nullptr),nullptr,GetCommandLineW(),0)||FAILED(CoInitialize(nullptr)))return 1;
 wchar_t temp[MAX_PATH];GetTempPathW(MAX_PATH,temp);std::wstring root=std::wstring(temp)+L"bufs-html-live-"+std::to_wstring(GetCurrentProcessId());CreateDirectoryW(root.c_str(),nullptr);SetEnvironmentVariableW(L"APPDATA",root.c_str());
 CHwpObject hwp;bool created=false;DWORD ownedPid=0;int rc=1;
 try{
  if(!hwp.CreateDispatch(L"HWPFrame.HwpObject"))throw std::runtime_error("CreateDispatch");
  auto after=hwpProcesses();std::vector<DWORD> added;for(auto pid:after)if(std::find(before.begin(),before.end(),pid)==before.end())added.push_back(pid);
  if(added.size()!=1)throw std::runtime_error("cannot identify isolated Hwp process");created=true;ownedPid=added[0];fprintf(stderr,"owned Hwp PID=%lu\n",ownedPid);
  const wchar_t* html=L"<table>\r\n<tr><th>제목</th><th>값</th></tr>\r\n<tr><td>첫째</td><td>A &amp; B</td></tr>\r\n</table>";
  if(!setText(hwp,html)||!selectAll(hwp)||!OnMarkdownWithRules(hwp))throw std::runtime_error("standalone conversion");
  if(!has(hwp,L"HWPML2X",L"<TABLE")||!has(hwp,L"TEXT",L"A & B")||has(hwp,L"TEXT",L"<table>"))throw std::runtime_error("standalone result");
  CXHwpDocuments docs(hwp.get_XHwpDocuments());CXHwpDocument batchDocument(docs.Add(FALSE));batchDocument.SetActive_XHwpDocument();
  const wchar_t* batch=L"앞 문장\r\n<table>\r\n<tr><th>제목</th><th>값</th></tr>\r\n<tr><td>첫째</td><td>둘째</td></tr>\r\n</table>\r\n뒤 문장";
  if(!setText(hwp,batch)||!selectAll(hwp))throw std::runtime_error("batch setup");
  {BatchPosition a,b;bool got=batchSelected(hwp,a,b);fprintf(stderr,"selection mode=%ld got=%d start=%ld:%ld:%ld end=%ld:%ld:%ld\n",hwp.get_SelectionMode(),got,a.list,a.para,a.pos,b.list,b.para,b.pos);}
  if(!OnBatchOutline(hwp))throw std::runtime_error("batch conversion");
  fprintf(stderr,"batch table=%d before=%d after=%d cell=%d html=%d\n",has(hwp,L"HWPML2X",L"<TABLE"),has(hwp,L"TEXT",L"앞 문장"),has(hwp,L"TEXT",L"뒤 문장"),has(hwp,L"TEXT",L"둘째"),has(hwp,L"TEXT",L"<table>"));
  if(!has(hwp,L"HWPML2X",L"<TABLE")||!has(hwp,L"TEXT",L"앞 문장")||!has(hwp,L"TEXT",L"뒤 문장")||!has(hwp,L"TEXT",L"둘째")||has(hwp,L"TEXT",L"<table>"))throw std::runtime_error("batch result");
  CXHwpDocument partialDocument(docs.Add(FALSE));partialDocument.SetActive_XHwpDocument();
  if(!setText(hwp,html)||!hwp.SetPos(0,0,0))throw std::runtime_error("partial setup");
  BatchPosition origin;hwp.GetPos(&origin.list,&origin.para,&origin.pos);
  if(!hwp.SelectText(0,origin.pos,3,4)||!OnBatchOutline(hwp))throw std::runtime_error("partial batch");
  if(has(hwp,L"HWPML2X",L"<TABLE")||!has(hwp,L"TEXT",L"</table>"))throw std::runtime_error("partial selection converted");
  CXHwpDocument markdownDocument(docs.Add(FALSE));markdownDocument.SetActive_XHwpDocument();
  const wchar_t* markdown=L"앞 문장\r\n| 이름 | 값 |\r\n| --- | --- |\r\n| 하나 | 둘 |\r\n뒤 문장";
  if(!setText(hwp,markdown)||!selectAll(hwp)||!OnBatchOutline(hwp))throw std::runtime_error("markdown batch");
  if(!has(hwp,L"HWPML2X",L"<TABLE")||!has(hwp,L"TEXT",L"앞 문장")||!has(hwp,L"TEXT",L"뒤 문장")||!has(hwp,L"TEXT",L"하나")||has(hwp,L"TEXT",L"| --- |"))throw std::runtime_error("markdown batch result");
  CXHwpDocument emptyDocument(docs.Add(FALSE));emptyDocument.SetActive_XHwpDocument();
  const wchar_t* emptyHtml=L"<table>\r\n<tr><th>이름</th><th>내용</th></tr>\r\n<tr><td>첫째</td><td></td></tr>\r\n</table>";
  if(!setText(hwp,emptyHtml)||!selectAll(hwp)||!OnMarkdownWithRules(hwp))throw std::runtime_error("empty-cell conversion");
  if(!has(hwp,L"HWPML2X",L"<TABLE")||!has(hwp,L"TEXT",L"첫째")||has(hwp,L"TEXT",L"<table>"))throw std::runtime_error("empty-cell result");
  puts("standalone_and_batch_html_passed");rc=0;
 }catch(CException* e){e->Delete();}catch(const std::exception& e){fprintf(stderr,"error: %s\n",e.what());}
 if(created){try{hwp.Quit();}catch(CException* e){e->Delete();}catch(...){}}hwp.ReleaseDispatch();CoUninitialize();
 if(ownedPid){HANDLE process=OpenProcess(SYNCHRONIZE|PROCESS_TERMINATE,FALSE,ownedPid);if(process){if(WaitForSingleObject(process,3000)==WAIT_TIMEOUT)TerminateProcess(process,0);CloseHandle(process);}}
 return rc;
}
