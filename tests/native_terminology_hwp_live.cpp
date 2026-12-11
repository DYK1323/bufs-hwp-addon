#include "../HwpUserAction/stdafx.h"
#include "../HwpUserAction/HwpObjects.h"
#include "../Objects/HwpObjects/CHAction.h"
#include "../Objects/HwpObjects/CHParameterSet.h"
#include "../Objects/HwpObjects/CHTableCreation.h"
#include "../Objects/HwpObjects/CDHwpAction.h"
#include "../Objects/HwpObjects/CDHwpParameterSet.h"
#include "../Objects/HwpObjects/CXHwpDocuments.h"
#include "../Objects/HwpObjects/CXHwpDocument.h"
#include <atlbase.h>
#include <tuple>
#include <vector>
#include <string>
#include <cstdio>
namespace {
struct BatchPosition { long list=0,para=0,pos=0; };
bool batchRun(CHwpObject& hwp,LPCWSTR name){CHAction a(hwp.get_HAction());return a.Run(name)!=FALSE;}
bool batchSelected(CHwpObject& hwp,BatchPosition& start,BatchPosition& end){
 LPOLESTR name=const_cast<LPOLESTR>(L"GetSelectedPos");DISPID id=DISPID_UNKNOWN;
 if(!hwp.m_lpDispatch||FAILED(hwp.m_lpDispatch->GetIDsOfNames(IID_NULL,&name,1,LOCALE_USER_DEFAULT,&id)))return false;
 BOOL result=FALSE;static BYTE params[]=VTS_PI4 VTS_PI4 VTS_PI4 VTS_PI4 VTS_PI4 VTS_PI4;
 hwp.InvokeHelper(id,DISPATCH_METHOD,VT_BOOL,&result,params,&start.list,&start.para,&start.pos,&end.list,&end.para,&end.pos);
 if(!result)return false;if(std::tie(end.list,end.para,end.pos)<std::tie(start.list,start.para,start.pos))std::swap(start,end);
 return std::tie(start.list,start.para,start.pos)!=std::tie(end.list,end.para,end.pos);
}
}
#include "../HwpUserAction/native_terminology_hwp.inc"
bool insert(CHwpObject& hwp,const wchar_t* text){CDHwpAction a(hwp.CreateAction(L"InsertText"));CDHwpParameterSet s(a.CreateSet());COleVariant v(text);return a.GetDefault(s)&& (s.SetItem(L"Text",v),a.Execute(s));}
bool bullet(CHwpObject& hwp){CDHwpAction a(hwp.CreateAction(L"ParagraphShape"));CDHwpParameterSet s(a.CreateSet());COleVariant v((short)3);return a.GetDefault(s)&&(s.SetItem(L"HeadingType",v),a.Execute(s));}
int wmain(){
 if(!AfxWinInit(GetModuleHandleW(nullptr),nullptr,GetCommandLineW(),0)||FAILED(CoInitialize(nullptr)))return 2;
 int result=1;
 try{
  CHwpObject hwp;if(!hwp.CreateDispatch(L"HWPFrame.HwpObject"))return 2;
  CXHwpDocuments docs(hwp.get_XHwpDocuments());CXHwpDocument doc(docs.Add(FALSE));doc.SetActive_XHwpDocument();
  do {
   if(!insert(hwp,L"강좌 개선사항(CQI)")||!bullet(hwp)||!batchRun(hwp,L"BreakPara")||!insert(hwp,L"강의자기평가(CQI)")||!batchRun(hwp,L"BreakPara")||!insert(hwp,L"CQI")||!batchRun(hwp,L"BreakPara")||!insert(hwp,L"alpha 용어 middle 용어 omega")||!batchRun(hwp,L"BreakPara"))break;
   CHAction action(hwp.get_HAction());CHParameterSet params(hwp.get_HParameterSet());CHTableCreation table(params.get_HTableCreation());CDHwpParameterSet set(table.get_HSet());
   if(!action.GetDefault(L"TableCreate",set))break;table.put_Rows(1);table.put_Cols(2);
   if(!action.Execute(L"TableCreate",set)||!insert(hwp,L"beta 용어 gamma")||!batchRun(hwp,L"TableRightCell")||!insert(hwp,L"second 용어 ending"))break;
   std::wstring snapshotA,snapshotB;
   if(!termSnapshot(hwp,snapshotA)||!hwp.SetPos(0,0,0)||!termSnapshot(hwp,snapshotB)||snapshotA!=snapshotB){wprintf(L"caret normalization failed\n");break;}
   NativeTerminologyHwpSession allGroups;std::wstring error;
   std::vector<NativeTerminologyGroup> groups={{L"\ud55c\uae00\uad8c\uc7a5",{L"\uc6a9\uc5b4"}},{L"\uad50\uacfc\ubaa9 CQI",{L"\uac15\uc88c \uac1c\uc120\uc0ac\ud56d(CQI)",L"\uac15\uc758\uc790\uae30\ud3c9\uac00(CQI)",L"CQI"}}};
   bool multi=NativeTerminologyHwpScan(hwp,groups,allGroups,error);
   wprintf(L"multi_scan=%d hits=%zu error=%ls\n",multi,allGroups.hits.size(),error.c_str());
   if(!multi||allGroups.hits.size()!=7)break;
   size_t firstGroup=0,secondGroup=0;
   for(const auto& hit:allGroups.hits){if(hit.group==0&&hit.preferred==L"\ud55c\uae00\uad8c\uc7a5")++firstGroup;else if(hit.group==1&&hit.preferred==L"\uad50\uacfc\ubaa9 CQI")++secondGroup;}
   if(firstGroup!=4||secondGroup!=3)break;
   NativeTerminologyHwpSession session;
   bool ok=NativeTerminologyHwpScan(hwp,NativeTerminologyGroup{L"권장",{L"용어"}},session,error);
   wprintf(L"scan=%d hits=%zu unverified=%zu error=%ls\n",ok,session.hits.size(),session.unverifiedSegments,error.c_str());
   if(!ok||session.hits.size()!=4||session.unverifiedSegments!=0)break;
   bool all=true;for(size_t i=0;i<session.hits.size();++i){auto hit=session.hits[i];bool nav=NativeTerminologyHwpNavigate(hwp,session,i,error);wprintf(L"hit=%zu list=%ld page=%ld start=%ld nav=%d\n",i,hit.list,hit.page,hit.start,nav);if(!nav||hit.page<=0){all=false;break;}}
   if(!all||!batchRun(hwp,L"Cancel")||!insert(hwp,L"changed"))break;
   bool staleRejected=!NativeTerminologyHwpNavigate(hwp,session,0,error)&&!session.valid;
   wprintf(L"changed_document_rejected=%d\n",staleRejected);if(!staleRejected)break;
   NativeTerminologyHwpSession cqi;ok=NativeTerminologyHwpScan(hwp,NativeTerminologyGroup{L"교과목 CQI",{L"강좌 개선사항(CQI)",L"강의자기평가(CQI)",L"CQI"}},cqi,error);
   wprintf(L"cqi_scan=%d hits=%zu unverified=%zu error=%ls\n",ok,cqi.hits.size(),cqi.unverifiedSegments,error.c_str());
   if(ok && cqi.hits.size()==3 && cqi.unverifiedSegments==0 && cqi.hits[0].source==L"강좌 개선사항(CQI)" && cqi.hits[1].source==L"강의자기평가(CQI)" && cqi.hits[2].source==L"CQI") { bool moves=true;for(size_t i=0;i<cqi.hits.size();++i){bool moved=NativeTerminologyHwpNavigate(hwp,cqi,i,error);wprintf(L"cqi_move=%zu ok=%d\n",i,moved);moves &= moved;}if(moves)result=0; }
  }while(false);
  doc.Close(FALSE);
 }catch(CException* e){e->Delete();}catch(...){}
 CoUninitialize();return result;
}
