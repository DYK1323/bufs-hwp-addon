#include "stdafx.h"
#include "native_tables.h"
#include "native_markdown_cell.h"
#include "native_html_merge_validation.h"
#include "../Objects/HwpObjects/CDHwpAction.h"
#include "../Objects/HwpObjects/CDHwpParameterSet.h"
#include "../Objects/HwpObjects/CHAction.h"
#include <functional>
#include <regex>
#include <sstream>
#include <cmath>
#include <cstdio>
#include "../Objects/HwpObjects/CDHwpCtrlCode.h"
#include "../Objects/HwpObjects/CHCellBorderFill.h"
#include "../Objects/HwpObjects/CHBorderFill.h"
#include "../Objects/HwpObjects/CHDrawFillAttr.h"
#include "../Objects/HwpObjects/CHParameterSet.h"
#include "../Objects/HwpObjects/CHTableCreation.h"
#include "../Objects/HwpObjects/CHStyle.h"
#include "../Objects/HwpObjects/CHSecDef.h"
#include "../Objects/HwpObjects/CHPageDef.h"
#include "../Objects/HwpObjects/CHShapeObject.h"
#include "../Objects/HwpObjects/CHCaption.h"
#include "../Objects/HwpObjects/CHFieldCtrl.h"
#include <atlbase.h>
#include <msxml6.h>
#include <map>
#include <set>

