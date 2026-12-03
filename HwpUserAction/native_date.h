#pragma once
#include <string>
#include <vector>
#include <regex>
#include <algorithm>

enum class NativeDateMode { Korean, Dot, Padded, AddWeekday, RemoveWeekday };
struct NativeDateEdit { size_t start, length; std::wstring value; };

inline bool NativeValidDate(int y,int m,int d){
 if(y<1||y>9999||m<1||m>12||d<1)return false;
 const int days[]={31,28,31,30,31,30,31,31,30,31,30,31};
 return d<=days[m-1]+(m==2&&y%4==0&&(y%100!=0||y%400==0)?1:0);
}
inline std::wstring NativeDateFormatted(int y,int m,int d,NativeDateMode mode){
 wchar_t text[40];
 if(mode==NativeDateMode::Korean)swprintf_s(text,L"%d년 %d월 %d일",y,m,d);
 else if(mode==NativeDateMode::Padded)swprintf_s(text,L"%d. %02d. %02d.",y,m,d);
 else swprintf_s(text,L"%d. %d. %d.",y,m,d);
 return text;
}
inline wchar_t NativeWeekday(int y,int m,int d){
 static const int t[]={0,3,2,5,0,3,5,1,4,6,2,4};
 if(m<3)--y;int day=(y+y/4-y/100+y/400+t[m-1]+d)%7;
 return L"일월화수목금토"[day];
}
inline bool NativeDigit(wchar_t c){return c>=L'0'&&c<=L'9';}
inline std::vector<NativeDateEdit> NativeDateEdits(const std::wstring& text,NativeDateMode mode){
 std::vector<NativeDateEdit> edits;
 if(mode==NativeDateMode::RemoveWeekday){
  std::wregex re(L"\\s*\\([월화수목금토일]\\)");
  for(std::wsregex_iterator i(text.begin(),text.end(),re),e;i!=e;++i)edits.push_back({(size_t)i->position(),(size_t)i->length(),L""});
  return edits;
 }
 std::wregex re(L"([0-9]{4})(?:\\s*년\\s*|\\s*\\.\\s*|\\s*-\\s*)([0-9]{1,2})(?:\\s*월\\s*|\\s*\\.\\s*|\\s*-\\s*)([0-9]{1,2})(?:\\s*일|\\s*\\.)?");
 for(std::wsregex_iterator i(text.begin(),text.end(),re),e;i!=e;++i){
  size_t start=i->position(),end=start+i->length();
  if(start&&NativeDigit(text[start-1]))continue;
  if(end<text.size()&&(NativeDigit(text[end])||text[end]==L'%'||text[end]==L'점'))continue;
  int y=std::stoi((*i)[1]),m=std::stoi((*i)[2]),d=std::stoi((*i)[3]);if(!NativeValidDate(y,m,d))continue;
  std::wstring replacement;
  if(mode==NativeDateMode::AddWeekday){
   size_t p=end;while(p<text.size()&&iswspace(text[p]))++p;
   if(p+2<text.size()&&text[p]==L'('&&std::wstring(L"월화수목금토일").find(text[p+1])!=std::wstring::npos&&text[p+2]==L')')end=p+3;
   replacement=i->str()+L"("+NativeWeekday(y,m,d)+L")";
  }else replacement=NativeDateFormatted(y,m,d,mode);
  if(text.substr(start,end-start)!=replacement)edits.push_back({start,end-start,replacement});
 }
 if(mode==NativeDateMode::AddWeekday)return edits;
 std::wregex compact(L"[0-9]{8}|[0-9]{6}");
 for(std::wsregex_iterator i(text.begin(),text.end(),compact),e;i!=e;++i){
  size_t start=i->position(),end=start+i->length();
  auto forbidden=[](wchar_t c){return NativeDigit(c)||c==L','||c==L'.'||c==L'-';};
  if((start&&forbidden(text[start-1]))||(end<text.size()&&forbidden(text[end])))continue;
  bool overlap=false;for(const auto& edit:edits)if(start<edit.start+edit.length&&end>edit.start){overlap=true;break;}if(overlap)continue;
  std::wstring value=i->str();bool shortYear=value.size()==6;int y=std::stoi(value.substr(0,shortYear?2:4));
  if(shortYear)y+=y<=49?2000:1900;size_t offset=shortYear?2:4;
  int m=std::stoi(value.substr(offset,2)),d=std::stoi(value.substr(offset+2,2));if(!NativeValidDate(y,m,d))continue;
  edits.push_back({start,end-start,NativeDateFormatted(y,m,d,mode)});
 }
 std::sort(edits.begin(),edits.end(),[](const NativeDateEdit& a,const NativeDateEdit& b){return a.start<b.start;});return edits;
}
