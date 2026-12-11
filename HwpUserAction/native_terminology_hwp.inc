#include "native_terminology.h"
#include <climits>

// This adapter reads only. The caller must invalidate a session whenever the
// document may have been edited, switched, closed, or undo/redo was invoked.
// Comparing HWPML is an additional guard, not a document revision counter.
struct NativeTerminologyHwpHit {
 std::wstring source, context;
 long list=0, para=0, start=0, end=0, page=0;
 std::wstring preferred;
 size_t group=0;
 size_t contextOffset=0;
};
struct NativeTerminologyHwpSession {
 CComPtr<IUnknown> documentIdentity;
 std::wstring snapshot;
 std::vector<NativeTerminologyHwpHit> hits;
 size_t unverifiedSegments=0;
 bool valid=false;
};

namespace {
struct TermScanSegment { long list=0,para=0,pos=0; std::wstring text; };

void NativeTerminologyHwpInvalidate(NativeTerminologyHwpSession& session) {
 session.valid=false;session.documentIdentity.Release();session.snapshot.clear();
}

CComPtr<IDispatch> termProperty(IDispatch* object,const wchar_t* name) {
 if(!object)return nullptr;
 LPOLESTR prop=const_cast<LPOLESTR>(name);DISPID id=DISPID_UNKNOWN;
 if(FAILED(object->GetIDsOfNames(IID_NULL,&prop,1,LOCALE_USER_DEFAULT,&id)))return nullptr;
 DISPPARAMS args={};CComVariant value;
 if(FAILED(object->Invoke(id,IID_NULL,LOCALE_USER_DEFAULT,DISPATCH_PROPERTYGET,&args,&value,nullptr,nullptr))||value.vt!=VT_DISPATCH||!value.pdispVal)return nullptr;
 CComPtr<IDispatch> result=value.pdispVal;return result;
}

CComPtr<IUnknown> termDocumentIdentity(CHwpObject& hwp) {
 auto docs=termProperty(hwp.m_lpDispatch,L"XHwpDocuments");
 auto document=termProperty(docs,L"Active_XHwpDocument");
 CComPtr<IUnknown> identity;
 if(document)document->QueryInterface(IID_IUnknown,reinterpret_cast<void**>(&identity));
 return identity;
}

bool termSnapshot(CHwpObject& hwp,std::wstring& output) {
 COleVariant value(hwp.GetTextFile(L"HWPML2X",L""));
 if(value.vt!=VT_BSTR||!value.bstrVal)return false;
 output.assign(value.bstrVal,SysStringLen(value.bstrVal));
 // HWPML serializes the caret as document settings even though scan/navigation
 // moves it without editing the document. Ignore only this known transient
 // element; an unexpected serialization fails closed.
 const auto setting=output.find(L"<DOCSETTING>");
 const auto settingEnd=output.find(L"</DOCSETTING>",setting);
 if(setting==std::wstring::npos||settingEnd==std::wstring::npos||
    output.find(L"<DOCSETTING>",setting+1)!=std::wstring::npos)return false;
 const auto caret=output.find(L"<CARETPOS ",setting);
 if(caret==std::wstring::npos||caret>=settingEnd||
    output.find(L"<CARETPOS ",caret+1)!=std::wstring::npos)return false;
 const auto caretEnd=output.find(L"/>",caret);
 if(caretEnd==std::wstring::npos||caretEnd>=settingEnd)return false;
 output.erase(caret,caretEnd+2-caret);
 return !output.empty();
}

bool termSelect(CHwpObject& hwp,long list,long para,long start,long end,const std::wstring& expected) {
 if(start<0||end<=start||!batchRun(hwp,L"Cancel")||!hwp.SetPos(list,para,start))return false;
 BatchPosition current;hwp.GetPos(&current.list,&current.para,&current.pos);
 if(current.list!=list||current.para!=para||current.pos!=start)return false;
 if(!hwp.SelectText(para,start,para,end))return false;
 BatchPosition a,b;if(batchSelected(hwp,a,b)&&
    (a.list!=list||b.list!=list||a.para!=para||b.para!=para||a.pos!=start||b.pos!=end))return false;
 COleVariant selected(hwp.GetTextFile(L"TEXT",L"saveblock"));
 if(selected.vt!=VT_BSTR||!selected.bstrVal)return false;
 const std::wstring text(selected.bstrVal,SysStringLen(selected.bstrVal));
 if(text==expected)return true;
 // saveblock adds the generated paragraph heading when selection starts at
 // the beginning of a bulleted or numbered paragraph. It is not part of
 // GetText or the selectable range. Verify the heading through HWP itself.
 LPOLESTR name=const_cast<LPOLESTR>(L"GetHeadingString");DISPID id=DISPID_UNKNOWN;
 if(FAILED(hwp.m_lpDispatch->GetIDsOfNames(IID_NULL,&name,1,LOCALE_USER_DEFAULT,&id)))return false;
 DISPPARAMS args={};CComVariant heading;
 if(FAILED(hwp.m_lpDispatch->Invoke(id,IID_NULL,LOCALE_USER_DEFAULT,DISPATCH_METHOD,&args,&heading,nullptr,nullptr))||
    heading.vt!=VT_BSTR||!heading.bstrVal||!SysStringLen(heading.bstrVal))return false;
 return text==std::wstring(heading.bstrVal,SysStringLen(heading.bstrVal))+L" "+expected;
}

long termPage(CHwpObject& hwp) {
 long a=0,b=0,page=0,d=0,e=0,f=0;short over=0;CComBSTR control;
 if(!hwp.KeyIndicator(&a,&b,&page,&d,&e,&f,&over,&control)||page<=0)return 0;
 return page;
}

// A scan result represents only individually verified matches within readable
// scan segments; it is not proof that every type of document content was read.
bool termHwpScanOnce(CHwpObject& hwp,const std::vector<NativeTerminologyGroup>& groups,
                     NativeTerminologyHwpSession& session,std::wstring& error,bool& snapshotChanged) {
 snapshotChanged=false;
 NativeTerminologyHwpInvalidate(session);session.hits.clear();session.unverifiedSegments=0;error.clear();
 if(groups.empty()||NativeValidateTerminology(groups)!=NativeTerminologyValidation::Valid){error=L"용어집을 확인해 주세요.";return false;}
 CComPtr<IDispatch> original;bool scanning=false;
 try {
  auto identity=termDocumentIdentity(hwp);std::wstring before;
  if(!identity||!termSnapshot(hwp,before)){error=L"현재 문서를 확인할 수 없습니다.";return false;}
  original.Attach(hwp.GetPosBySet());if(!original){error=L"현재 위치를 저장하지 못했습니다.";return false;}
  COleVariant option((long)7),range((long)0x77),zero((long)0),move((long)201);
  if(!hwp.InitScan(option,range,zero,zero,zero,zero)){error=L"문서 검사를 시작하지 못했습니다.";return false;}
  scanning=true;bool complete=false;std::vector<TermScanSegment> segments;
  for(int i=0;i<200000;++i){
   CComBSTR part;long status=hwp.GetText(&part);std::wstring text=part?std::wstring(part,part.Length()):L"";
   while(!text.empty()&&(text.back()==L'\r'||text.back()==L'\n'))text.pop_back();
   if(!text.empty()){
    auto found=NativeScanTerminology(text,groups);
    if(!found.matches.empty()){
     if(!hwp.MovePos(move,zero,zero)){++session.unverifiedSegments;}
     else {BatchPosition pos;hwp.GetPos(&pos.list,&pos.para,&pos.pos);segments.push_back({pos.list,pos.para,pos.pos,std::move(text)});}
    }
   }
   if(status==0||status==1||status==101||status==102){complete=true;break;}
  }
  hwp.ReleaseScan();scanning=false;
  if(!complete){error=L"검사가 중단되어 결과를 사용할 수 없습니다.";hwp.SetPosBySet(original);return false;}
  for(const auto& segment:segments){
   // Whole-segment validation avoids assuming that text offsets equal HWP
   // positions when a control, paragraph boundary or style run intervenes.
   if(segment.pos<0||segment.text.size()>static_cast<size_t>(LONG_MAX-segment.pos)||
      !termSelect(hwp,segment.list,segment.para,segment.pos,segment.pos+(long)segment.text.size(),segment.text)){
    ++session.unverifiedSegments;continue;
   }
   auto matches=NativeScanTerminology(segment.text,groups);
   for(const auto& match:matches.matches){
    if(match.start>static_cast<size_t>(LONG_MAX-segment.pos)||match.length>static_cast<size_t>(LONG_MAX-segment.pos-(long)match.start)){++session.unverifiedSegments;continue;}
    long start=segment.pos+(long)match.start,end=start+(long)match.length;
    if(!termSelect(hwp,segment.list,segment.para,start,end,match.source)){++session.unverifiedSegments;continue;}
    session.hits.push_back({match.source,segment.text,segment.list,segment.para,start,end,termPage(hwp),match.preferred,match.group,match.start});
   }
  }
  hwp.SetPosBySet(original);std::wstring after;auto now=termDocumentIdentity(hwp);
  if(!now||now!=identity||!termSnapshot(hwp,after)){NativeTerminologyHwpInvalidate(session);session.hits.clear();error=L"\ubb38\uc11c\ub97c \ud655\uc778\ud558\uc9c0 \ubabb\ud588\uc2b5\ub2c8\ub2e4.";return false;}
  if(before!=after){snapshotChanged=true;NativeTerminologyHwpInvalidate(session);session.hits.clear();error=L"검사 중 문서가 변경되어 다시 검사해야 합니다.";return false;}
  session.documentIdentity=identity;session.snapshot=std::move(before);session.valid=true;return true;
 }catch(CException* e){e->Delete();}catch(...){}
 if(scanning){try{hwp.ReleaseScan();}catch(CException* e){e->Delete();}catch(...){}}
 if(original){try{hwp.SetPosBySet(original);}catch(CException* e){e->Delete();}catch(...){}}
 NativeTerminologyHwpInvalidate(session);session.hits.clear();error=L"문서를 검사하지 못했습니다.";return false;
}

// HWP can materialize lazy layout data during inspection. Retain strict
// snapshot comparison, discard every hit, and retry once on a fresh baseline.
bool NativeTerminologyHwpScan(CHwpObject& hwp,const std::vector<NativeTerminologyGroup>& groups,
                              NativeTerminologyHwpSession& session,std::wstring& error) {
 bool changed=false;
 auto identity=termDocumentIdentity(hwp);
 if(!identity)return false;
 if(termHwpScanOnce(hwp,groups,session,error,changed))return true;
 if(!changed||termDocumentIdentity(hwp)!=identity)return false;
 bool changedAgain=false;
 return termHwpScanOnce(hwp,groups,session,error,changedAgain);
}

bool NativeTerminologyHwpScan(CHwpObject& hwp,const NativeTerminologyGroup& group,
                              NativeTerminologyHwpSession& session,std::wstring& error) {
 return NativeTerminologyHwpScan(hwp,std::vector<NativeTerminologyGroup>{group},session,error);
}

bool NativeTerminologyHwpNavigate(CHwpObject& hwp,NativeTerminologyHwpSession& session,size_t index,std::wstring& error) {
 error.clear();
 if(!session.valid||index>=session.hits.size()){error=L"다시 검사해 주세요.";return false;}
 try{
  auto identity=termDocumentIdentity(hwp);std::wstring snapshot;
  if(!identity||identity!=session.documentIdentity||!termSnapshot(hwp,snapshot)||snapshot!=session.snapshot){
   NativeTerminologyHwpInvalidate(session);error=L"문서가 바뀌어 다시 검사해야 합니다.";return false;
  }
  const auto& hit=session.hits[index];
  if(!termSelect(hwp,hit.list,hit.para,hit.start,hit.end,hit.source)){
   NativeTerminologyHwpInvalidate(session);error=L"검색 위치를 확인하지 못해 다시 검사해야 합니다.";return false;
  }
  // The normalized snapshot excludes caret position. Retain it so every
  // subsequent navigation still checks for document edits before moving.
  if(termDocumentIdentity(hwp)!=session.documentIdentity){
   NativeTerminologyHwpInvalidate(session);error=L"문서를 확인하지 못해 다시 검색해야 합니다.";return false;
  }
  return true;
 }catch(CException* e){e->Delete();}catch(...){}
 NativeTerminologyHwpInvalidate(session);error=L"검색 위치로 이동하지 못했습니다.";return false;
}
}
