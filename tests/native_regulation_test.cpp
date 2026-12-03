#include "../HwpUserAction/native_regulation.h"
#include <cassert>

static std::wstring apply(std::wstring value) {
 std::vector<RegulationEdit> edits;
 assert(RegulationEdits(value,edits));
 for(const auto& edit:edits) value.replace(edit.start,edit.end-edit.start,edit.value);
 return value;
}
int main() {
 assert(apply(L"  \ud559\uce59  ")==L"  \uff62\ud559\uce59\uff63  ");
 assert(apply(L"\u300c\ud559\uce59\u300d")==L"\uff62\ud559\uce59\uff63");
 assert(apply(L"\uff62\ud559\uce59\uff63")==L"\uff62\ud559\uce59\uff63");
 assert(apply(L"\uff62\ud559\uce59")==L"\uff62\ud559\uce59\uff63");
 assert(apply(L"\ud559\uce59\u300d")==L"\uff62\ud559\uce59\uff63");
 std::vector<RegulationEdit> edits;
 assert(!RegulationEdits(L"   ",edits));
 assert(!RegulationEdits(L"\uff62\uff63",edits));
}
