#include "../HwpUserAction/stdafx.h"
#include "../HwpUserAction/native_tables.h"
#include "../Objects/HwpObjects/CHAction.h"
#include "../Objects/HwpObjects/CHCellBorderFill.h"
#include "../Objects/HwpObjects/CHDrawFillAttr.h"
#include "../Objects/HwpObjects/CHParameterSet.h"
#include "../Objects/HwpObjects/CHTableCreation.h"
#include "../Objects/HwpObjects/CDHwpAction.h"
#include "../Objects/HwpObjects/CDHwpParameterSet.h"
#include "../Objects/HwpObjects/CDHwpCtrlCode.h"
#include "../Objects/HwpObjects/CXHwpDocument.h"
#include "../Objects/HwpObjects/CXHwpDocuments.h"
#include <cstdio>
#include <set>
#include <stdexcept>
#include <tlhelp32.h>

namespace {
void check(bool result, const char* message) {
 if(!result)throw std::runtime_error(message);
}

std::set<DWORD> hwpProcesses() {
 HANDLE snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
 check(snapshot!=INVALID_HANDLE_VALUE,"process snapshot");
 PROCESSENTRY32W entry={sizeof(entry)};
 std::set<DWORD> result;
 if(Process32FirstW(snapshot,&entry)) {
  do {
   if(_wcsicmp(entry.szExeFile,L"Hwp.exe")==0)result.insert(entry.th32ProcessID);
  }while(Process32NextW(snapshot,&entry));
 }
 CloseHandle(snapshot);
 return result;
}

bool run(CHwpObject& hwp,LPCWSTR name) {
 CDHwpAction action(hwp.CreateAction(name));
 return action.m_lpDispatch&&action.Run()!=FALSE;
}

void createTable(CHwpObject& hwp) {
 CHAction actions(hwp.get_HAction());
 CHParameterSet params(hwp.get_HParameterSet());
 CHTableCreation table(params.get_HTableCreation());
 CDHwpParameterSet set(table.get_HSet());
 check(actions.GetDefault(L"TableCreate",set)!=FALSE,"table defaults");
 table.put_Rows(2);
 table.put_Cols(2);
 check(actions.Execute(L"TableCreate",set)!=FALSE,"create table");
}

// Return to the first cell after auto-formatting, which may recreate the table.
void selectCell(CHwpObject& hwp,bool secondRow,bool secondColumn) {
 if(hwp.get_SelectionMode()!=0)run(hwp,L"Cancel");
 check(run(hwp,L"MoveDocEnd"),"move to the end of the fixture document");
 check(run(hwp,L"SelectCtrlReverse"),"select fixture table");
 check(run(hwp,L"ShapeObjTableSelCell"),"enter fixture table");
 if(hwp.get_SelectionMode()!=0)run(hwp,L"Cancel");
 if(secondRow)check(run(hwp,L"TableLowerCell"),"move to second row");
 if(secondColumn)check(run(hwp,L"TableRightCell"),"move to second column");
 check(run(hwp,L"TableCellBlock"),"select single fixture cell");
}

struct Brush {
 unsigned short windowsBrush;
 short pattern;
 COLORREF face;
 COLORREF hatch;
};

Brush readSelectedBrush(CHwpObject& hwp) {
 CHAction actions(hwp.get_HAction());
 CHParameterSet params(hwp.get_HParameterSet());
 CHCellBorderFill borders(params.get_HCellBorderFill());
 CDHwpParameterSet set(borders.get_HSet());
 check(actions.GetDefault(L"CellBorderFill",set)!=FALSE,"read single cell background");
 CHDrawFillAttr fill(borders.get_FillAttr());
 return {fill.get_WindowsBrush(),fill.get_WinBrushFaceStyle(),fill.get_WinBrushFaceColor(),fill.get_WinBrushHatchColor()};
}

Brush readBrush(CHwpObject& hwp,bool secondRow,bool secondColumn) {
 selectCell(hwp,secondRow,secondColumn);
 return readSelectedBrush(hwp);
}

bool sameBrush(Brush a,Brush b) {
 return a.windowsBrush==b.windowsBrush&&a.pattern==b.pattern&&a.face==b.face&&a.hatch==b.hatch;
}

void checkBrush(Brush brush,const NativePreset& preset) {
 if(preset.titleFill==CLR_INVALID&&preset.titlePattern<0){
  check(brush.windowsBrush==0,"cell fill was not cleared");
  return;
 }
 const auto hatch=preset.titlePattern<0?preset.titleFill:preset.titlePatternColor;
 if(brush.windowsBrush==0||brush.pattern!=preset.titlePattern||brush.face!=preset.titleFill||brush.hatch!=hatch) {
  fprintf(stderr,"brush actual=(%u,%d,%08lX,%08lX) expected=(enabled,%d,%08lX,%08lX)\n",
          brush.windowsBrush,brush.pattern,brush.face,brush.hatch,preset.titlePattern,preset.titleFill,hatch);
  throw std::runtime_error("cell background did not match preset");
 }
}

void applyTable(CHwpObject& hwp,const NativePreset& preset) {
 selectCell(hwp,false,false);
 if(!ApplyNativeTable(hwp,preset)) {
  fwprintf(stderr,L"%ls\n",NativeTableLastError().c_str());
  throw std::runtime_error("whole table formatting");
 }
}

void applySelectedCell(CHwpObject& hwp,const NativePreset& preset) {
 selectCell(hwp,false,true);
 if(!ApplyNativeTitleCells(hwp,preset)) {
  fwprintf(stderr,L"%ls\n",NativeTableLastError().c_str());
  throw std::runtime_error("selected title cell formatting");
 }
}

void checkTablePattern(CHwpObject& hwp) {
 createTable(hwp);
 const auto bodyLeft=readBrush(hwp,true,false);
 const auto bodyRight=readBrush(hwp,true,true);
 NativePreset preset;
 preset.applyContentStyle=false;
 preset.tableStyle=L"thin_all";
 preset.titleFill=RGB(255,255,255);
 preset.titlePatternColor=RGB(217,217,217);
 preset.titlePattern=3;
 for(bool fitWidth:{false,true}) {
  preset.fitWidth=fitWidth;
  applyTable(hwp,preset);
  checkBrush(readBrush(hwp,false,false),preset);
  checkBrush(readBrush(hwp,false,true),preset);
  check(sameBrush(readBrush(hwp,true,false),bodyLeft),"table action changed left body brush");
  check(sameBrush(readBrush(hwp,true,true),bodyRight),"table action changed right body brush");
 }
 preset.tableStyle=L"thin_top_bottom_header_double";
 preset.lines[2].type=L"double";
 applyTable(hwp,preset);
 checkBrush(readBrush(hwp,false,false),preset);
 checkBrush(readBrush(hwp,false,true),preset);
 {
  CHAction actions(hwp.get_HAction());
  CHParameterSet params(hwp.get_HParameterSet());
  CHCellBorderFill borders(params.get_HCellBorderFill());
  CDHwpParameterSet set(borders.get_HSet());
  check(actions.GetDefault(L"CellBorderFill",set)!=FALSE,"read header bottom border");
  check(borders.get_BorderTypeBottom()==hwp.HwpLineType(L"DoubleSlim"),"header bottom double line missing");
 }
 const auto header=readBrush(hwp,false,false);
 for(short pattern=0;pattern<6;++pattern) {
  preset.titlePattern=pattern;
  applySelectedCell(hwp,preset);
  checkBrush(readBrush(hwp,false,true),preset);
  check(sameBrush(readBrush(hwp,false,false),header),"selection action changed first-row brush");
  check(sameBrush(readBrush(hwp,true,true),bodyRight),"selection action changed adjacent brush");
 }
 preset.titlePattern=-1;
 preset.titleFill=RGB(220,221,221);
 applySelectedCell(hwp,preset);
 checkBrush(readBrush(hwp,false,true),preset);
 preset.titleFill=CLR_INVALID;
 preset.titlePattern=3;
 applyTable(hwp,preset);
 checkBrush(readBrush(hwp,false,false),preset);
 checkBrush(readBrush(hwp,false,true),preset);
 preset.titlePattern=-1;
 applyTable(hwp,preset);
 checkBrush(readBrush(hwp,false,false),preset);
 checkBrush(readBrush(hwp,false,true),preset);
 check(sameBrush(readBrush(hwp,true,true),bodyRight),"clearing header fill changed adjacent body brush");
}

void checkStylePreset(CHwpObject& hwp) {
 auto styles=ReadNativeStyleSettingsSnapshot();
 using Result=NativeStyleSaveResult;
 check(SelectNativeStyleSet(styles,L"Report")==Result::Saved,"activate report style set");
 check(SaveNativeStyleSetTablePreset(styles,L"Report",L"report")==Result::Saved,"link report preset");
 createTable(hwp);
 const auto report=NativeTableAutomationPreset();
 check(report.titlePattern==3,"report preset must use diagonal hatch");
 applyTable(hwp,report);
 checkBrush(readBrush(hwp,false,false),report);

 check(SelectNativeStyleSet(styles,L"General")==Result::Saved,"activate general style set");
 checkBrush(readBrush(hwp,false,false),report);
 const auto general=NativeTableAutomationPreset();
 check(general.titlePattern==-1,"unlinked form must use shared solid preset");
 applyTable(hwp,general);
 checkBrush(readBrush(hwp,false,false),general);

 NativePreset oneShot;
 check(ReadNativeTablePreset(L"report",oneShot),"read report preset for one-shot action");
 applyTable(hwp,oneShot);
 checkBrush(readBrush(hwp,false,false),report);
 check(EffectiveNativeTablePresetId()==L"general","one-shot action must preserve general default");
 applyTable(hwp,NativeTableAutomationPreset());
 checkBrush(readBrush(hwp,false,false),general);
 puts("Form switching, shared fallback and one-shot preset were verified on a native HWP table.");
}

void selectReportTable(CHwpObject& hwp,int number) {
 CDHwpCtrlCode ctrl(hwp.get_HeadCtrl());
 for(int seen=0;ctrl.m_lpDispatch;ctrl.AttachDispatch(ctrl.get_Next())) {
  if(ctrl.get_CtrlID()!=L"tbl"||++seen!=number)continue;
  CDHwpParameterSet anchor(ctrl.GetAnchorPos(0));
  check(anchor.m_lpDispatch&&hwp.SetPosBySet(anchor.m_lpDispatch)!=FALSE,"move to report table anchor");
  check(run(hwp,L"MoveRight"),"move past report table");
  check(run(hwp,L"SelectCtrlReverse"),"select report table");
  check(run(hwp,L"ShapeObjTableSelCell"),"enter report table");
  return;
 }
 throw std::runtime_error("report table was not found");
}

void checkReportPattern(CHwpObject& hwp,LPCWSTR input,LPCWSTR output) {
 check(_wcsicmp(input,output)!=0,"use separate input and output file paths");
 COleVariant inputFormat(L"HWPX"), options(L"");
 LPCWSTR extension=wcsrchr(output,L'.');
 COleVariant outputFormat(extension&&_wcsicmp(extension,L".hwp")==0?L"HWP":L"HWPX");
 check(hwp.Open(input,inputFormat,options)!=FALSE,"open scratch report copy");
 NativePreset preset;
 preset.applyContentStyle=false;
 preset.fitWidth=false;
 preset.tableStyle=L"thin_all";
 preset.titleFill=RGB(255,255,255);
 preset.titlePatternColor=RGB(217,217,217);
 preset.titlePattern=3;
 for(int tableNumber:{2,8}) {
  selectReportTable(hwp,tableNumber);
  if(!ApplyNativeTable(hwp,preset)) {
   fwprintf(stderr,L"%ls\n",NativeTableLastError().c_str());
   throw std::runtime_error("report table formatting");
  }
 }
 check(hwp.SaveAs(output,outputFormat,options)!=FALSE,"save scratch report output");
 CXHwpDocuments documents(hwp.get_XHwpDocuments());
 CXHwpDocument saved(documents.get_Active_XHwpDocument());
 check(saved.Close(FALSE)!=FALSE,"close scratch report output");
 check(hwp.Open(output,outputFormat,options)!=FALSE,"reopen scratch report output");
 for(int tableNumber:{2,8}) {
  for(bool secondColumn:{false,true}) {
   selectReportTable(hwp,tableNumber);
   if(hwp.get_SelectionMode()!=0)run(hwp,L"Cancel");
   if(secondColumn)check(run(hwp,L"TableRightCell"),"move to next report heading");
   check(run(hwp,L"TableCellBlock"),"select report heading");
   checkBrush(readSelectedBrush(hwp),preset);
  }
 }
 puts("Scratch report table formatting, save and reopen completed.");
}
}

