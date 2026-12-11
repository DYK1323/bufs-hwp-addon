#include "native_terminology_store.h"
#include "native_terminology_hwp.inc"
#include "native_terminology_ui.inc"

namespace {
struct TerminologyActionContext {
 CComPtr<IDispatch> dispatch;
 NativeTerminologyHwpSession session;
};

bool terminologyLoad(void*, std::vector<NativeTerminologyGroup>& groups, std::wstring& error) {
 return NativeTerminologyStoreLoad(NativeTerminologyStoreDefaultPath(), groups, error);
}
bool terminologySave(void* context, const std::vector<NativeTerminologyGroup>& groups, std::wstring& error) {
 NativeTerminologyHwpInvalidate(static_cast<TerminologyActionContext*>(context)->session);
 return NativeTerminologyStoreSave(NativeTerminologyStoreDefaultPath(), groups, error);
}
bool terminologySearch(void* context, const std::vector<NativeTerminologyGroup>& groups,
                       std::vector<NativeTerminologyUiResult>& results, std::wstring& message) {
 auto& state=*static_cast<TerminologyActionContext*>(context);
 CHwpObject hwp; state.dispatch.p->AddRef(); hwp.AttachDispatch(state.dispatch,TRUE);
 if(!NativeTerminologyHwpScan(hwp,groups,state.session,message)) return false;
 results.clear();
 for(size_t i=0;i<state.session.hits.size();++i) {
  const auto& hit=state.session.hits[i];
  results.push_back({hit.source,hit.context,hit.page,i,hit.preferred,hit.contextOffset});
 }
 message=L"검증된 결과 "+std::to_wstring(results.size())+L"건. 일부 개체와 영역은 검색되지 않을 수 있습니다.";
 if(state.session.unverifiedSegments) message+=L" 위치를 확인하지 못한 항목: "+std::to_wstring(state.session.unverifiedSegments)+L"건.";
 return true;
}
bool terminologyMove(void* context,size_t index,std::wstring& error) {
 auto& state=*static_cast<TerminologyActionContext*>(context);
 CHwpObject hwp; state.dispatch.p->AddRef(); hwp.AttachDispatch(state.dispatch,TRUE);
 return NativeTerminologyHwpNavigate(hwp,state.session,index,error);
}
void terminologyInvalidate(void* context) {
 NativeTerminologyHwpInvalidate(static_cast<TerminologyActionContext*>(context)->session);
}
void terminologyDestroy(void* context) { delete static_cast<TerminologyActionContext*>(context); }
}

BOOL OnTerminology(CHwpObject& hwp) {
 HWND owner=GetForegroundWindow(); DWORD pid=0;
 DWORD thread=owner?GetWindowThreadProcessId(owner,&pid):0;
 if(!hwp.m_lpDispatch||!owner||pid!=GetCurrentProcessId()||thread!=GetCurrentThreadId()) {
  MessageBoxW(nullptr,L"한글 창을 활성화한 뒤 다시 실행해 주세요.",L"용어통일 도우미",MB_OK|MB_ICONWARNING);
  return FALSE;
 }
 owner=GetAncestor(owner,GA_ROOT);
 auto* state=new TerminologyActionContext;state->dispatch=hwp.m_lpDispatch;
 NativeTerminologyUiCallbacks callbacks;
 callbacks.context=state;callbacks.load=terminologyLoad;callbacks.save=terminologySave;
 callbacks.search=terminologySearch;callbacks.move=terminologyMove;
 callbacks.invalidate=terminologyInvalidate;callbacks.destroy=terminologyDestroy;
 if(!ShowNativeTerminologyUi(owner,callbacks)) {
  MessageBoxW(owner,L"용어통일 도우미 창을 열지 못했습니다.",L"용어통일 도우미",MB_OK|MB_ICONWARNING);
  return FALSE;
 }
 return TRUE;
}
