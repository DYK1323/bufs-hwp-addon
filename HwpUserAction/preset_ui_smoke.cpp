#include "native_presets.cpp"
#include <cassert>
#include <thread>
#include <iostream>
int main(){try{
 load();auto before=dump(library),beforeConfig=dump(config);
 HWND owner=CreateWindowW(L"STATIC",L"",WS_POPUP,0,0,10,10,NULL,NULL,GetModuleHandle(NULL),NULL);
 UI ui{};ui.para=ctrl(owner,L"EDIT",L"changed",0,0,0,10,10,0);ui.style=combo(owner,0,0,10);ui.apply=ctrl(owner,L"BUTTON",L"",BS_AUTOCHECKBOX,0,0,10,10,0);ui.fit=ui.apply;
 for(int i=0;i<8;i++)ui.margins[i]=ctrl(owner,L"EDIT",i==3?L"invalid":L"2",0,0,0,10,10,0);
 bool rejected=false;try{save(ui);}catch(...){rejected=true;}
 assert(rejected&&dump(library)==before&&dump(config)==beforeConfig&&!ui.changed);
 DestroyWindow(owner);

 const auto active=library.get(L"active").text();
 auto& title=library[L"presets"][active][L"settings"][L"title_cell"];
 title.obj.erase(L"background_pattern");
 assert(extract().titlePattern==-1);
 title[L"background_pattern"]=Json::str(L"future_pattern");
 assert(extract().titlePattern==-1);
 title[L"background_pattern_color"]=Json::str(L"missing_color");
 assert(extract().titlePatternColor==RGB(0,0,0));

 Json colorEntry;
 const std::wstring colorName=L"smoke_pattern_gray";
 colorEntry[L"name"]=Json::str(colorName);
 colorEntry[L"rgb"].type=Json::Array;
 colorEntry[L"rgb"].arr={Json::num(217),Json::num(217),Json::num(217)};
 styleLibrary[L"palette"].arr.push_back(colorEntry);
 persist();

 WNDCLASSW testClass{};
 testClass.lpfnWndProc=proc;
 testClass.hInstance=GetModuleHandleW(nullptr);
 testClass.lpszClassName=L"BUFSNativePatternSmoke";
 assert(RegisterClassW(&testClass));
 UI patternUi{};
 HWND window=CreateWindowExW(0,testClass.lpszClassName,L"",WS_OVERLAPPEDWINDOW,
  0,0,650,630,nullptr,nullptr,testClass.hInstance,&patternUi);
 assert(window&&!IsWindowEnabled(patternUi.titlePatternColor));
 assert(SendMessageW(patternUi.titlePattern,CB_GETCOUNT,0,0)==7);
 assert(!colorInUse(patternUi,colorName));
 const auto selectPattern=[&](int index){
  SendMessageW(patternUi.titlePattern,CB_SETCURSEL,index,0);
  SendMessageW(patternUi.pages[1],WM_COMMAND,MAKEWPARAM(titlePatternId,CBN_SELCHANGE),
   reinterpret_cast<LPARAM>(patternUi.titlePattern));
 };
 selectPattern(4);
 assert(IsWindowEnabled(patternUi.titlePatternColor));
 setPaletteColors(patternUi.titlePatternColor,L"기본색 (검정)",colors(patternUi),colorName,false);
 assert(colorInUse(patternUi,colorName));
 refreshPalette(patternUi);
 assert(selectedPaletteColor(patternUi.titlePatternColor)==colorName);
 assert(!noTitleFaceColor(patternUi));
 SendMessageW(patternUi.titleFill,CB_SETCURSEL,0,0);
 refreshPalette(patternUi);
 assert(noTitleFaceColor(patternUi));
 save(patternUi);
 loaded=false;
 assert(extract().titlePattern==3);
 assert(extract().titleFill==CLR_INVALID);
 assert(extract().titlePatternColor==RGB(217,217,217));
 assert(library.get(L"presets").get(active).get(L"settings").get(L"title_cell")
  .get(L"background_pattern_color").text()==colorName);
 patternUi.draftLibrary[L"presets"][L"inactive"][L"settings"][L"title_cell"][L"background_pattern_color"]=Json::str(L"other_pattern_color");
 assert(colorInUse(patternUi,L"other_pattern_color"));
 patternUi.draftLibrary[L"presets"].obj.erase(L"inactive");
 SendMessageW(window,WM_COMMAND,MAKEWPARAM(duplicatePresetId,BN_CLICKED),0);
 const auto tfId=patternUi.presetId;
 assert(tfId!=active&&NativeTablePresetEntries().size()==1);
 SetWindowTextW(patternUi.presetName,L"TF 보고서");
 selectPattern(0);
 assert(!IsWindowEnabled(patternUi.titlePatternColor));
 const auto selectPreset=[&](const std::wstring& id){
  const auto it=std::find(patternUi.presetIds.begin(),patternUi.presetIds.end(),id);
  assert(it!=patternUi.presetIds.end());
  SendMessageW(patternUi.preset,CB_SETCURSEL,it-patternUi.presetIds.begin(),0);
  SendMessageW(window,WM_COMMAND,MAKEWPARAM(presetPickerId,CBN_SELCHANGE),0);
  assert(patternUi.presetId==id);
 };
 selectPreset(active);
 assert(SendMessageW(patternUi.titlePattern,CB_GETCURSEL,0,0)==4);
 selectPreset(tfId);
 assert(text(patternUi.presetName)==L"TF 보고서");
 assert(SendMessageW(patternUi.titlePattern,CB_GETCURSEL,0,0)==0);
 SetWindowTextW(patternUi.captionSample,L"[표 3] 공용 예시");
 save(patternUi);
 assert(read(folder()+L"\\table-settings.json").get(L"caption_parser").get(L"sample").text()==L"[표 3] 공용 예시");

 Json styles;
 styles[L"active_set"]=Json::str(L"일반");
 styles[L"style_sets"].type=Json::Array;
 for(const auto* name:{L"일반",L"TF"}){Json set;set[L"name"]=Json::str(name);styles[L"style_sets"].arr.push_back(set);}
 write(folder()+L"\\style-sets.json",styles);
 auto snapshot=ReadNativeStyleSettingsSnapshot();
 using Result=NativeStyleSaveResult;
 assert(EffectiveNativeTablePresetId()==active);
 assert(SaveNativeStyleSetTablePreset(snapshot,L"TF",L"missing")==Result::InvalidPatch);
 assert(SaveNativeStyleSetTablePreset(snapshot,L"TF",tfId)==Result::Saved);
 assert(SaveNativeStyleSetTablePreset(snapshot,L"일반",active)==Result::Saved);
 assert(NativeTableAutomationPreset().titlePattern==3);
 assert(SelectNativeStyleSet(snapshot,L"TF")==Result::Saved);
 assert(NativeTableAutomationPreset().titlePattern==-1);
 NativePreset oneShot;
 assert(ReadNativeTablePreset(active,oneShot)&&oneShot.titlePattern==3);
 assert(EffectiveNativeTablePresetId()==tfId&&ActiveNativePreset().titlePattern==3);
 SetWindowTextW(patternUi.presetName,L"TF 보고서 수정");
 save(patternUi);
 const auto entries=NativeTablePresetEntries();
 assert(entries.size()==2);
 assert(std::any_of(entries.begin(),entries.end(),[&](const NativeTablePresetEntry& entry){
  return entry.id==tfId&&entry.name==L"TF 보고서 수정";
 }));
 assert(ChangeNativeStyleSet(snapshot,NativeStyleSetOperation::Rename,L"TF",L"TF 최종")==Result::Saved);
 assert(LoadNativeStyleSet().tablePresetId==tfId);
 assert(NativeStyleSetsUsingTablePreset(tfId)==std::vector<std::wstring>{L"TF 최종"});
 selectPreset(active);
 patternUi.draftLibrary[L"presets"].obj.erase(tfId);
 bool linkedDeletionRejected=false;
 try{save(patternUi);}catch(const std::wstring&){linkedDeletionRejected=true;}
 assert(linkedDeletionRejected&&NativeTablePresetEntries().size()==2);
 assert(SaveNativeStyleSetTablePreset(snapshot,L"TF 최종",{})==Result::Saved);
 assert(NativeTableAutomationPreset().titlePattern==3);
 save(patternUi);
 assert(!ReadNativeTablePreset(tfId,oneShot));

 SendMessageW(window,WM_COMMAND,MAKEWPARAM(newPresetId,BN_CLICKED),0);
 const auto unsavedId=patternUi.presetId;
 SendMessageW(window,WM_COMMAND,MAKEWPARAM(globalPresetId,BN_CLICKED),0);
 assert(patternUi.draftLibrary.get(L"active").text()==unsavedId);
 SendMessageW(window,WM_CLOSE,0,0);
 assert(!ReadNativeTablePreset(unsavedId,oneShot)&&EffectiveNativeTablePresetId()==active);
 assert(extract().titlePattern==3);
 UnregisterClassW(testClass.lpszClassName,testClass.hInstance);

 for(int i=0;i<2;i++){
  std::thread closer([]{for(int k=0;k<100;k++){HWND h=FindWindowW(L"BUFSNativePresets",NULL);if(h){PostMessage(h,WM_CLOSE,0,0);return;}Sleep(20);}});
  ManageNativePresets(NULL);closer.join();
  WNDCLASSW wc={};assert(!GetClassInfoW(GetModuleHandle(NULL),L"BUFSNativePresets",&wc));
 }
 std::cout<<"Table preset editing, style links, fallback, one-shot selection, pattern settings and modal cleanup OK\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