int wmain(int argc,wchar_t** argv) {
 if(!AfxWinInit(GetModuleHandleW(nullptr),nullptr,GetCommandLineW(),0)||FAILED(CoInitialize(nullptr)))return 1;
 SetNativeTableTestMode(true);
 CHwpObject hwp;
 bool isolated=false;
 int result=1;
 try {
  const auto before=hwpProcesses();
  check(hwp.CreateDispatch(L"HWPFrame.HwpObject")!=FALSE,"create Hancom instance");
  size_t newProcesses=0;
  for(DWORD pid:hwpProcesses())if(!before.count(pid))++newProcesses;
  check(newProcesses==1,"could not identify isolated Hancom instance");
  isolated=true;
  fwprintf(stderr,L"Hancom version %ls\n",hwp.get_Version().GetString());
  // Optional arguments are a scratch HWPX copy of the TF report and a separate HWP/HWPX output path.
  if(argc==3)checkReportPattern(hwp,argv[1],argv[2]);
  else if(argc==2&&wcscmp(argv[1],L"--style-presets")==0)checkStylePreset(hwp);
  else {
   check(argc==1,"pass both scratch report input and output paths");
   checkTablePattern(hwp);
   puts("First-row pattern, width fitting, double bottom line, six selected-cell patterns and solid reset passed.");
  }
  result=0;
 }catch(CException* error) {
  wchar_t message[1024]={};
  error->GetErrorMessage(message,_countof(message));
  fwprintf(stderr,L"MFC exception: %ls\n",message);
  error->Delete();
 }catch(const std::exception& error) {
  fprintf(stderr,"error: %s\n",error.what());
 }
 if(isolated) {
  try {hwp.Quit();}catch(CException* error){error->Delete();}
 }
 hwp.ReleaseDispatch();
 CoUninitialize();
 return result;
}