namespace {
bool testMode=false;
std::wstring lastError;
long Unit(double mm) { return static_cast<long>(std::lround(mm * 7200.0 / 25.4)); }
void Put(CDHwpParameterSet& set, LPCWSTR key, long value) { COleVariant v(value); COleVariant current(set.Item(key)); if(current.vt!=VT_EMPTY&&current.vt!=VT_NULL&&current.vt!=VT_DISPATCH)v.ChangeType(current.vt); set.SetItem(key, v); }
void Text(CDHwpParameterSet& set, LPCWSTR key, const std::wstring& value) { COleVariant v(value.c_str()); set.SetItem(key, v); }
CDHwpParameterSet Child(CDHwpParameterSet& set, LPCWSTR key) {
 COleVariant v(set.Item(key)); if(v.vt!=VT_DISPATCH || !v.pdispVal) AfxThrowUserException();
 v.pdispVal->AddRef(); return CDHwpParameterSet(v.pdispVal);
}
bool Action(CHwpObject& hwp, LPCWSTR name, const std::function<void(CDHwpParameterSet&)>& configure) {
 CDHwpAction action(hwp.CreateAction(name)); if(!action.m_lpDispatch) return false;
 CDHwpParameterSet set(action.CreateSet()); if(!set.m_lpDispatch) return false;
 action.GetDefault(set); configure(set); return action.Execute(set)!=FALSE;
}
bool Run(CHwpObject& hwp,LPCWSTR name) { CDHwpAction a(hwp.CreateAction(name)); return a.m_lpDispatch && a.Run()!=0; }
bool SelectedHeaderIsSet(CHwpObject& hwp) {
 try {
  CDHwpParameterSet shape(hwp.get_CellShape());
  if(!shape.m_lpDispatch)return false;
  auto cell=Child(shape,L"Cell");COleVariant header(cell.Item(L"Header"));
  header.ChangeType(VT_I4);return header.lVal!=0;
 } catch(CException* e){e->Delete();return false;}
}
bool SetSelectedHeader(CHwpObject& hwp) {
 try {
  CDHwpParameterSet shape(hwp.get_CellShape());
  if(shape.m_lpDispatch){
   auto cell=Child(shape,L"Cell");Put(cell,L"Header",1);
   COleVariant cellValue;cellValue.vt=VT_DISPATCH;cellValue.pdispVal=cell.m_lpDispatch;cellValue.pdispVal->AddRef();shape.SetItem(L"Cell",cellValue);
   try {Put(shape,L"RepeatHeader",1);} catch(CException* e){e->Delete();}
   hwp.put_CellShape(shape.m_lpDispatch);
   if(SelectedHeaderIsSet(hwp))return true;
  }
 } catch(CException* e){e->Delete();}
 try {
  bool applied=Action(hwp,L"TablePropertyDialog",[&](CDHwpParameterSet& s){
   Put(s,L"ShapeType",3);Put(s,L"ShapeCellSize",0);auto cell=Child(s,L"ShapeTableCell");Put(cell,L"Header",1);
  });
  return applied && SelectedHeaderIsSet(hwp);
 } catch(CException* e){e->Delete();return false;}
}
void MoveToEdge(CHwpObject& hwp,LPCWSTR command);
bool SelectAll(CHwpObject& hwp, size_t rows=0, size_t cols=0) {
 // Start at the top-left cell: Markdown insertion leaves the cursor in the
 // last cell, from which the row/column commands can select only one column.
 if(hwp.get_SelectionMode()!=0)Run(hwp,L"Cancel");
 MoveToEdge(hwp,L"TableUpperCell");
 MoveToEdge(hwp,L"TableLeftCell");
 if(rows && cols){
  if(!Run(hwp,L"TableCellBlock") || !Run(hwp,L"TableCellBlockExtend"))return false;
  for(size_t i=1;i<rows;++i)if(!Run(hwp,L"TableLowerCell"))return false;
  for(size_t i=1;i<cols;++i)if(!Run(hwp,L"TableRightCell"))return false;
  return true;
 }
 return Run(hwp,L"TableCellBlock") && Run(hwp,L"TableCellBlockRow")
     && Run(hwp,L"TableCellBlockCol") && Run(hwp,L"TableCellBlockExtend");
}
void MoveToEdge(CHwpObject& hwp,LPCWSTR command) {
 for(int i=0;i<1000;++i){long l,p,c,l2,p2,c2;hwp.GetPos(&l,&p,&c);if(!Run(hwp,command))break;hwp.GetPos(&l2,&p2,&c2);if(l==l2&&p==p2&&c==c2)break;}
}
std::wstring Trim(std::wstring x) { size_t a=x.find_first_not_of(L" \t\r\n"), b=x.find_last_not_of(L" \t\r\n"); return a==std::wstring::npos?L"":x.substr(a,b-a+1); }
std::vector<std::wstring> Cells(std::wstring line) {
 line=Trim(line); if(!line.empty()&&line.front()==L'|')line.erase(0,1); if(!line.empty()&&line.back()==L'|')line.pop_back();
 std::vector<std::wstring> result; std::wstring cell; bool escape=false;
 for(wchar_t c:line) { if(escape) { if(c!=L'|')cell+=L'\\';cell+=c;escape=false; } else if(c==L'\\')escape=true; else if(c==L'|'){result.push_back(Trim(cell));cell.clear();}else cell+=c; }
 if(escape)cell+=L'\\';result.push_back(Trim(cell));return result;
}
std::vector<std::vector<std::wstring>> Parse(const std::wstring& text) {
 std::wistringstream stream(text);std::wstring line;std::vector<std::vector<std::wstring>> rows;
 while(std::getline(stream,line)) {line=Trim(line);if(line.empty()||line.find(L"```")==0)continue; if(line.find(L'|')==std::wstring::npos)return {};rows.push_back(Cells(line));}
 if(rows.size()<2)return {};size_t n=rows[0].size();if(n<1||rows[1].size()!=n)return {};
 for(auto cell:rows[1]){cell=Trim(cell);if(!cell.empty()&&cell.front()==L':')cell.erase(0,1);if(!cell.empty()&&cell.back()==L':')cell.pop_back();if(cell.size()<3||cell.find_first_not_of(L'-')!=std::wstring::npos)return {};}
 rows.erase(rows.begin()+1);for(auto& row:rows)if(row.size()!=n)return {};
 for(auto& row:rows)for(auto& cell:row)cell=NormalizeNativeMarkdownCell(cell);
 return rows;
}
bool Insert(CHwpObject& hwp,const std::wstring& text){return Action(hwp,L"InsertText",[&](CDHwpParameterSet& s){Text(s,L"Text",text);});}
bool Style(CHwpObject& hwp,const std::wstring& name,const std::wstring& xml) {
 if(name.empty()||name==L"(적용 안 함)")return true;
 std::wregex tag(L"<STYLE\\s[^>]*>",std::regex::icase);std::wregex attrs(L"([A-Za-z]+)=\"([^\"]*)\"");
 for(std::wsregex_iterator it(xml.begin(),xml.end(),tag),end;it!=end;++it){
  std::wstring t=it->str(),n;int id=-1;
  for(std::wsregex_iterator a(t.begin(),t.end(),attrs);a!=end;++a){auto key=(*a)[1].str();if(key==L"Name")n=(*a)[2].str();if(key==L"Id")id=_wtoi((*a)[2].str().c_str());}
  if(n==name&&id>=0){
   CHAction actions(hwp.get_HAction());CHParameterSet parameters(hwp.get_HParameterSet());
   CHStyle style(parameters.get_HStyle());CDHwpParameterSet set(style.get_HSet());
   if(!actions.GetDefault(L"StyleEx",set))return false;
   style.put_Apply(id);
   return actions.Execute(L"StyleEx",set)!=FALSE;
  }
 }
 return false;
}
std::wstring DocumentXml(CHwpObject& hwp) {COleVariant v(hwp.GetTextFile(L"HWPML2X",L""));return v.vt==VT_BSTR&&v.bstrVal?std::wstring(v.bstrVal):L"";}
void Warn(LPCWSTR message);
bool FitSelectedTableWidth(CHwpObject& hwp,long target) {
 if(target<=0)return false;
 COleVariant original(hwp.GetTextFile(L"HWPML2X",L"saveblock"));
 if(original.vt!=VT_BSTR||!original.bstrVal)return false;
 std::wstring xml(original.bstrVal);
 size_t tableStart=xml.find(L"<TABLE "),tableEnd=xml.find(L"</TABLE>",tableStart);
 if(tableStart==std::wstring::npos||tableEnd==std::wstring::npos)return false;
 if(xml.find(L"<TABLE ",tableStart+7)<tableEnd)return false; // Do not alter nested tables.
 size_t rowStart=xml.find(L"<ROW",tableStart),rowEnd=xml.find(L"</ROW>",rowStart);
 if(rowStart==std::wstring::npos||rowEnd==std::wstring::npos||rowEnd>tableEnd)return false;
 std::wregex cellTag(L"<CELL\\s[^>]*>",std::regex::icase), widthAttr(L"\\bWidth=\"([0-9]+)\"",std::regex::icase);
 std::wstring firstRow=xml.substr(rowStart,rowEnd-rowStart);long long current=0;
 for(std::wsregex_iterator it(firstRow.begin(),firstRow.end(),cellTag),end;it!=end;++it){
  std::wsmatch match;std::wstring tag=it->str();if(std::regex_search(tag,match,widthAttr))current+=_wtoi64(match[1].str().c_str());
 }
 if(current<=0)return false;
 std::wstring table=xml.substr(tableStart,tableEnd+8-tableStart), updated;
 size_t pos=0;
 for(std::wsregex_iterator it(table.begin(),table.end(),cellTag),end;it!=end;++it){
  size_t start=it->position();updated.append(table,pos,start-pos);std::wstring tag=it->str();std::wsmatch match;
  if(std::regex_search(tag,match,widthAttr)){long long value=_wtoi64(match[1].str().c_str());long long scaled=(long long)std::llround((double)value*target/current);tag.replace(match.position(1),match.length(1),std::to_wstring(scaled>0?scaled:1));}
  updated+=tag;pos=start+it->length();
 }
 updated.append(table,pos,std::wstring::npos);
 size_t sizeStart=updated.find(L"<SIZE "),sizeEnd=updated.find(L">",sizeStart);
 if(sizeStart!=std::wstring::npos&&sizeEnd!=std::wstring::npos){std::wstring sizeTag=updated.substr(sizeStart,sizeEnd-sizeStart+1);std::wsmatch match;if(std::regex_search(sizeTag,match,widthAttr)){sizeTag.replace(match.position(1),match.length(1),std::to_wstring(target));updated.replace(sizeStart,sizeEnd-sizeStart+1,sizeTag);}}
 xml.replace(tableStart,tableEnd+8-tableStart,updated);
 LPDISPATCH ctrl=hwp.get_CurSelectedCtrl();if(!ctrl)return false;
 bool deleted=hwp.DeleteCtrl(ctrl)!=FALSE;ctrl->Release();if(!deleted)return false;
 COleVariant replacement(xml.c_str());
 if(hwp.SetTextFile(replacement,L"HWPML2X",L"insertfile"))return true;
 if(!hwp.SetTextFile(original,L"HWPML2X",L"insertfile"))Warn(L"표 너비 적용과 원본 복구에 실패했습니다. 한글 실행 취소로 복원하세요.");
 return false;
}
void Warn(LPCWSTR message){lastError=message;if(!testMode)MessageBoxW(GetForegroundWindow(),message,L"BUFS",MB_OK|MB_ICONWARNING);}
int LineIndex(const std::wstring& key){if(key==L"thick")return 1;if(key==L"double")return 2;if(key==L"dotted")return 3;if(key==L"none")return 4;return 0;}
void SetLine(CHwpObject& hwp,CHCellBorderFill& b,int edge,const NativeLine& line,COLORREF overrideColor=CLR_INVALID){
 unsigned short type=0;
 if(line.type!=L"none"){const wchar_t* value=line.type==L"dot"?L"Dot":line.type==L"double"?L"DoubleSlim":L"Solid";type=(unsigned short)hwp.HwpLineType(value);}
 unsigned short width=(unsigned short)hwp.HwpLineWidth(line.width.c_str());
 COLORREF color=overrideColor==CLR_INVALID?line.color:overrideColor;
 switch(edge){
 case 0:b.put_BorderTypeTop(type);b.put_BorderWidthTop(width);b.put_BorderColorTop(color);break;
 case 1:b.put_BorderTypeBottom(type);b.put_BorderWidthBottom(width);b.put_BorderColorBottom(color);break;
 case 2:b.put_BorderTypeLeft(type);b.put_BorderWidthLeft(width);b.put_BorderCorlorLeft(color);break;
 case 3:b.put_BorderTypeRight(type);b.put_BorderWidthRight(width);b.put_BorderColorRight(color);break;
 case 4:b.put_TypeHorz(type);b.put_WidthHorz(width);b.put_ColorHorz(color);break;
 case 5:b.put_TypeVert(type);b.put_WidthVert(width);b.put_ColorVert(color);break;
 }
}
bool ApplyTitleFill(CHwpObject& hwp,const NativePreset& preset) {
 try {
  CHAction actions(hwp.get_HAction());
  CHParameterSet parameters(hwp.get_HParameterSet());
  CHCellBorderFill borders(parameters.get_HCellBorderFill());
  CDHwpParameterSet set(borders.get_HSet());
  if(!actions.GetDefault(L"CellBorderFill",set))return false;
  CHDrawFillAttr fill(borders.get_FillAttr());
  if(!fill.m_lpDispatch)return false;
  const bool hasFill=preset.titleFill!=CLR_INVALID||preset.titlePattern!=-1;
  fill.put_type(hasFill?1:0);
  fill.put_WindowsBrush(hasFill?1:0);
  if(!hasFill){
   fill.put_GradationBrush(0);
   fill.put_ImageBrush(0);
  }
  fill.put_WinBrushFaceStyle(preset.titlePattern);
  fill.put_WinBrushFaceColor(preset.titleFill);
  fill.put_WinBrushHatchColor(preset.titlePattern==-1?preset.titleFill:preset.titlePatternColor);
  return actions.Execute(L"CellBorderFill",set)!=FALSE;
 } catch(CException* e){e->Delete();return false;}
}
}
void SetNativeTableTestMode(bool enabled){testMode=enabled;lastError.clear();}
std::wstring NativeTableLastError(){return lastError;}

