#pragma once

#include <algorithm>
#include <cwctype>
#include <limits>
#include <string>
#include <vector>

// Parse one complete, rectangular HTML table into plain-text cells. Unsupported
// structures fail before the caller modifies the document.
namespace native_html_table {
inline bool space(wchar_t c) { return std::iswspace(c) != 0; }
inline std::wstring lower(std::wstring s) {
 for (auto& c : s) c = static_cast<wchar_t>(std::towlower(c));
 return s;
}
inline std::wstring trim(const std::wstring& s) {
 size_t a = 0, b = s.size(); while (a < b && space(s[a])) ++a; while (b > a && space(s[b-1])) --b;
 return s.substr(a, b-a);
}
inline bool nameChar(wchar_t c) { return (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9') || c == L'-' || c == L'_' || c == L':'; }
struct Tag { std::wstring name; bool close=false, self=false; size_t rowspan=1,colspan=1; bool hasRowspan=false,hasColspan=false; };
inline bool tag(const std::wstring& s, size_t& p, Tag& result) {
 if (p >= s.size() || s[p++] != L'<') return false;
 if (p < s.size() && s[p] == L'/') { result.close=true; ++p; }
 size_t begin=p; while (p < s.size() && nameChar(s[p])) ++p;
 if (begin == p) return false; result.name=lower(s.substr(begin,p-begin));
 while (p < s.size()) {
  while (p < s.size() && space(s[p])) ++p;
  if (p >= s.size()) return false;
  if (s[p] == L'>') { ++p; return true; }
  if (s[p] == L'/' && p+1 < s.size() && s[p+1] == L'>') { if(result.close)return false; p+=2; result.self=true; return true; }
  if (result.close) return false;
  begin=p; while (p < s.size() && nameChar(s[p])) ++p;
  if (begin==p) return false;
  std::wstring attr=lower(s.substr(begin,p-begin));
  while (p < s.size() && space(s[p])) ++p;
  std::wstring value;
  if (p < s.size() && s[p] == L'=') {
   ++p; while (p < s.size() && space(s[p])) ++p;
   if(p>=s.size())return false;
   if(s[p]==L'\'' || s[p]==L'"') { wchar_t quote=s[p++];begin=p;while(p<s.size() && s[p]!=quote)++p;if(p>=s.size())return false;value=s.substr(begin,p-begin);++p; }
   else { begin=p;while(p<s.size()&&!space(s[p])&&s[p]!=L'>'&&s[p]!=L'/')++p;if(begin==p)return false;value=s.substr(begin,p-begin); }
  }
  if (attr==L"rowspan"||attr==L"colspan") {
   if(result.name!=L"td"&&result.name!=L"th")return false;
   bool& present=attr==L"rowspan"?result.hasRowspan:result.hasColspan;
   if(present||value.empty())return false;present=true;
   size_t number=0,limit=attr==L"rowspan"?500:100;
   for(wchar_t c:value){if(c<L'0'||c>L'9'||number>(limit-(c-L'0'))/10)return false;number=number*10+(c-L'0');}
   if(!number||number>limit)return false;
   if(attr==L"rowspan")result.rowspan=number;else result.colspan=number;
  }
 }
 return false;
}
inline bool entity(const std::wstring& s,size_t& p,std::wstring& output) {
 size_t end=s.find(L';',p+1); if(end==std::wstring::npos || end-p>16)return false;
 const auto e=s.substr(p+1,end-p-1); unsigned long n=0;
 if(e==L"amp")n=L'&';else if(e==L"lt")n=L'<';else if(e==L"gt")n=L'>';else if(e==L"quot")n=L'"';else if(e==L"apos"||e==L"#39")n=L'\'';else if(e==L"nbsp")n=L' ';
 else if(e.size()>1&&e[0]==L'#'){
  size_t i=1;unsigned int base=10;if(i<e.size()&&(e[i]==L'x'||e[i]==L'X')){base=16;++i;}if(i==e.size())return false;
  for(;i<e.size();++i){wchar_t c=e[i];unsigned int d;if(c>=L'0'&&c<=L'9')d=c-L'0';else if(c>=L'a'&&c<=L'f')d=c-L'a'+10;else if(c>=L'A'&&c<=L'F')d=c-L'A'+10;else return false;if(d>=base||n>(0x10FFFF-d)/base)return false;n=n*base+d;}
 }else return false;
 if(!n||n>0x10FFFF||(n>=0xD800&&n<=0xDFFF))return false;
 if(sizeof(wchar_t)==2 && n>0xFFFF){n-=0x10000;output.push_back(static_cast<wchar_t>(0xD800+(n>>10)));output.push_back(static_cast<wchar_t>(0xDC00+(n&0x3FF)));}
 else output.push_back(static_cast<wchar_t>(n));
 p=end+1;return true;
}
inline bool inlineName(const std::wstring& n) {
 static const wchar_t* names[]={L"a",L"b",L"strong",L"i",L"em",L"u",L"s",L"strike",L"del",L"span",L"small",L"sup",L"sub",L"code",L"font",L"mark"};
 for(auto name:names)if(n==name)return true;return false;
}
inline bool blockName(const std::wstring& n) { return n==L"p" || n==L"div"; }
inline void blockBreak(std::wstring& s) {
 while(!s.empty() && space(s.back()))s.pop_back();
 if(!s.empty())s+=L"\r\n";
}
}

struct NativeHtmlTableMerge { size_t row=0, col=0, rowspan=1, colspan=1; };

inline bool ParseNativeHtmlTable(const std::wstring& text,std::vector<std::vector<std::wstring>>& rows,
                                 std::vector<NativeHtmlTableMerge>* merges=nullptr) {
 using namespace native_html_table;
 struct Cell { std::wstring text; size_t rowspan, colspan; };
 rows.clear();if(merges)merges->clear();std::vector<std::vector<Cell>> parsed;std::vector<std::wstring> stack;std::wstring cell;size_t p=0,cellRowspan=1,cellColspan=1;bool seen=false,done=false;
 while(p<text.size()){
  if(text[p]!=L'<'){
   if(stack.empty()||!(stack.back()==L"td"||stack.back()==L"th"||inlineName(stack.back())||blockName(stack.back()))) {if(!space(text[p]))return false;++p;continue;}
   if(text[p]==L'&'){
    size_t end=p+1;while(end<text.size()&&!space(text[end])&&text[end]!=L'<'&&text[end]!=L'&'&&text[end]!=L';')++end;
    if(end<text.size()&&text[end]==L';'){if(!entity(text,p,cell))return false;}
    else cell.push_back(text[p++]);
   }else cell.push_back(text[p++]);continue;
  }
  Tag t;if(!tag(text,p,t)||done)return false;
  const std::wstring parent=stack.empty()?L"":stack.back();
  if(t.close){
   if(stack.empty()||stack.back()!=t.name)return false;
   if(t.name==L"td"||t.name==L"th") {if(parsed.empty())return false;parsed.back().push_back({trim(cell),cellRowspan,cellColspan});cell.clear();}
   if(blockName(t.name))blockBreak(cell);
   if(t.name==L"tr"&&(parsed.empty()||(parsed.back().empty()&&!merges)))return false;
   stack.pop_back();if(t.name==L"table")done=true;continue;
  }
  if(t.name==L"table") {if(seen||!stack.empty()||t.self)return false;seen=true;stack.push_back(t.name);}
  else if(t.name==L"thead"||t.name==L"tbody"||t.name==L"tfoot") {if(parent!=L"table"||t.self)return false;stack.push_back(t.name);}
  else if(t.name==L"tr") {if((parent!=L"table"&&parent!=L"thead"&&parent!=L"tbody"&&parent!=L"tfoot")||t.self||parsed.size()>=500)return false;parsed.emplace_back();stack.push_back(t.name);}
  else if(t.name==L"td"||t.name==L"th") {if(parent!=L"tr"||t.self||(!merges&&(t.rowspan!=1||t.colspan!=1)))return false;cell.clear();cellRowspan=t.rowspan;cellColspan=t.colspan;stack.push_back(t.name);}
  else if(blockName(t.name)) {if((parent!=L"td"&&parent!=L"th"&&parent!=L"div")||t.self)return false;blockBreak(cell);stack.push_back(t.name);}
  else if(t.name==L"br") {if(parent!=L"td"&&parent!=L"th"&&!inlineName(parent)&&!blockName(parent))return false;cell+=L"\r\n";}
  else if(inlineName(t.name)) {if(parent!=L"td"&&parent!=L"th"&&!inlineName(parent)&&!blockName(parent))return false;if(!t.self)stack.push_back(t.name);}
  else return false;
 }
 if(!seen||!done||!stack.empty()||parsed.empty()||parsed[0].empty())return false;
 std::vector<std::vector<std::wstring>> grid(parsed.size(),std::vector<std::wstring>(100));
 std::vector<std::vector<bool>> occupied(parsed.size(),std::vector<bool>(100,false));
 std::vector<NativeHtmlTableMerge> found;size_t width=0;
 for(size_t r=0;r<parsed.size();++r){size_t col=0;
  for(const auto& item:parsed[r]){
   while(col<100&&occupied[r][col])++col;
   if(col>=100||item.colspan>100-col||item.rowspan>parsed.size()-r)return false;
   for(size_t y=r;y<r+item.rowspan;++y)for(size_t x=col;x<col+item.colspan;++x)if(occupied[y][x])return false;
   for(size_t y=r;y<r+item.rowspan;++y)for(size_t x=col;x<col+item.colspan;++x)occupied[y][x]=true;
   grid[r][col]=item.text;if(item.rowspan>1||item.colspan>1)found.push_back({r,col,item.rowspan,item.colspan});
   col+=item.colspan;
  }
  for(size_t c=0;c<100;++c)if(occupied[r][c])width=(std::max)(width,c+1);
 }
 if(!width)return false;
 for(size_t r=0;r<parsed.size();++r){for(size_t c=0;c<width;++c)if(!occupied[r][c])return false;grid[r].resize(width);}
 rows.swap(grid);if(merges)merges->swap(found);return true;
}
