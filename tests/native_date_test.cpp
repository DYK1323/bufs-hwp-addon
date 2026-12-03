#include "../HwpUserAction/native_date.h"
#include <cassert>

std::wstring transform(std::wstring text,NativeDateMode mode){
 auto edits=NativeDateEdits(text,mode);
 for(auto i=edits.rbegin();i!=edits.rend();++i)text.replace(i->start,i->length,i->value);
 return text;
}
int main(){
 assert(transform(L"2026-12-3",NativeDateMode::Dot)==L"2026. 12. 3.");
 assert(transform(L"20261203",NativeDateMode::Padded)==L"2026. 12. 03.");
 assert(transform(L"991231",NativeDateMode::Korean)==L"1999년 12월 31일");
 assert(transform(L"2026. 12. 3.(월)",NativeDateMode::AddWeekday)==L"2026. 12. 3.(목)");
 assert(transform(L"2026. 12. 3.(목)",NativeDateMode::RemoveWeekday)==L"2026. 12. 3.");
 assert(transform(L"2026-02-29",NativeDateMode::Dot)==L"2026-02-29");
 assert(transform(L"2024-02-29",NativeDateMode::AddWeekday)==L"2024-02-29(목)");
 assert(transform(L"2026-12-3점",NativeDateMode::Dot)==L"2026-12-3점");
}