static BOOL ApplyNativeTableImpl(CHwpObject& hwp,const NativePreset& p,size_t rows,size_t cols,NativeTableCellsCallback callback=nullptr,void* context=nullptr) {
 try {
  std::wstring xml=DocumentXml(hwp);
  if(!SelectAll(hwp,rows,cols)){Warn(L"표 전체 셀을 선택하지 못했습니다. 표 안에 커서를 두고 실행하세요.");return FALSE;}
  bool ok=true;
  std::wstring failures;
  auto record=[&](bool result,const wchar_t* label){if(!result){if(!failures.empty())failures+=L", ";failures+=label;ok=false;}};
  if(p.applyContentStyle)record(Style(hwp,p.paragraphStyle,xml),L"본문 문단 스타일");
  if(callback){
   if(!SelectAll(hwp,rows,cols)||!callback(hwp,context)){Warn(L"표 셀의 식별자 처리를 완료하지 못했습니다. 표 내용을 확인해 주세요.");return FALSE;}
  }
  ok=Action(hwp,L"TablePropertyDialog",[&](CDHwpParameterSet&s){
   Put(s,L"ShapeType",3);Put(s,L"ShapeCellSize",0);
   Put(s,L"CellMarginLeft",Unit(p.cellLeft));Put(s,L"CellMarginRight",Unit(p.cellRight));Put(s,L"CellMarginTop",Unit(p.cellTop));Put(s,L"CellMarginBottom",Unit(p.cellBottom));
   auto cell=Child(s,L"ShapeTableCell");Put(cell,L"HasMargin",1);Put(cell,L"MarginLeft",Unit(p.cellLeft));Put(cell,L"MarginRight",Unit(p.cellRight));Put(cell,L"MarginTop",Unit(p.cellTop));Put(cell,L"MarginBottom",Unit(p.cellBottom));
  })&&ok;
  // Style and margin actions can change the selection. The editor selects
  // the entire table again immediately before applying its border preset.
  if(!SelectAll(hwp,rows,cols)){Warn(L"표 테두리를 적용할 전체 셀을 선택하지 못했습니다.");return FALSE;}
  { CHAction actions(hwp.get_HAction());CHParameterSet parameters(hwp.get_HParameterSet());CHCellBorderFill borders(parameters.get_HCellBorderFill());CDHwpParameterSet borderSet(borders.get_HSet());actions.GetDefault(L"CellBorderFill",borderSet);
    bool all=p.tableStyle==L"thin_all"||p.tableStyle==L"thick_outer";
    bool thick=p.tableStyle==L"thick_outer"||p.tableStyle==L"thick_top_bottom"||p.tableStyle==L"thick_top_bottom_header_double";
    for(int i=0;i<6;++i){int index=(p.tableStyle==L"none")?4:((i==0||i==1||((i==2||i==3)&&all))&&thick)?1:((i==2||i==3)&&!all)?4:0;SetLine(hwp,borders,i,p.lines[index]);}
    bool applied=actions.Execute(L"CellZoneBorderFill",borderSet)!=FALSE;
    if(!applied)applied=actions.Execute(L"CellZoneBorder",borderSet)!=FALSE;
    if(!applied)applied=actions.Execute(L"CellBorderFill",borderSet)!=FALSE;
    if(!applied)applied=actions.Execute(L"CellBorder",borderSet)!=FALSE;
    record(applied,L"표 기본 테두리");
  }
  Run(hwp,L"Cancel");
  // Move to the first cell without leaving the current table.
  MoveToEdge(hwp,L"TableUpperCell");
  MoveToEdge(hwp,L"TableLeftCell");
  if(Run(hwp,L"TableCellBlock")&&Run(hwp,L"TableCellBlockRow")) {
   record(Style(hwp,p.titleParagraphStyle,xml),L"제목 문단 스타일");
   record(Style(hwp,p.titleCharacterStyle,xml),L"제목 글자 스타일");
   { CHAction actions(hwp.get_HAction());CHParameterSet parameters(hwp.get_HParameterSet());CHCellBorderFill borders(parameters.get_HCellBorderFill());CDHwpParameterSet borderSet(borders.get_HSet());actions.GetDefault(L"CellBorderFill",borderSet);
     for(int i=0;i<6;++i)SetLine(hwp,borders,i,p.lines[LineIndex(p.titleBorders[i])],p.titleBorderColors[i]);
     ok=actions.Execute(L"CellBorderFill",borderSet)&&ok;
   }
   record(ApplyTitleFill(hwp,p),L"제목 셀 배경");
   ok=Action(hwp,L"CharShape",[&](CDHwpParameterSet&s){Put(s,L"TextColor",p.titleText);})&&ok;
   // Fill and character actions can reset the selected cells or their border
   // parameters. Apply the header double line last, to the whole first row.
   if(p.tableStyle==L"thin_top_bottom_header_double"||p.tableStyle==L"thick_top_bottom_header_double"){
    Run(hwp,L"Cancel");MoveToEdge(hwp,L"TableUpperCell");MoveToEdge(hwp,L"TableLeftCell");
    bool selected=Run(hwp,L"TableCellBlock")&&Run(hwp,L"TableCellBlockRow");
    bool applied=false;
    if(selected && p.lines[2].type==L"double"){
     CHAction actions(hwp.get_HAction());CHParameterSet parameters(hwp.get_HParameterSet());CHCellBorderFill borders(parameters.get_HCellBorderFill());CDHwpParameterSet borderSet(borders.get_HSet());actions.GetDefault(L"CellBorderFill",borderSet);
     SetLine(hwp,borders,1,p.lines[2]);
     // SelCellsBorderFill has the HBorderFill interface, not HCellBorderFill.
     // Some Hancom versions do not expose it; the outer set remains usable.
     try {
      LPDISPATCH sub=borders.get_SelCellsBorderFill();
      if(sub){CHBorderFill selectedBorders(sub);
       selectedBorders.put_BorderTypeBottom((unsigned short)hwp.HwpLineType(L"DoubleSlim"));
       selectedBorders.put_BorderWidthBottom((unsigned short)hwp.HwpLineWidth(p.lines[2].width.c_str()));
       selectedBorders.put_BorderColorBottom(p.lines[2].color);
      }
     } catch(CException* e){e->Delete();}
     for(const wchar_t* actionName:{L"CellZoneBorderFill",L"CellZoneBorder",L"CellBorderFill",L"CellBorder"}){
      try {if(actions.Execute(actionName,borderSet)){applied=true;break;}}
      catch(CException* e){e->Delete();}
     }
    }
    record(applied,L"제목행 아래 이중선 (선 프리셋의 이중선 종류 확인)");
   }
  }else ok=false;
  Run(hwp,L"Cancel");
  // Outside margins apply through the official table property action.
  if(!Run(hwp,L"SelectCtrlReverse") || !hwp.get_CurSelectedCtrl()){Warn(L"표 개체를 선택하지 못해 표 바깥 여백과 너비 적용을 중단했습니다.");return FALSE;}
  { CDHwpCtrlCode selected(hwp.get_CurSelectedCtrl());if(selected.get_CtrlID()!=L"tbl"){Warn(L"선택한 개체가 표가 아니어서 중단했습니다.");return FALSE;} }
  ok=Action(hwp,L"TablePropertyDialog",[&](CDHwpParameterSet&s){Put(s,L"OutsideMarginLeft",Unit(p.outsideLeft));Put(s,L"OutsideMarginRight",Unit(p.outsideRight));Put(s,L"OutsideMarginTop",Unit(p.outsideTop));Put(s,L"OutsideMarginBottom",Unit(p.outsideBottom));})&&ok;
  if(p.fitWidth) { CHAction actions(hwp.get_HAction());CHParameterSet parameters(hwp.get_HParameterSet());CHSecDef section(parameters.get_HSecDef());CDHwpParameterSet pageSet(section.get_HSet());
   if(!actions.GetDefault(L"PageSetup",pageSet)){record(false,L"쪽 설정 읽기");return FALSE;}
   CHPageDef page(section.get_PageDef());long width=page.get_PaperWidth()-page.get_LeftMargin()-page.get_RightMargin()-page.get_GutterLen()-Unit(p.outsideLeft+p.outsideRight);
   record(FitSelectedTableWidth(hwp,width),L"표 너비 맞춤");
  }
  // Width fitting may recreate the table. Mark the final table's first row.
  if(p.fitWidth)Run(hwp,L"SelectCtrlReverse");
  if(Run(hwp,L"ShapeObjTableSelCell")){
   MoveToEdge(hwp,L"TableUpperCell");MoveToEdge(hwp,L"TableLeftCell");
   bool selected=Run(hwp,L"TableCellBlock")&&Run(hwp,L"TableCellBlockRow");
   record(selected&&SetSelectedHeader(hwp),L"제목 셀 지정");
   Run(hwp,L"Cancel");
  }else record(false,L"제목 셀 선택");
  if(!ok){if(failures.empty())failures=L"표 테두리, 여백 또는 색상";Warn((L"일부 표 서식을 적용하지 못했습니다: "+failures+L"\n문서에 지정한 스타일이 있는지 확인하세요.").c_str());}return ok;
 } catch(CException* e){e->Delete();Warn(L"표 서식 적용 중 오류가 발생했습니다. 필요하면 한글에서 실행 취소하세요.");return FALSE;}
}

