namespace {
bool pictureCellSize(CHwpObject& hwp, long& width, long& height) {
 try {
  CDHwpParameterSet root(hwp.get_CellShape());
  if (root.m_lpDispatch) {
   CDHwpParameterSet cell;
   if (tabChild(root,L"Cell",cell)) { width=tabRead(cell,L"Width"); height=tabRead(cell,L"Height"); }
   if (width<=0 || height<=0) { width=tabRead(root,L"Width"); height=tabRead(root,L"Height"); }
   if (width>0 && height>0) return true;
  }
 } catch(CException* e) { e->Delete(); }
 try {
  CHAction actions(hwp.get_HAction()); CHParameterSet params(hwp.get_HParameterSet());
  CHShapeObject shape(params.get_HShapeObject()); CDHwpParameterSet set(shape.get_HSet()), cell;
  if(actions.GetDefault(L"TablePropertyDialog",set) && tabChild(set,L"ShapeTableCell",cell)) {
   width=tabRead(cell,L"Width"); height=tabRead(cell,L"Height");
   return width>0 && height>0;
  }
 } catch(CException* e) { e->Delete(); }
 return false;
}
}
bool pictureFit(CHwpObject& hwp, LPDISPATCH selected, bool showMessage) {
 CComPtr<IDispatch> original;
 try {
  if(selected) selected->AddRef();
  CDHwpCtrlCode ctrl(selected);
  if(!ctrl.m_lpDispatch) throw std::runtime_error("picture required");
  CStringW id=ctrl.get_CtrlID(), desc=ctrl.get_UserDesc(); id.MakeLower(); desc.MakeLower();
  if(id!=L"$pic" && id!=L"pic" && id!=L"pict" && id!=L"img" && desc.Find(L"picture")<0 && desc.Find(L"image")<0 && desc.Find(L"\uadf8\ub9bc")<0) throw std::runtime_error("picture required");
  CDHwpParameterSet props(ctrl.get_Properties());
  if(!props.m_lpDispatch) throw std::runtime_error("properties unavailable");
  long width=tabRead(props,L"Width"), height=tabRead(props,L"Height");
  if(width<=0 || height<=0) throw std::runtime_error("invalid picture size");
  original.Attach(hwp.GetPosBySet());
  CComPtr<IDispatch> anchor; anchor.Attach(ctrl.GetAnchorPos(0));
  if(!original || !anchor || !hwp.SetPosBySet(anchor)) throw std::runtime_error("anchor unavailable");
  long boxWidth=0, boxHeight=0;
  bool inCell=false;
  try { inCell=batchInTable(hwp); } catch(CException* e) { e->Delete(); } catch(...) {}
  if(inCell) {
   if(!pictureCellSize(hwp,boxWidth,boxHeight)) throw std::runtime_error("cell unavailable");
   boxWidth-=1020; boxHeight-=282;
  } else {
   CHAction actions(hwp.get_HAction()); CHParameterSet params(hwp.get_HParameterSet());
   CHSecDef sec(params.get_HSecDef()); CDHwpParameterSet set(sec.get_HSet());
   actions.GetDefault(L"PageSetup",set);
   CHPageDef page(sec.get_PageDef()); if(!page.m_lpDispatch) throw std::runtime_error("page unavailable");
   boxWidth=page.get_PaperWidth()-page.get_LeftMargin()-page.get_RightMargin()-page.get_GutterLen();
   boxHeight=page.get_PaperHeight()-page.get_TopMargin()-page.get_BottomMargin()-page.get_HeaderLen()-page.get_FooterLen();
  }
  bool restored=hwp.SetPosBySet(original)!=FALSE; original.Release();
  if(!restored || boxWidth<=0 || boxHeight<=0) throw std::runtime_error("fit box unavailable");
  double scale=(std::min)((double)boxWidth/width,(double)boxHeight/height);
  COleVariant newWidth((long)(width*scale+0.5)), newHeight((long)(height*scale+0.5));
  COleVariant zero((long)0), widthRel((long)4), heightRel((long)2);
  props.SetItem(L"ProtectSize",zero);
  if(inCell) { props.SetItem(L"WidthRelTo",widthRel); props.SetItem(L"HeightRelTo",heightRel); }
  props.SetItem(L"Width",newWidth); props.SetItem(L"Height",newHeight); ctrl.put_Properties(props);
  return TRUE;
 } catch(CException* e) { e->Delete(); } catch(...) {}
 if(original) { try { hwp.SetPosBySet(original); } catch(CException* e) { e->Delete(); } catch(...) {} }
 if(showMessage) MessageBoxW(GetForegroundWindow(),L"그림을 선택했는지 확인해 주세요. 셀 또는 쪽의 크기를 읽지 못한 경우에도 적용되지 않습니다.",L"그림 크기 맞춤",MB_OK|MB_ICONWARNING);
 return FALSE;
}
BOOL OnPictureFit(CHwpObject& hwp) {
 try { CComPtr<IDispatch> selected; selected.Attach(hwp.get_CurSelectedCtrl()); return pictureFit(hwp,selected,true); }
 catch(CException* e) { e->Delete(); } catch(...) {}
 MessageBoxW(GetForegroundWindow(),L"선택한 그림을 읽지 못했습니다.",L"그림 크기 맞춤",MB_OK|MB_ICONWARNING); return FALSE;
}
namespace {
bool pictureToggleInline(CHwpObject& hwp, bool enable) {
 CHAction actions(hwp.get_HAction()); CHParameterSet params(hwp.get_HParameterSet());
 CHShapeObject shape(params.get_HShapeObject()); CDHwpParameterSet set(shape.get_HSet());
 if(!actions.GetDefault(L"ShapeObjTreatAsChar",set)) return false;
 shape.put_TreatAsChar(enable ? 0 : 1);
 return actions.Execute(L"ShapeObjTreatAsChar",set)!=FALSE;
}
BOOL pictureRotate(CHwpObject& hwp, bool clockwise) {
 bool unpinned=false, rotated=false;
 try {
  CDHwpCtrlCode ctrl(hwp.get_CurSelectedCtrl());
  if(!ctrl.m_lpDispatch) throw std::runtime_error("picture required");
  CStringW id=ctrl.get_CtrlID(), desc=ctrl.get_UserDesc(); id.MakeLower(); desc.MakeLower();
  if(id!=L"$pic" && id!=L"pic" && id!=L"pict" && id!=L"img" && desc.Find(L"picture")<0 && desc.Find(L"image")<0 && desc.Find(L"\uadf8\ub9bc")<0) throw std::runtime_error("picture required");
  CDHwpParameterSet props(ctrl.get_Properties());
  if(!props.m_lpDispatch) throw std::runtime_error("properties unavailable");
  CComPtr<IDispatch> originalAnchor; originalAnchor.Attach(ctrl.GetAnchorPos(0));
  if(!originalAnchor) throw std::runtime_error("anchor unavailable");
  const bool wasInline=tabRead(props,L"TreatAsChar")!=0;
  const wchar_t* placementNames[]={L"VertRelTo",L"VertAlign",L"VertOffset",L"HorzRelTo",L"HorzAlign",L"HorzOffset"};
  std::vector<COleVariant> placement;
  if(!wasInline) for(int i=0;i<6;++i) placement.push_back(COleVariant(props.Item(placementNames[i])));
  if(wasInline) {
   if(!pictureToggleInline(hwp,false)) throw std::runtime_error("unpin failed");
   unpinned=true;
  }
  rotated=batchRun(hwp,clockwise ? L"ShapeObjRightAngleRotater" : L"ShapeObjRightAngleRotaterAnticlockwise");
  if(rotated) {
   CComPtr<IDispatch> newAnchor; newAnchor.Attach(ctrl.GetAnchorPos(0));
   if(!newAnchor) throw std::runtime_error("anchor unavailable");
   originalAnchor.p->AddRef(); CDHwpParameterSet before(originalAnchor);
   newAnchor.p->AddRef(); CDHwpParameterSet after(newAnchor);
   if(tabRead(before,L"List")!=tabRead(after,L"List") || tabRead(before,L"Para")!=tabRead(after,L"Para") || tabRead(before,L"Pos")!=tabRead(after,L"Pos")) {
    struct ClipboardRestore { CComPtr<IDataObject> data; bool saved=false; ~ClipboardRestore(){if(saved) OleSetClipboard(data);} } clipboard;
    if(FAILED(OleGetClipboard(&clipboard.data))) throw std::runtime_error("clipboard unavailable");
    clipboard.saved=true;
    CComPtr<IDispatch> previous=ctrl.m_lpDispatch;
    if(!batchRun(hwp,L"Copy")) throw std::runtime_error("copy failed");
    if(!hwp.SetPosBySet(originalAnchor) || !batchRun(hwp,L"Paste")) throw std::runtime_error("paste failed");
    if(!batchRun(hwp,L"SelectCtrlReverse")) throw std::runtime_error("selection failed");
    CComPtr<IDispatch> pasted; pasted.Attach(hwp.get_CurSelectedCtrl());
    if(!pasted || pasted==previous) throw std::runtime_error("selection unavailable");
    CDHwpCtrlCode newCtrl; pasted.p->AddRef(); newCtrl.AttachDispatch(pasted);
    CComPtr<IDispatch> pastedAnchor; pastedAnchor.Attach(newCtrl.GetAnchorPos(0));
    if(!pastedAnchor) throw std::runtime_error("new anchor unavailable");
    pastedAnchor.p->AddRef(); CDHwpParameterSet placed(pastedAnchor);
    if(tabRead(before,L"List")!=tabRead(placed,L"List") || tabRead(before,L"Para")!=tabRead(placed,L"Para")) throw std::runtime_error("new anchor mismatch");
    if(!hwp.DeleteCtrl(previous)) throw std::runtime_error("original delete failed");
    ctrl.ReleaseDispatch(); ctrl.AttachDispatch(pasted.Detach());
   }
  }
  if(unpinned) { if(!pictureToggleInline(hwp,true)) throw std::runtime_error("restore failed"); unpinned=false; }
  if(!rotated) throw std::runtime_error("rotate failed");
  bool fit=pictureFit(hwp,ctrl.m_lpDispatch,false);
  if(!wasInline) {
   CDHwpParameterSet updated(ctrl.get_Properties());
   if(!updated.m_lpDispatch) throw std::runtime_error("placement unavailable");
   for(int i=0;i<6;++i) updated.SetItem(placementNames[i],placement[i]);
   ctrl.put_Properties(updated);
  }
  if(fit) return TRUE;
  MessageBoxW(GetForegroundWindow(),L"그림은 회전했지만 크기를 맞추지 못했습니다.",L"그림 회전",MB_OK|MB_ICONWARNING);
  return FALSE;
 } catch(CException* e) { e->Delete(); } catch(...) {}
 if(unpinned) { try { pictureToggleInline(hwp,true); } catch(CException* e) { e->Delete(); } catch(...) {} }
 MessageBoxW(GetForegroundWindow(),rotated ? L"그림은 회전했지만 원래 위치 또는 배치 상태를 복원하지 못했습니다. 필요한 경우 실행 취소해 주세요." : L"선택한 그림을 회전하지 못했습니다.",L"그림 회전",MB_OK|MB_ICONWARNING);
 return FALSE;
}
}
BOOL OnPictureLeft(CHwpObject& hwp) { return pictureRotate(hwp,false); }
BOOL OnPictureRight(CHwpObject& hwp) { return pictureRotate(hwp,true); }
