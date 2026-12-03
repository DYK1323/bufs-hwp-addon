#pragma once
#include <string>
#include <vector>
#include <regex>
#include <cwctype>

inline std::wstring NativeCleanLineBreaks(std::wstring text){
 text=std::regex_replace(text,std::wregex(L"\\r\\n|\\r"),L"\n");
 text=std::regex_replace(text,std::wregex(L"[ \\t]+\\n"),L"\n");
 text=std::regex_replace(text,std::wregex(L"\\n[ \\t]+"),L"\n");
 std::vector<std::wstring> lines;size_t at=0;
 for(;;){size_t end=text.find(L'\n',at);std::wstring line=text.substr(at,end==std::wstring::npos?end:end-at);
  size_t first=0,last=line.size();while(first<last&&iswspace(line[first]))++first;while(last>first&&iswspace(line[last-1]))--last;
  line=std::regex_replace(line.substr(first,last-first),std::wregex(L"[ \\t]+"),L" ");
  if(lines.empty())lines.push_back(line);else{
   std::wstring& previous=lines.back();
   bool keep=previous.empty()||line.empty()||previous.back()==L':'||previous.back()==L'：';
   if(!keep){wchar_t c=line.front();keep=(c>=L'①'&&c<=L'⑳')||std::wstring(L"•ㆍ-–—*").find(c)!=std::wstring::npos;
    if(!keep){size_t p=c==L'('?1:0;size_t begin=p;while(p<line.size()&&line[p]>=L'0'&&line[p]<=L'9')++p;
     keep=p>begin&&p<line.size()&&(line[p]==L')'||line[p]==L'.');}
    if(!keep&&line.size()>1&&line[1]==L')')keep=(c>=L'가'&&c<=L'힣')||(c>=L'A'&&c<=L'Z')||(c>=L'a'&&c<=L'z');
   }
   if(keep)lines.push_back(line);else{wchar_t c=previous.back(),n=line.front();bool word=(c>=L'가'&&c<=L'힣')||(c>=L'A'&&c<=L'Z')||(c>=L'a'&&c<=L'z')||(c>=L'0'&&c<=L'9');
    if(!(word&&std::wstring(L",.;:!?)").find(n)!=std::wstring::npos))previous+=L' ';previous+=line;}
  }
  if(end==std::wstring::npos)break;at=end+1;
 }
 std::wstring result;for(size_t i=0;i<lines.size();++i){if(i)result+=L'\n';result+=lines[i];}
 result=std::regex_replace(result,std::wregex(L"[ \\t]{2,}"),L" ");
 return std::regex_replace(result,std::wregex(L"\\n{3,}"),L"\n\n");
}
