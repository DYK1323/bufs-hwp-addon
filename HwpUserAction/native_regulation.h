#pragma once
#include <string>
#include <vector>
#include <cwctype>
#include <cwchar>

struct RegulationEdit { size_t start, end; std::wstring value; };
inline std::wstring RegulationSelectionText(const std::wstring& actual) {
 if(actual.size()<5 || actual[0]!=L'&' || actual[1]!=L'#')return actual;
 size_t i=2;while(i<actual.size() && actual[i]>=L'0' && actual[i]<=L'9')++i;
 return i>2 && i+1<actual.size() && actual[i]==L';' && actual[i+1]==L' '?actual.substr(i+2):actual;
}
inline bool RegulationSelectedTextMatches(const std::wstring& actual, const std::wstring& expected) {
 return actual==expected || RegulationSelectionText(actual)==expected;
}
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

inline bool RegulationSelectionEdits(const std::wstring& text, size_t first, size_t last, std::vector<RegulationEdit>& edits) {
 edits.clear();
 if(first>=last || last>text.size()) return false;
 while(first<last && iswspace(text[first])) ++first;
 while(last>first && iswspace(text[last-1])) --last;
 if(first==last) return false;
 auto opening=[](wchar_t c){return c==L'\u300c'||c==L'\uff62';};
 auto closing=[](wchar_t c){return c==L'\u300d'||c==L'\uff63';};
 const wchar_t* particles[]={L"으로부터",L"으로서",L"으로써",L"에서",L"에게",L"부터",L"까지",L"으로",L"의",L"은",L"는",L"이",L"가",L"을",L"를",L"과",L"와",L"에",L"로",L"도",L"만"};
 size_t begin=first;
 if(!opening(text[begin]) && begin>0 && opening(text[begin-1])) --begin;
 size_t end=last;
 if(opening(text[begin])) {
  size_t close=begin+1;
  while(close<text.size() && !closing(text[close])) ++close;
  if(close<text.size() && close<=last) {
   if(close+1<last){bool particleFound=false;for(const auto* particle:particles)if(text.compare(close+1,last-close-1,particle)==0){particleFound=true;break;}if(!particleFound)return false;}
   end=close+1;
  }
 } else {
  const wchar_t* suffixes[]={L"규정",L"규칙",L"학칙",L"내규",L"지침",L"법률",L"시행령",L"시행규칙",L"법"};
  for(const auto* particle:particles){size_t n=std::wcslen(particle);if(last-first<=n || text.compare(last-n,n,particle)!=0)continue;
   size_t nameEnd=last-n;for(const auto* suffix:suffixes){size_t s=std::wcslen(suffix);if(nameEnd-first>=s && text.compare(nameEnd-s,s,suffix)==0){end=nameEnd;break;}}if(end!=last)break;
  }
 }
 if(!RegulationEdits(text.substr(begin,end-begin),edits))return false;
 for(auto& edit:edits){edit.start+=begin;edit.end+=begin;}
 return true;
}