BOOL ApplyNativeTable(CHwpObject& hwp,const NativePreset& p) {
 return ApplyNativeTableImpl(hwp,p,0,0);
}

BOOL ApplyNativeTitleCells(CHwpObject& hwp,const NativePreset& p) {
 try {
  CDHwpCtrlCode parent(hwp.get_ParentCtrl());
  if(!parent.m_lpDispatch||parent.get_CtrlID()!=L"tbl"||hwp.get_SelectionMode()==0){Warn(L"제목셀로 지정할 표 셀을 블록으로 선택한 뒤 실행하세요.");return FALSE;}
  const std::wstring xml=DocumentXml(hwp);
  std::wstring failures;
  auto record=[&](bool ok,const wchar_t* name){if(!ok){if(!failures.empty())failures+=L", ";failures+=name;}};
  record(SetSelectedHeader(hwp),L"제목셀 속성");
  record(Style(hwp,p.titleParagraphStyle,xml),L"문단 스타일");
  record(Style(hwp,p.titleCharacterStyle,xml),L"글자 스타일");
  {
   CHAction actions(hwp.get_HAction());CHParameterSet parameters(hwp.get_HParameterSet());
   CHCellBorderFill borders(parameters.get_HCellBorderFill());CDHwpParameterSet set(borders.get_HSet());
   bool ready=actions.GetDefault(L"CellBorderFill",set)!=FALSE;
   if(ready)for(int i=0;i<6;++i)SetLine(hwp,borders,i,p.lines[LineIndex(p.titleBorders[i])],p.titleBorderColors[i]);
   record(ready&&actions.Execute(L"CellBorderFill",set)!=FALSE,L"테두리");
  }
  record(ApplyTitleFill(hwp,p),L"배경");
  record(Action(hwp,L"CharShape",[&](CDHwpParameterSet& s){Put(s,L"TextColor",p.titleText);}),L"글자색");
  if(!failures.empty()){Warn((L"일부 제목셀 서식을 적용하지 못했습니다: "+failures).c_str());return FALSE;}
  return TRUE;
 }catch(CException* e){e->Delete();Warn(L"제목셀 서식을 적용하지 못했습니다. 선택한 셀과 문서 스타일을 확인하세요.");return FALSE;}
}

