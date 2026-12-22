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
 assert(RegulationSelectedTextMatches(L"&#x25e6; 」",L"」"));
 const std::wstring mixed=L"「인문한국교원인사규정｣";
 const std::wstring fixed=L"｢인문한국교원인사규정｣";
 assert(applySelection(mixed,0,mixed.size())==fixed);
 assert(applySelection(mixed,1,mixed.size()-1)==fixed);
 assert(applySelection(mixed+L",",0,mixed.size()+1)==fixed+L",");
 assert(RegulationSelectionText(L"- "+mixed,mixed.size())==mixed);
 assert(RegulationSelectionText(L"- "+mixed,mixed.size()+1)==L"- "+mixed);
 assert(RegulationSelectedTextMatches(L"- 「",L"「"));
 assert(RegulationSelectionText(L"- x",3)==L"- x");
 assert(RegulationSelectionText(L"- "+mixed+L",&#x20;",mixed.size()+2)==mixed+L", ");
 assert(RegulationSelectionText(L"&#9702; "+mixed+L"&#32;",mixed.size()+1)==mixed+L" ");
 assert(RegulationSelectionText(L"&#x20;",6)==L"&#x20;");
 assert(RegulationSelectionText(L"- "+mixed+L",&#x20;",mixed.size())==L"- "+mixed+L",&#x20;");
 assert(RegulationSelectionText(L"- 「인문한국교원인사규정&#65379;, ",14)==L"「인문한국교원인사규정｣, ");
 const auto reported=RegulationSelectionText(L"- 「인문한국교원인사규정&#65379;, ",14);
 assert(applySelection(reported,0,reported.size())==L"｢인문한국교원인사규정｣, ");
 assert(RegulationSelectedTextMatches(L"- &#65379;",L"｣"));
 assert(RegulationSelectedTextMatches(L"- &#xFF63;",L"｣"));
 assert(RegulationSelectionText(L"&#9999999999999999;",1)==L"&#9999999999999999;");
}
