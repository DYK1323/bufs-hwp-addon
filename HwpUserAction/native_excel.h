#pragma once
#include <string>

inline bool ExcelLeadingSpace(wchar_t c) {
 return c==L' ' || c==L'\t' || c==0x00a0 || c==0x1680 || (c>=0x2000 && c<=0x200a) || c==0x202f || c==0x205f || c==0x3000;
}
// Do not normalize cell contents: only remove padding immediately before an
// apparent numeric/currency value. Tabs are paragraph controls in HWP, so
// actual replacement is guarded by an exact selected-text comparison.
inline size_t ExcelNumericPadding(const std::wstring& text) {
 size_t p=0;while(p<text.size()&&ExcelLeadingSpace(text[p]))++p;
 if(!p||p==text.size())return 0;size_t value=p;
 if(text[value]==L'(')++value;
 if(value<text.size()&&(text[value]==L'+'||text[value]==L'-'||text[value]==0x2212))++value;
 while(value<text.size()&&ExcelLeadingSpace(text[value]))++value;
 if(value<text.size()&&(text[value]==L'₩'||text[value]==L'￦'||text[value]==L'\\'||text[value]==L'$'||text[value]==L'€'||text[value]==L'£'||text[value]==L'¥'))++value;
 while(value<text.size()&&ExcelLeadingSpace(text[value]))++value;
 return value<text.size()&&text[value]>=L'0'&&text[value]<=L'9'?p:0;
}
