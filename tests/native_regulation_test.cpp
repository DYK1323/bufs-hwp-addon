#include "../HwpUserAction/native_regulation.h"
#include <cassert>

static std::wstring apply(std::wstring value) {
 std::vector<RegulationEdit> edits;
 assert(RegulationEdits(value,edits));
 for(const auto& edit:edits) value.replace(edit.start,edit.end-edit.start,edit.value);
 return value;
}
static std::wstring applySelection(std::wstring value, size_t first, size_t last) {
 std::vector<RegulationEdit> edits;
 assert(RegulationSelectionEdits(value,first,last,edits));
 for(const auto& edit:edits)value.replace(edit.start,edit.end-edit.start,edit.value);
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
 const std::wstring wrapped=L"◦ 「전임교원인사규정」에 따라";
 const std::wstring expected=L"◦ ｢전임교원인사규정｣에 따라";
 const size_t open=wrapped.find(L'「'),close=wrapped.find(L'」');
 assert(applySelection(wrapped,open,close+1)==expected);
 assert(applySelection(wrapped,open,close+2)==expected);
 assert(applySelection(wrapped,open+1,close)==expected);
 assert(applySelection(wrapped,open+1,close+2)==expected);
 const std::wstring unwrapped=L"전임교원인사규정에";
 assert(applySelection(unwrapped,0,unwrapped.size())==L"｢전임교원인사규정｣에");
 assert(!RegulationSelectionEdits(wrapped,open,wrapped.size(),edits));
 assert(RegulationSelectedTextMatches(L"」",L"」"));
 assert(RegulationSelectedTextMatches(L"&#9702; 」",L"」"));
 assert(!RegulationSelectedTextMatches(L"&#9702; 文」",L"」"));
 assert(!RegulationSelectedTextMatches(L"&#x25e6; 」",L"」"));
}
