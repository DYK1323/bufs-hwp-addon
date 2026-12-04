#include "../HwpUserAction/native_inline.h"
#include <cassert>

int main() {
 NativeInlineRuleData rule; rule.typeKey=L"leading_text_before_colon_after_identifier";
 NativeStyleSetData set;
 assert(FindInlineRanges(L"**이런 요소를 담은 독립 계획서(예**: 2027년도 사회공헌 계획서)가 있으면 가장 좋음.",rule,set).empty());
 assert(FindInlineRanges(L"이런 요소를 담은 독립 계획서(예: 2027년도 사회공헌 계획서)가 있으면 가장 좋음.",rule,set).empty());
 assert(FindInlineRanges(L"계획(예시: 내용)",rule,set).empty());
 assert(FindInlineRanges(L"계획（예시： 내용）",rule,set).empty());
 assert(!FindInlineRanges(L"제목: 사회공헌 계획서",rule,set).empty());
 assert(!FindInlineRanges(L"제목(부제): 사회공헌 계획서",rule,set).empty());
 assert(!FindInlineRanges(L"- 제목: 사회공헌 계획서",rule,set).empty());
}