bool ParseNativeMarkdownText(const std::wstring& text,std::vector<std::vector<std::wstring>>& rows){rows=Parse(text);return !rows.empty();}

bool ParseNativeBatchMarkdown(const std::vector<std::wstring>& lines,std::vector<std::vector<std::wstring>>& rows) {
 rows.clear();
 for(size_t i=0;i+2<lines.size();++i){
  auto header=Cells(lines[i]),separator=Cells(lines[i+1]);
  if(header.size()<2||separator.size()!=header.size())continue;
  bool valid=true;for(auto cell:separator){cell=Trim(cell);if(!cell.empty()&&cell.front()==L':')cell.erase(0,1);if(!cell.empty()&&cell.back()==L':')cell.pop_back();if(cell.size()<3||cell.find_first_not_of(L'-')!=std::wstring::npos){valid=false;break;}}
  if(!valid)continue;
  rows.push_back(header);
  for(size_t j=i+2;j<lines.size();++j){auto row=Cells(lines[j]);row.resize(header.size());rows.push_back(row);}
  for(auto& row:rows)for(auto& cell:row)cell=NormalizeNativeMarkdownCell(cell);
  return true;
 }
 return false;
}

namespace {
using MergeAddress=NativeMergeAddress; // column, row, both one-based

bool MergeCellAddress(CHwpObject& hwp,MergeAddress& address){
 long a=0,b=0,c=0,d=0,e=0,f=0;short over=0;CComBSTR indicator;
 if(!hwp.KeyIndicator(&a,&b,&c,&d,&e,&f,&over,&indicator)||!indicator)return false;
 std::wstring value(indicator,indicator.Length());std::wsmatch match;
 if(!std::regex_search(value,match,std::wregex(L"\\(([A-Za-z]+)([0-9]+)\\)")))return false;
 long col=0,row=0;for(wchar_t ch:match[1].str()){col=col*26+(towupper(ch)-L'A'+1);if(col>100)return false;}
 try{row=std::stol(match[2].str());}catch(...){return false;}
 if(col<1||row<1||row>500)return false;address={static_cast<int>(col),static_cast<int>(row)};return true;
}

bool MergeSelectedAddresses(CHwpObject& hwp,std::set<MergeAddress>& addresses){
 CHAction action(hwp.get_HAction());CHParameterSet parameters(hwp.get_HParameterSet());
 CHFieldCtrl field(parameters.get_HFieldCtrl());CDHwpParameterSet set(field.get_HSet());
 if(!action.GetDefault(L"TableFormula",set))return false;
 CStringW raw=field.get_Command();std::wstring text(raw.GetString(),raw.GetLength());
 const std::wregex pattern(L"\\$?([A-Za-z]+)\\$?([0-9]+)(?:\\s*:\\s*\\$?([A-Za-z]+)\\$?([0-9]+))?");
 for(std::wsregex_iterator it(text.begin(),text.end(),pattern),end;it!=end;++it){
  const auto& match=*it;size_t at=static_cast<size_t>(match.position()),after=at+static_cast<size_t>(match.length());
  if((at&&(iswalnum(text[at-1])||text[at-1]==L'_'))||(after<text.size()&&(iswalnum(text[after])||text[after]==L'_')))continue;
  auto column=[](const std::wstring& letters)->long{long col=0;for(wchar_t ch:letters){col=col*26+(towupper(ch)-L'A'+1);if(col>100)return 0;}return col;};
  long col=column(match[1].str()),row=0,lastCol=col,lastRow=0;
  try{row=std::stol(match[2].str());lastRow=match[4].matched?std::stol(match[4].str()):row;}catch(...){return false;}
  if(match[3].matched)lastCol=column(match[3].str());
  if(col<1||lastCol<col||lastCol>100||row<1||lastRow<row||lastRow>500||(lastCol-col+1)*(lastRow-row+1)>64)return false;
  for(long y=row;y<=lastRow;++y)for(long x=col;x<=lastCol;++x){addresses.emplace(static_cast<int>(x),static_cast<int>(y));if(addresses.size()>64)return false;}
 }
 return !addresses.empty();
}

bool MergeTableSnapshot(CHwpObject& hwp,NativeMergeSnapshot& cells){
 CComPtr<IDispatch> position;position.Attach(hwp.GetPosBySet());if(!position)return false;
 bool ok=false;
 try{
  if(!Run(hwp,L"Cancel")||!Run(hwp,L"SelectCtrlReverse"))throw std::runtime_error("table selection");
  {CDHwpCtrlCode ctrl(hwp.get_CurSelectedCtrl());if(!ctrl.m_lpDispatch||ctrl.get_CtrlID()!=L"tbl")throw std::runtime_error("table control");}
  COleVariant selected(hwp.GetTextFile(L"HWPML2X",L"saveblock"));
  if(selected.vt!=VT_BSTR||!selected.bstrVal)throw std::runtime_error("table snapshot");
  CComPtr<IXMLDOMDocument> xml;if(FAILED(xml.CoCreateInstance(__uuidof(DOMDocument60))))throw std::runtime_error("xml");
  xml->put_async(VARIANT_FALSE);xml->put_resolveExternals(VARIANT_FALSE);xml->put_validateOnParse(VARIANT_FALSE);
  VARIANT_BOOL loaded=VARIANT_FALSE;if(FAILED(xml->loadXML(selected.bstrVal,&loaded))||loaded!=VARIANT_TRUE)throw std::runtime_error("xml load");
  CComPtr<IXMLDOMNodeList> tables;long tableCount=0;
  if(FAILED(xml->getElementsByTagName(CComBSTR(L"TABLE"),&tables))||!tables||FAILED(tables->get_length(&tableCount))||tableCount!=1)throw std::runtime_error("nested table");
  CComPtr<IXMLDOMNodeList> nodes;long count=0;
  if(FAILED(xml->getElementsByTagName(CComBSTR(L"CELL"),&nodes))||!nodes||FAILED(nodes->get_length(&count))||count<=0)throw std::runtime_error("cell list");
  for(long i=0;i<count;++i){
   CComPtr<IXMLDOMNode> node;if(FAILED(nodes->get_item(i,&node))||!node)throw std::runtime_error("cell node");
   CComQIPtr<IXMLDOMElement> element(node);if(!element)throw std::runtime_error("cell element");
   auto number=[&](const wchar_t* name)->long{
    CComVariant value;if(FAILED(element->getAttribute(CComBSTR(name),&value))||FAILED(value.ChangeType(VT_I4)))throw std::runtime_error("cell attribute");return value.lVal;
   };
   const long col=number(L"ColAddr"),row=number(L"RowAddr"),colspan=number(L"ColSpan"),rowspan=number(L"RowSpan");
   if(col<0||col>=100||row<0||row>=500||colspan<1||rowspan<1)throw std::runtime_error("cell coordinate");
   CComBSTR text;if(FAILED(node->get_text(&text)))throw std::runtime_error("cell text");
   NativeMergeCellSnapshot cell;cell.colspan=colspan;cell.rowspan=rowspan;if(text)cell.text.assign(text,text.Length());
   if(!cells.emplace(MergeAddress{static_cast<int>(col+1),static_cast<int>(row+1)},std::move(cell)).second)throw std::runtime_error("duplicate cell");
  }
  ok=true;
 }catch(CException* e){e->Delete();}catch(...){}
 try{Run(hwp,L"Cancel");if(!hwp.SetPosBySet(position))ok=false;}catch(CException* e){e->Delete();ok=false;}catch(...){ok=false;}
 return ok;
}

bool MergeNativeTableCells(CHwpObject& hwp,const std::vector<NativeHtmlTableMerge>& merges){
 struct Target { NativeHtmlTableMerge span;CComPtr<IDispatch> position; };
 std::vector<Target> targets;targets.reserve(merges.size());
 if(!Run(hwp,L"Cancel"))return false;
 MoveToEdge(hwp,L"TableUpperCell");MoveToEdge(hwp,L"TableLeftCell");
 MergeAddress current;if(!MergeCellAddress(hwp,current)||current!=MergeAddress{1,1})return false;
 NativeMergeSnapshot before,expected;
 if(!MergeTableSnapshot(hwp,before)||!NativeExpectedMergedCells(before,merges,expected))return false;
 // The grid is still unmerged here. Save a position for every merge anchor;
 // check it again after other merges before selecting anything.
 for(const auto& m:merges){
  const MergeAddress target{static_cast<int>(m.col+1),static_cast<int>(m.row+1)};
  const int dx=target.first-current.first,dy=target.second-current.second;
  for(int i=0;i<abs(dx);++i)if(!Run(hwp,dx>0?L"TableRightCell":L"TableLeftCell"))return false;
  for(int i=0;i<abs(dy);++i)if(!Run(hwp,dy>0?L"TableLowerCell":L"TableUpperCell"))return false;
  if(!MergeCellAddress(hwp,current)||current!=target)return false;
  Target entry;entry.span=m;entry.position.Attach(hwp.GetPosBySet());if(!entry.position)return false;
  targets.push_back(entry);
 }
 for(auto it=targets.rbegin();it!=targets.rend();++it){
  const auto& m=it->span;
  if(!Run(hwp,L"Cancel")||!hwp.SetPosBySet(it->position))return false;
  MergeAddress actual;if(!MergeCellAddress(hwp,actual)||actual!=MergeAddress{static_cast<int>(m.col+1),static_cast<int>(m.row+1)})return false;
  if(!Run(hwp,L"TableCellBlock")||!Run(hwp,L"TableCellBlockExtend"))return false;
  for(size_t x=1;x<m.colspan;++x)if(!Run(hwp,L"TableRightCell"))return false;
  for(size_t y=1;y<m.rowspan;++y)if(!Run(hwp,L"TableLowerCell"))return false;
  std::set<MergeAddress> selected;
  if(!MergeSelectedAddresses(hwp,selected)||!NativeMergeSelectionMatches(selected,m))return false;
  if(!Run(hwp,L"TableMergeCell"))return false;
 }
 if(!Run(hwp,L"Cancel"))return false;
 NativeMergeSnapshot actual;return MergeTableSnapshot(hwp,actual)&&NativeMergeSnapshotsEqual(expected,actual);
}
}

