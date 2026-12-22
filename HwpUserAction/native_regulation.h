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
inline std::wstring RegulationSelectionText(const std::wstring& actual, size_t expectedLength) {
 if(actual.size()==expectedLength)return actual;
 const auto normalized=RegulationSelectionText(actual);
 if(normalized.size()==expectedLength)return normalized;
 // HWP can include the paragraph's visible bullet in TEXT saveblock output.
 if(actual.size()==expectedLength+2 && actual[1]==L' ' &&
    (actual[0]==L'-'||actual[0]==L'\u2022'||actual[0]==L'\u25e6'))return actual.substr(2);
 // HWP TEXT saveblock may encode selected characters as numeric references.
 std::wstring decoded;
 for(size_t i=0;i<actual.size();){
  size_t j=i;unsigned value=0;bool valid=false;
  if(i+2<actual.size()&&actual[i]==L'&'&&actual[i+1]==L'#'){
   j=i+2;unsigned base=10;if(j<actual.size()&&(actual[j]==L'x'||actual[j]==L'X')){base=16;++j;}
   size_t first=j;bool overflow=false;
   while(j<actual.size()){
    wchar_t c=actual[j];unsigned digit=c>=L'0'&&c<=L'9'?c-L'0':c>=L'a'&&c<=L'f'?c-L'a'+10:c>=L'A'&&c<=L'F'?c-L'A'+10:99;
    if(digit>=base)break;if(value>(0xFFFFu-digit)/base)overflow=true;else value=value*base+digit;++j;
   }
   valid=j>first&&j<actual.size()&&actual[j]==L';'&&!overflow&&value>=0x20&&!(value>=0xD800&&value<=0xDFFF);
  }
  if(valid){decoded+=static_cast<wchar_t>(value);i=j+1;}else decoded+=actual[i++];
 }
 if(decoded!=actual){
  if(decoded.size()==expectedLength)return decoded;
  const auto withoutMarker=RegulationSelectionText(decoded);
  if(withoutMarker.size()==expectedLength)return withoutMarker;
  if(decoded.size()==expectedLength+2&&decoded[1]==L' '&&
     (decoded[0]==L'-'||decoded[0]==L'\u2022'||decoded[0]==L'\u25e6'))return decoded.substr(2);
 }
 return actual;
}
inline bool RegulationSelectedTextMatches(const std::wstring& actual, const std::wstring& expected) {
 return RegulationSelectionText(actual,expected.size())==expected;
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
   if(close+1<last){bool particleFound=false;for(const auto* particle:particles)if(text.compare(close+1,last-close-1,particle)==0){particleFound=true;break;}bool punctuation=true;for(size_t i=close+1;i<last;++i)if(!iswspace(text[i])&&text[i]!=L','&&text[i]!=L'.'&&text[i]!=L';'&&text[i]!=L':'&&text[i]!=L'、'&&text[i]!=L'。'){punctuation=false;break;}if(!particleFound&&!punctuation)return false;}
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
