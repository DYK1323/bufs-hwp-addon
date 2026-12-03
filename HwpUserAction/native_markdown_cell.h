#pragma once
#include <regex>
#include <string>

inline std::wstring NormalizeNativeMarkdownCell(std::wstring cell) {
 cell=std::regex_replace(cell,std::wregex(L"<br\\s*/?>",std::regex::icase),L"\r\n");
 size_t pos=0;
 while((pos=cell.find(L"\\n",pos))!=std::wstring::npos){cell.replace(pos,2,L"\r\n");pos+=2;}
 return cell;
}