BOOL ConvertNativeMarkdownRows(CHwpObject& hwp,const NativePreset& p,const std::vector<std::vector<std::wstring>>& rows,NativeTableCellsCallback callback,void* context,const std::vector<NativeHtmlTableMerge>* merges) {
 std::wstring recovery;
 try {
  if(hwp.get_SelectionMode()==0){Warn(L"변환할 Markdown 표 텍스트를 먼저 선택하세요.");return FALSE;}
  COleVariant v(hwp.GetTextFile(L"TEXT",L"saveblock"));std::wstring original=v.vt==VT_BSTR&&v.bstrVal?std::wstring(v.bstrVal):L"";
  if(rows.empty()||rows[0].empty()){Warn(L"Markdown 표 전체를 선택하세요.");return FALSE;}
  if(rows.size()>500||rows[0].size()>100){Warn(L"표가 너무 큽니다. 500행, 100열 이하로 나누세요.");return FALSE;}
  if(merges&&!NativeValidateMergePlan(rows,*merges)){Warn(L"HTML 표의 병합 범위를 확인하지 못했습니다. 병합 영역은 각각 64칸 이하여야 합니다.");return FALSE;}
  wchar_t temp[MAX_PATH],path[MAX_PATH];if(!GetTempPathW(MAX_PATH,temp)||!GetTempFileNameW(temp,L"BUF",0,path)){Warn(L"원문 복구 파일을 만들지 못해 변환을 중단했습니다.");return FALSE;}
  FILE* backup=nullptr;_wfopen_s(&backup,path,L"w, ccs=UTF-8");if(!backup){Warn(L"원문 복구 파일을 저장하지 못해 변환을 중단했습니다.");return FALSE;}bool saved=fwprintf(backup,L"%s",original.c_str())>=0;bool closed=fclose(backup)==0;if(!saved||!closed){Warn(L"원문 복구 파일을 저장하지 못해 변환을 중단했습니다.");return FALSE;}recovery=path;
  if(!Run(hwp,L"Delete"))return FALSE;
  CHAction actions(hwp.get_HAction());CHParameterSet parameters(hwp.get_HParameterSet());CHTableCreation creation(parameters.get_HTableCreation());CDHwpParameterSet set(creation.get_HSet());actions.GetDefault(L"TableCreate",set);creation.put_Rows(static_cast<unsigned short>(rows.size()));creation.put_Cols(static_cast<unsigned short>(rows[0].size()));

  bool created=actions.Execute(L"TableCreate",set)!=FALSE;
  if(!created){CDHwpAction fallback(hwp.CreateAction(L"TableInsert"));if(fallback.m_lpDispatch)created=fallback.Execute(set)!=FALSE;}
  if(!created){Insert(hwp,original);Warn(L"표 생성 실패로 원문을 다시 삽입했습니다.");return FALSE;}
  { CDHwpCtrlCode parent(hwp.get_ParentCtrl());if(!parent.m_lpDispatch||parent.get_CtrlID()!=L"tbl"){Warn((L"표 생성을 확인할 수 없어 중단했습니다. 원문 복구 파일: "+recovery).c_str());return FALSE;} }
  bool filled=true;
  for(size_t r=0;r<rows.size()&&filled;++r){if(r>0){if(!Run(hwp,L"TableLowerCell")){filled=false;break;}for(size_t c=1;c<rows[r].size();++c)if(!Run(hwp,L"TableLeftCell")){filled=false;break;}}for(size_t c=0;c<rows[r].size()&&filled;++c){if(c>0&&!Run(hwp,L"TableRightCell")){filled=false;break;}if(!Insert(hwp,rows[r][c]))filled=false;}}
  if(!filled){Warn((L"표 셀 입력에 실패했습니다. 원문 복구 파일: "+recovery).c_str());return FALSE;}
  if(!ApplyNativeTableImpl(hwp,p,rows.size(),rows[0].size(),callback,context))return FALSE;
  if(merges&&!merges->empty()&&!MergeNativeTableCells(hwp,*merges)){
   Warn((L"일부 셀을 병합하지 못해 변환을 중단했습니다. 문서를 확인하고 한글 실행 취소를 사용하세요. 원문 복구 파일: "+recovery).c_str());return FALSE;
  }
  return TRUE;
 }catch(CException*e){e->Delete();Warn((L"표 변환 중 오류가 발생했습니다. 원문 복구 파일: "+recovery).c_str());return FALSE;}
}

