#include "native_report.h"
#include "../Objects/HwpObjects/CHSecDef.h"
#include "../Objects/HwpObjects/CHPageDef.h"
#include <sstream>

namespace {
std::wstring reportTrim(std::wstring s){while(!s.empty()&&iswspace(s.front()))s.erase(s.begin());while(!s.empty()&&iswspace(s.back()))s.pop_back();return s;}
bool reportFields(const std::wstring& text,std::map<std::wstring,std::wstring>& fields){
 std::wistringstream input(text);std::wstring line;bool title=false;
 while(std::getline(input,line)){
  line=reportTrim(line);if(line.empty())continue;size_t colon=line.find_first_of(L":：");if(colon==std::wstring::npos)return false;
  auto key=reportTrim(line.substr(0,colon)),value=reportTrim(line.substr(colon+1));if(value.empty()&&key!=L"날짜")return false;
  if(key==L"제목"||key==L"문서제목"){fields[L"{{제목}}"] = value;fields[L"{{문서제목}}"] = value;title=true;}
  else if(key==L"부서"||key==L"부서명"){fields[L"{{부서}}"] = value;fields[L"{{부서명}}"] = value;}
  else if(key==L"날짜"){
   SYSTEMTIME now;GetLocalTime(&now);value=ReportDate(value,now);
   fields[L"{{날짜}}"] = value;
  }
  else return false;
 }
 if(title&&!fields.count(L"{{날짜}}")){SYSTEMTIME now;GetLocalTime(&now);fields[L"{{날짜}}"] = ReportDate(L"",now);}
 return title;
}
bool reportMargins(CHwpObject& hwp,const ReportMargins& m){
 CHAction action(hwp.get_HAction());CHParameterSet params(hwp.get_HParameterSet());CHSecDef sec(params.get_HSecDef());CDHwpParameterSet set(sec.get_HSet());
 if(!action.GetDefault(L"PageMarginSetup",set))return false;
 CHPageDef page(sec.get_PageDef());page.put_LeftMargin(m.left);page.put_RightMargin(m.right);page.put_TopMargin(m.top);page.put_BottomMargin(m.bottom);page.put_HeaderLen(m.header);page.put_FooterLen(m.footer);page.put_GutterLen(m.gutter);
 try{CDHwpParameterSet pageSet(page.get_HSet());COleVariant v((long)3);pageSet.SetItem(L"ApplyTo",v);v=(long)8;pageSet.SetItem(L"ApplyClass",v);}catch(CException* e){e->Delete();}
 sec.put_PageDef(page.m_lpDispatch);if(!action.Execute(L"PageMarginSetup",set))return false;
 if(!action.GetDefault(L"PageSetup",set))return false;CHPageDef check(sec.get_PageDef());
 return check.get_LeftMargin()==m.left&&check.get_RightMargin()==m.right&&check.get_TopMargin()==m.top&&check.get_BottomMargin()==m.bottom&&check.get_HeaderLen()==m.header&&check.get_FooterLen()==m.footer&&check.get_GutterLen()==m.gutter;
}
}
BOOL OnReportTitle(CHwpObject& hwp){
 try{
  if(!InitializeNativeReportTitleTemplate())throw std::runtime_error("template initialization");
  std::wstring source=NativeConfigFolder()+L"\\templates\\builtin\\보고서_제목.hwpx";
  std::map<std::wstring,std::wstring> fields;COleVariant original;bool selected=hwp.get_SelectionMode()!=0;
  if(selected){COleVariant text(hwp.GetTextFile(L"TEXT",L"saveblock"));if(text.vt!=VT_BSTR||!text.bstrVal||!reportFields(std::wstring(text.bstrVal),fields)){MessageBoxW(nullptr,L"선택한 내용에 제목: 내용을 입력해 주세요. 부서와 날짜도 함께 입력할 수 있습니다.",L"보고서 제목",MB_OK|MB_ICONWARNING);return FALSE;}original=hwp.GetTextFile(L"HWPML2X",L"saveblock");if(original.vt!=VT_BSTR||!original.bstrVal)throw std::runtime_error("selection backup");}
  BoxFiles files;if(!files.create())throw std::runtime_error("temporary file");ReportMargins margins;std::wstring reason;
  if(!titlezip::buildReport(source,files.filled,fields,margins,reason)){MessageBoxW(nullptr,(L"보고서 양식을 준비하지 못했습니다. "+reason).c_str(),L"보고서 제목",MB_OK|MB_ICONWARNING);return FALSE;}
  if(selected&&!batchRun(hwp,L"Delete"))throw std::runtime_error("delete selection");
  bool inserted=false;try{inserted=boxInsert(hwp,files.filled);}catch(CException* e){e->Delete();}catch(...){}
  if(!inserted){bool restored=!selected;if(selected)try{restored=hwp.SetTextFile(original,L"HWPML2X",L"insertfile")!=FALSE;}catch(CException* e){e->Delete();}catch(...){}MessageBoxW(nullptr,restored?L"양식을 삽입하지 못했습니다. 원문을 확인해 주세요.":L"양식 삽입과 원문 복원에 실패했습니다. 한글에서 실행 취소해 주세요.",L"보고서 제목",MB_OK|MB_ICONWARNING);return FALSE;}
  if(!reportMargins(hwp,margins)){MessageBoxW(nullptr,L"양식을 삽입했지만 쪽 여백 적용을 확인하지 못했습니다. 쪽 편집 용지를 확인해 주세요.",L"보고서 제목",MB_OK|MB_ICONWARNING);return FALSE;}
  return TRUE;
 }catch(CException* e){e->Delete();}catch(...){}
 MessageBoxW(nullptr,L"보고서 제목 양식을 처리하지 못했습니다. 문서를 확인하고 필요하면 실행 취소해 주세요.",L"보고서 제목",MB_OK|MB_ICONWARNING);return FALSE;
}
