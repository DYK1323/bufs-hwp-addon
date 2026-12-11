#include "../HwpUserAction/stdafx.h"
#include <cstdio>
int WINAPI RegulationTestMessageBox(HWND,LPCWSTR message,LPCWSTR,UINT){fwprintf(stderr,L"%ls\n",message);return IDOK;}
#define MessageBoxW RegulationTestMessageBox
#include "../HwpUserAction/UserActions.cpp"
#undef MessageBoxW

int wmain(int argc,wchar_t** argv){
 if(argc!=2 || !AfxWinInit(GetModuleHandleW(nullptr),nullptr,GetCommandLineW(),0) || FAILED(CoInitialize(nullptr)))return 1;
 CHwpObject hwp;int result=1;
 try{
  if(!hwp.CreateDispatch(L"HWPFrame.HwpObject"))throw std::runtime_error("create");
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
  result=0;
 }catch(CException* e){e->Delete();}catch(const std::exception& e){fprintf(stderr,"%s\n",e.what());}
 try{if(hwp.m_lpDispatch)hwp.Quit();}catch(CException* e){e->Delete();}catch(...){}
 CoUninitialize();return result;
}