BOOL ConvertNativeMarkdown(CHwpObject& hwp,const NativePreset& p) {
 try {
  if(hwp.get_SelectionMode()==0){Warn(L"변환할 Markdown 표 텍스트를 먼저 선택하세요.");return FALSE;}
  COleVariant v(hwp.GetTextFile(L"TEXT",L"saveblock"));std::wstring original=v.vt==VT_BSTR&&v.bstrVal?std::wstring(v.bstrVal):L"";
  auto rows=Parse(original);if(rows.empty()){Warn(L"Markdown 표 전체를 선택하세요. 열 수가 같은 표만 변환합니다.");return FALSE;}
  return ConvertNativeMarkdownRows(hwp,p,rows);
 }catch(CException* e){e->Delete();Warn(L"Markdown 표를 읽지 못했습니다.");return FALSE;}
}
bool NativeExcelFormat(CHwpObject& hwp,int step){
 try {
  if(step==0)return Style(hwp,L"표내용-중간",DocumentXml(hwp));
  if(step==1){
   CHAction actions(hwp.get_HAction());CHParameterSet parameters(hwp.get_HParameterSet());CHCellBorderFill borders(parameters.get_HCellBorderFill());CDHwpParameterSet set(borders.get_HSet());
   if(!actions.GetDefault(L"CellBorderFill",set))return false;
   CHDrawFillAttr fill(borders.get_FillAttr());fill.put_type(1);fill.put_WindowsBrush(1);fill.put_WinBrushFaceStyle(-1);fill.put_WinBrushFaceColor(RGB(255,255,255));fill.put_WinBrushHatchColor(RGB(255,255,255));
   return actions.Execute(L"CellBorderFill",set)!=FALSE;
  }
  if(step==2)return Action(hwp,L"CharShape",[&](CDHwpParameterSet& set){Put(set,L"TextColor",RGB(0,0,0));});
  if(step==3){
   NativeLine line=ActiveNativePreset().lines[0];CHAction actions(hwp.get_HAction());CHParameterSet parameters(hwp.get_HParameterSet());CHCellBorderFill borders(parameters.get_HCellBorderFill());CDHwpParameterSet set(borders.get_HSet());
   if(!actions.GetDefault(L"CellBorderFill",set))return false;for(int i=0;i<6;++i)SetLine(hwp,borders,i,line);
   for(const wchar_t* action:{L"CellZoneBorderFill",L"CellZoneBorder",L"CellBorderFill",L"CellBorder"})try{if(actions.Execute(action,set))return true;}catch(CException* e){e->Delete();}
  }
 }catch(CException* e){e->Delete();}catch(...){}return false;
}

