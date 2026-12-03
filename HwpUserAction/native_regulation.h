#pragma once
#include <string>
#include <vector>
#include <cwctype>

struct RegulationEdit { size_t start, end; std::wstring value; };
inline bool RegulationEdits(const std::wstring& text, std::vector<RegulationEdit>& edits) {
 edits.clear(); size_t first=0,last=text.size();
 while(first<last && iswspace(text[first])) ++first;
 while(last>first && iswspace(text[last-1])) --last;
 if(first==last) return false;
 const bool open=text[first]==L'\uff62'||text[first]==L'\u300c';
 const bool close=text[last-1]==L'\uff63'||text[last-1]==L'\u300d';
 if(last-first<=(size_t)open+(size_t)close) return false;
 if(!close) edits.push_back({last,last,L"\uff63"});
 else if(text[last-1]!=L'\uff63') edits.push_back({last-1,last,L"\uff63"});
 if(!open) edits.push_back({first,first,L"\uff62"});
 else if(text[first]!=L'\uff62') edits.push_back({first,first+1,L"\uff62"});
 return true;
}
