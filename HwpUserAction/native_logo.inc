#include <gdiplus.h>
#pragma comment(lib,"gdiplus.lib")
namespace {
struct LogoDialog { std::wstring path; double height=12.0; bool accepted=false; HWND heightText=nullptr; std::vector<std::wstring> paths; std::vector<HWND> buttons; int scroll=0; };
std::wstring logoDir(){wchar_t b[32768];DWORD n=GetEnvironmentVariableW(L"APPDATA",b,32768);if(!n||n>=32768)throw std::runtime_error("APPDATA unavailable");std::wstring root=std::wstring(b)+L"\\BUFS-HWP-Editor";if(!CreateDirectoryW(root.c_str(),nullptr)&&GetLastError()!=ERROR_ALREADY_EXISTS)throw std::runtime_error("settings directory");root+=L"\\logos";if(!CreateDirectoryW(root.c_str(),nullptr)&&GetLastError()!=ERROR_ALREADY_EXISTS)throw std::runtime_error("logo directory");return root;}
std::wstring logoLabel(const std::wstring& path){size_t pos=path.find_last_of(L"\\/");std::wstring name=path.substr(pos==std::wstring::npos?0:pos+1);if(!name.empty()&&name[0]==L'{'&&(pos=name.find(L"}_"))!=std::wstring::npos)name=name.substr(pos+2);return name;}
bool logoInstallDefault(const std::wstring& dir,int id,const wchar_t* name){
 std::wstring path=dir+L"\\"+name;
 HANDLE f=CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
 if(f==INVALID_HANDLE_VALUE)return GetLastError()==ERROR_FILE_EXISTS;
 HMODULE module=AfxGetResourceHandle();HRSRC resource=FindResourceW(module,MAKEINTRESOURCEW(id),RT_RCDATA);
 HGLOBAL data=resource?LoadResource(module,resource):nullptr;DWORD size=resource?SizeofResource(module,resource):0;void* bytes=data?LockResource(data):nullptr;DWORD written=0;
 bool ok=bytes&&size&&WriteFile(f,bytes,size,&written,nullptr)&&written==size;CloseHandle(f);if(!ok)DeleteFileW(path.c_str());return ok;
}
void logoCollect(LogoDialog& d,const std::wstring& dir){WIN32_FIND_DATAW data;HANDLE h=FindFirstFileW((dir+L"\\*").c_str(),&data);if(h!=INVALID_HANDLE_VALUE){do{if(data.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)continue;std::wstring name=data.cFileName;size_t dot=name.find_last_of(L'.');if(dot==std::wstring::npos)continue;std::wstring ext=name.substr(dot);if(_wcsicmp(ext.c_str(),L".png")&&_wcsicmp(ext.c_str(),L".jpg")&&_wcsicmp(ext.c_str(),L".jpeg")&&_wcsicmp(ext.c_str(),L".bmp"))continue;d.paths.push_back(dir+L"\\"+name);}while(FindNextFileW(h,&data));FindClose(h);}std::sort(d.paths.begin(),d.paths.end());}
LRESULT CALLBACK logoDialogProc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
 LogoDialog* d=(LogoDialog*)GetWindowLongPtrW(w,GWLP_USERDATA);
 if(msg==WM_NCCREATE){d=(LogoDialog*)((CREATESTRUCTW*)lp)->lpCreateParams;SetWindowLongPtrW(w,GWLP_USERDATA,(LONG_PTR)d);}
 if(msg==WM_CREATE){
  comparisonControl(w,L"STATIC",L"높이 (mm)",0,14,18,80,22);
  wchar_t buf[40];swprintf_s(buf,L"%g",d->height);d->heightText=comparisonControl(w,L"EDIT",buf,WS_BORDER|WS_TABSTOP|ES_AUTOHSCROLL,90,14,90,24);
  comparisonControl(w,L"BUTTON",L"이미지 추가…",WS_TABSTOP,298,13,100,26,101);
  comparisonControl(w,L"BUTTON",L"닫기",WS_TABSTOP,408,13,75,26,IDCANCEL);
  comparisonControl(w,L"STATIC",L"로고를 클릭하면 현재 커서 위치에 삽입합니다.",0,14,50,450,20);
  for(size_t i=0;i<d->paths.size();++i){int row=(int)i/3,col=(int)i%3;HWND b=comparisonControl(w,L"BUTTON",L"",BS_OWNERDRAW|WS_TABSTOP,14+col*158,76+row*100,148,92,2000+(int)i);d->buttons.push_back(b);}
  {int rows=((int)d->paths.size()+2)/3;SCROLLINFO si={sizeof(si),SIF_RANGE|SIF_PAGE|SIF_POS,0,(std::max)(0,rows*100-1),250,0,0};SetScrollInfo(w,SB_VERT,&si,TRUE);}return 0;
 }
 if(msg==WM_DRAWITEM&&d&&wp>=2000&&wp<2000+d->paths.size()){
  DRAWITEMSTRUCT* item=(DRAWITEMSTRUCT*)lp;FillRect(item->hDC,&item->rcItem,GetSysColorBrush(COLOR_WINDOW));FrameRect(item->hDC,&item->rcItem,GetSysColorBrush(COLOR_3DSHADOW));
  Gdiplus::GdiplusStartupInput input;ULONG_PTR token=0;if(Gdiplus::GdiplusStartup(&token,&input,nullptr)==Gdiplus::Ok){{Gdiplus::Bitmap image(d->paths[wp-2000].c_str(),FALSE);if(image.GetLastStatus()==Gdiplus::Ok&&image.GetWidth()&&image.GetHeight()){Gdiplus::Graphics graphics(item->hDC);graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);double scale=(std::min)(132.0/image.GetWidth(),60.0/image.GetHeight());int iw=(int)(image.GetWidth()*scale),ih=(int)(image.GetHeight()*scale);graphics.DrawImage(&image,(148-iw)/2,4+(60-ih)/2,iw,ih);}}Gdiplus::GdiplusShutdown(token);}
  RECT label={3,67,145,88};SetBkMode(item->hDC,TRANSPARENT);DrawTextW(item->hDC,logoLabel(d->paths[wp-2000]).c_str(),-1,&label,DT_CENTER|DT_SINGLELINE|DT_END_ELLIPSIS|DT_VCENTER);if(item->itemState&ODS_FOCUS)DrawFocusRect(item->hDC,&item->rcItem);return TRUE;
 }
 if(msg==WM_VSCROLL&&d){SCROLLINFO si={sizeof(si),SIF_ALL};GetScrollInfo(w,SB_VERT,&si);int pos=si.nPos;switch(LOWORD(wp)){case SB_LINEUP:pos-=100;break;case SB_LINEDOWN:pos+=100;break;case SB_PAGEUP:pos-=200;break;case SB_PAGEDOWN:pos+=200;break;case SB_THUMBTRACK:pos=si.nTrackPos;break;default:return 0;}pos=(std::max)(0,(std::min)(pos,(std::max)(0,si.nMax-(int)si.nPage+1)));si.fMask=SIF_POS;si.nPos=pos;SetScrollInfo(w,SB_VERT,&si,TRUE);d->scroll=pos;for(size_t i=0;i<d->buttons.size();++i){int y=76+(int)(i/3)*100-pos;SetWindowPos(d->buttons[i],nullptr,14+(int)(i%3)*158,y,0,0,SWP_NOSIZE|SWP_NOZORDER);ShowWindow(d->buttons[i],y>=76&&y+92<=326?SW_SHOW:SW_HIDE);}return 0;}
 if(msg==WM_COMMAND&&d){int id=LOWORD(wp);
  if(id==101){wchar_t path[32768]={};OPENFILENAMEW f={sizeof(f)};f.hwndOwner=w;f.lpstrFilter=L"이미지 파일 (*.png;*.jpg;*.jpeg;*.bmp)\0*.png;*.jpg;*.jpeg;*.bmp\0\0";f.lpstrFile=path;f.nMaxFile=32768;f.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;f.lpstrTitle=L"로고 이미지 선택";if(GetOpenFileNameW(&f)){d->path=path;SendMessageW(w,WM_COMMAND,IDOK,0);}return 0;}
  if(id>=2000&&(size_t)(id-2000)<d->paths.size()){d->path=d->paths[id-2000];SendMessageW(w,WM_COMMAND,IDOK,0);return 0;}
  if(id==IDOK){wchar_t s[64];GetWindowTextW(d->heightText,s,64);wchar_t* end=nullptr;double value=wcstod(s,&end);while(end&&iswspace(*end))++end;if(d->path.empty()||end==s||!end||*end||!std::isfinite(value)||value<=0||value>500){MessageBoxW(w,L"이미지 파일과 0보다 크고 500 이하인 높이를 입력하세요.",L"로고 삽입",MB_OK|MB_ICONWARNING);return 0;}d->height=value;d->accepted=true;DestroyWindow(w);return 0;}
  if(id==IDCANCEL){DestroyWindow(w);return 0;}
 }
 if(msg==WM_CLOSE){DestroyWindow(w);return 0;}return DefWindowProcW(w,msg,wp,lp);
}
bool logoDialog(HWND owner,LogoDialog& state){
 WNDCLASSW wc={};wc.lpfnWndProc=logoDialogProc;wc.hInstance=AfxGetInstanceHandle();wc.lpszClassName=L"BufsLogoDialogV1";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hbrBackground=(HBRUSH)(COLOR_BTNFACE+1);if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return false;
 HWND w=CreateWindowExW(WS_EX_DLGMODALFRAME,wc.lpszClassName,L"로고 삽입",WS_CAPTION|WS_SYSMENU|WS_POPUP|WS_VISIBLE|WS_VSCROLL,CW_USEDEFAULT,CW_USEDEFAULT,520,390,owner,nullptr,wc.hInstance,&state);if(!w)return false;
 if(owner)EnableWindow(owner,FALSE);MSG msg;while(IsWindow(w)){BOOL r=GetMessageW(&msg,nullptr,0,0);if(r<=0){if(r==0)PostQuitMessage((int)msg.wParam);break;}if(!IsDialogMessageW(w,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}}if(owner){EnableWindow(owner,TRUE);SetForegroundWindow(owner);}return state.accepted;
}
}
BOOL OnInsertLogo(CHwpObject& hwp){
 try{
  std::wstring dir=logoDir(),ini=dir+L"\\settings.ini";
  if(!logoInstallDefault(dir,IDR_LOGO_HORIZONTAL,L"BUFS 가로형.png")||!logoInstallDefault(dir,IDR_LOGO_COLOR,L"BUFS 블록형 컬러.png")||!logoInstallDefault(dir,IDR_LOGO_BLACK,L"BUFS 블록형 흑백.png"))throw std::runtime_error("default logos unavailable");
  wchar_t path[32768]={},height[64]={};GetPrivateProfileStringW(L"logo",L"path",L"",path,32768,ini.c_str());GetPrivateProfileStringW(L"logo",L"height",L"12",height,64,ini.c_str());
  LogoDialog d;d.path=path;logoCollect(d,dir);wchar_t* end=nullptr;double saved=wcstod(height,&end);if(end!=height&&std::isfinite(saved)&&saved>0&&saved<=500)d.height=saved;
  if(!logoDialog(GetForegroundWindow(),d))return TRUE;
  Gdiplus::GdiplusStartupInput input;ULONG_PTR token=0;if(Gdiplus::GdiplusStartup(&token,&input,nullptr)!=Gdiplus::Ok)throw std::runtime_error("image init");UINT width=0,high=0;{Gdiplus::Bitmap image(d.path.c_str(),FALSE);if(image.GetLastStatus()==Gdiplus::Ok){width=image.GetWidth();high=image.GetHeight();}}Gdiplus::GdiplusShutdown(token);if(!width||!high)throw std::runtime_error("invalid image");
  std::wstring selected=d.path;std::wstring prefix=dir+L"\\";if(_wcsnicmp(selected.c_str(),prefix.c_str(),prefix.size())!=0){GUID guid;if(FAILED(CoCreateGuid(&guid)))throw std::runtime_error("image name");wchar_t name[64];StringFromGUID2(guid,name,64);size_t pos=selected.find_last_of(L"\\/");std::wstring filename=selected.substr(pos==std::wstring::npos?0:pos+1);std::wstring copy=prefix+name+L"_"+filename;if(!CopyFileW(selected.c_str(),copy.c_str(),TRUE))throw std::runtime_error("image copy");selected=copy;}
  COleVariant embedded(VARIANT_TRUE,VT_BOOL),size((long)1),reverse(VARIANT_FALSE,VT_BOOL),watermark(VARIANT_FALSE,VT_BOOL),effect((long)0),w(d.height*(double)width/(double)high),h(d.height);
  CComPtr<IDispatch> inserted;inserted.Attach(hwp.InsertPicture(selected.c_str(),embedded,size,reverse,watermark,effect,w,h));if(!inserted)throw std::runtime_error("insert failed");
  wchar_t hs[64];swprintf_s(hs,L"%.6g",d.height);if(!WritePrivateProfileStringW(L"logo",L"path",selected.c_str(),ini.c_str())||!WritePrivateProfileStringW(L"logo",L"height",hs,ini.c_str()))MessageBoxW(GetForegroundWindow(),L"로고는 삽입됐지만 설정을 저장하지 못했습니다.",L"로고 삽입",MB_OK|MB_ICONWARNING);
  return TRUE;
 }catch(CException* e){e->Delete();}catch(...){}MessageBoxW(GetForegroundWindow(),L"로고 이미지를 읽거나 삽입하지 못했습니다. 이미지 파일과 삽입 위치를 확인하세요.",L"로고 삽입",MB_OK|MB_ICONWARNING);return FALSE;
}
