#include "../Objects/HwpObjects/CHTabDef.h"
#include "../Objects/HwpObjects/CDHwpParameterArray.h"
#include "../Objects/HwpObjects/CHShapeObject.h"
namespace {
long tabRead(CDHwpParameterSet& set,LPCWSTR name){
 try{COleVariant value(set.Item(name));if(value.vt==VT_EMPTY||value.vt==VT_NULL)return 0;value.ChangeType(VT_I4);return value.lVal;}catch(CException* e){e->Delete();return 0;}
}
bool tabChild(CDHwpParameterSet& parent,LPCWSTR name,CDHwpParameterSet& child){
 try{COleVariant value(parent.Item(name));if(value.vt!=VT_DISPATCH||!value.pdispVal)return false;value.pdispVal->AddRef();child.AttachDispatch(value.pdispVal);return true;}catch(CException* e){e->Delete();return false;}
}
void tabCollectCellMetrics(CDHwpParameterSet& candidate,long& width,long& margins){
 long w=tabRead(candidate,L"Width"),h=tabRead(candidate,L"Height");if(!width&&w>0&&h>0)width=w;
 if(margins<0){long left=tabRead(candidate,L"MarginLeft"),right=tabRead(candidate,L"MarginRight");
  if(!left&&!right){left=tabRead(candidate,L"CellMarginLeft");right=tabRead(candidate,L"CellMarginRight");}
  if(left||right)margins=(std::max)(0L,left)+(std::max)(0L,right);
 }
}
long tabCurrentWidth(CHwpObject& hwp){
 if(batchInTable(hwp)){
  long width=0,margins=-1;
  try{CDHwpParameterSet root(hwp.get_CellShape());if(root.m_lpDispatch){CDHwpParameterSet child;if(tabChild(root,L"Cell",child))tabCollectCellMetrics(child,width,margins);tabCollectCellMetrics(root,width,margins);}}catch(CException* e){e->Delete();}
  try{CHAction actions(hwp.get_HAction());CHParameterSet params(hwp.get_HParameterSet());CHShapeObject shape(params.get_HShapeObject());CDHwpParameterSet set(shape.get_HSet());if(actions.GetDefault(L"TablePropertyDialog",set)){CDHwpParameterSet child;if(tabChild(set,L"ShapeTableCell",child))tabCollectCellMetrics(child,width,margins);}}catch(CException* e){e->Delete();}
  if(width>0){long inner=(std::max)(0L,width-(std::max)(0L,margins));if(inner>0)return inner;}
 }
 CHAction actions(hwp.get_HAction());CHParameterSet params(hwp.get_HParameterSet());CHSecDef sec(params.get_HSecDef());CDHwpParameterSet set(sec.get_HSet());if(!actions.GetDefault(L"PageSetup",set))return 0;CHPageDef page(sec.get_PageDef());if(!page.m_lpDispatch)return 0;
 return (std::max)(0L,page.get_PaperWidth()-page.get_LeftMargin()-page.get_RightMargin()-page.get_GutterLen());
}
BOOL applyParagraphTab(CHwpObject& hwp,bool dotted){
 try{
  CHAction actions(hwp.get_HAction());CHParameterSet params(hwp.get_HParameterSet());CHParaShape shape(params.get_HParaShape());CDHwpParameterSet set(shape.get_HSet());if(!actions.GetDefault(L"ParagraphShape",set))throw std::runtime_error("paragraph default failed");
  CHTabDef tab(shape.get_TabDef());if(!tab.m_lpDispatch)throw std::runtime_error("tab unavailable");
  if(dotted){long width=tabCurrentWidth(hwp);if(width<=0)throw std::runtime_error("width unavailable");long position=(std::max)(1L,(width/10)*10)*2;tab.CreateItemArray(L"TabItem",3);CDHwpParameterArray items(tab.get_TabItem());if(!items.m_lpDispatch)throw std::runtime_error("items unavailable");COleVariant v0(position),v1((long)7),v2((long)1);static BYTE itemArgs[]=VTS_I4 VTS_VARIANT;items.InvokeHelper(2,DISPATCH_PROPERTYPUT,VT_EMPTY,nullptr,itemArgs,0L,&v0);items.InvokeHelper(2,DISPATCH_PROPERTYPUT,VT_EMPTY,nullptr,itemArgs,1L,&v1);items.InvokeHelper(2,DISPATCH_PROPERTYPUT,VT_EMPTY,nullptr,itemArgs,2L,&v2);}
  else tab.put_AutoTabRight(1);
  if(actions.Execute(L"ParagraphShape",set))return TRUE;
 }catch(CException* e){e->Delete();}catch(...){}
 MessageBoxW(GetForegroundWindow(),L"현재 문단 또는 선택 영역에 탭 설정을 적용하지 못했습니다.",L"문단 탭",MB_OK|MB_ICONWARNING);return FALSE;
}
}
BOOL OnAutoRightTab(CHwpObject& hwp){return applyParagraphTab(hwp,false);}
BOOL OnDottedRightTab(CHwpObject& hwp){return applyParagraphTab(hwp,true);}
