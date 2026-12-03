#include "../HwpUserAction/native_prompt.h"
#include <cassert>

int main() {
 NativeStyleSetData set;std::wstring prompt;
 assert(!BuildNativeStylePrompt(set,prompt));
 NativeStyleEntryData first;first.name=L"대제목";first.markerValues={L"  ",L" A "};
 NativeStyleEntryData second;second.name=L"중제목";second.markerValues={L"B",L"C"};
 NativeStyleEntryData table;table.name=L"표";table.markerValues={L"X"};table.tableStyle=true;
 NativeStyleEntryData caption;caption.name=L"캡션";caption.markerValues={L"Y"};caption.captionStyle=true;
 set.paragraphEntries={first,table,caption,second};
 assert(BuildNativeStylePrompt(set,prompt));
 assert(prompt.find(L"`A`, `B`")!=std::wstring::npos);
 assert(prompt.find(L"`대제목 → 중제목`")!=std::wstring::npos);
 assert(prompt.find(L"* `B 제도 도입 필요`")!=std::wstring::npos);
 assert(prompt.find(L"`X`")==std::wstring::npos&&prompt.find(L"`Y`")==std::wstring::npos);
 set.paragraphEntries={first,first};assert(BuildNativeStylePrompt(set,prompt));
 assert(prompt.find(L"`A`, `A`")==std::wstring::npos);
}