bool SetNativeCaptionGap(CHwpObject& hwp,bool table){
 try{
  CHAction actions(hwp.get_HAction());CHParameterSet parameters(hwp.get_HParameterSet());
  CHShapeObject shape(parameters.get_HShapeObject());CDHwpParameterSet set(shape.get_HSet());
  LPCWSTR name=table?L"TablePropertyDialog":L"ShapeObjDialog";
  if(!actions.GetDefault(name,set))return false;
  CHCaption caption(shape.get_ShapeCaption());if(!caption.m_lpDispatch)return false;
  caption.put_Gap(Unit(2.0));
  return actions.Execute(name,set)!=FALSE;
 }catch(CException* e){e->Delete();}catch(...){}return false;
}

BOOL ApplyNativeObjectMargins(CHwpObject& hwp,const NativePreset& p,bool clear,bool table){
 try{
  bool applied=Action(hwp,table?L"TablePropertyDialog":L"ShapeObjDialog",[&](CDHwpParameterSet& set){
   Put(set,L"OutsideMarginLeft",clear?0:Unit(p.outsideLeft));
   Put(set,L"OutsideMarginRight",clear?0:Unit(p.outsideRight));
   Put(set,L"OutsideMarginTop",clear?0:Unit(p.outsideTop));
   Put(set,L"OutsideMarginBottom",clear?0:Unit(p.outsideBottom));
  });
  if(applied && !clear && table)SetNativeCaptionGap(hwp,true);
  return applied?TRUE:FALSE;
 }catch(CException* e){e->Delete();}catch(...){}return FALSE;
}
