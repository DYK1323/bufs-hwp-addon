#include "../HwpUserAction/native_html_merge_validation.h"
#include <cassert>

int main() {
 const std::wstring html = LR"(<table>
<tr><th colspan='2'>제목</th><th rowspan='2'>기간</th><th>구분</th></tr>
<tr><td>업무</td><td>부서</td><td>비고</td></tr>
<tr><td rowspan='2'>계획</td><td>전략</td><td colspan='2'>1~6월</td></tr>
<tr><td>실행</td><td>7월</td><td>완료</td></tr>
</table>)";
 std::vector<std::vector<std::wstring>> rows;
 std::vector<NativeHtmlTableMerge> spans;
 assert(ParseNativeHtmlTable(html,rows,&spans));
 assert(rows.size()==4 && rows[0].size()==4 && spans.size()==4);
 assert(NativeValidateMergePlan(rows,spans));

 NativeMergeSnapshot before;
 for(size_t r=0;r<rows.size();++r) for(size_t c=0;c<rows[r].size();++c)
  before[{static_cast<int>(c+1),static_cast<int>(r+1)}]={1,1,rows[r][c]};
 NativeMergeSnapshot expected;
 assert(NativeExpectedMergedCells(before,spans,expected));
 assert(expected.size()==12);
 assert(expected.at({1,1}).colspan==2 && expected.at({1,1}).text==L"제목");
 assert(expected.at({3,1}).rowspan==2 && expected.at({3,1}).text==L"기간");
 assert(expected.at({1,3}).rowspan==2 && expected.at({1,3}).text==L"계획");
 assert(expected.at({3,3}).colspan==2 && expected.at({3,3}).text==L"1~6월");
 assert(!expected.count({2,1}) && !expected.count({3,2}) && !expected.count({1,4}) && !expected.count({4,3}));
 assert(before.size()==16 && before.at({1,1}).colspan==1);
 assert(NativeMergeSnapshotsEqual(expected,expected));
 auto altered=expected;altered.at({1,1}).text=L"제목 손상";assert(!NativeMergeSnapshotsEqual(expected,altered));
 altered=expected;altered.at({3,1}).rowspan=1;assert(!NativeMergeSnapshotsEqual(expected,altered));
 altered=expected;altered.erase({1,1});assert(!NativeMergeSnapshotsEqual(expected,altered));
 altered=expected;altered[{9,9}]={1,1,L""};assert(!NativeMergeSnapshotsEqual(expected,altered));

 assert(NativeMergeSelectionMatches({{1,1},{2,1}},spans[0]));
 assert(!NativeMergeSelectionMatches({{1,1}},spans[0]));
 assert(!NativeMergeSelectionMatches({{1,1},{3,1}},spans[0]));
 assert(!NativeMergeSelectionMatches({{1,1},{2,1},{3,1}},spans[0]));
 assert(NativeMergeSelectionMatches({{3,1},{3,2}},spans[1]));

 auto badRows=rows;badRows[0][1]=L"내용 손실";assert(!NativeValidateMergePlan(badRows,spans));
 auto badBefore=before;badBefore[{2,1}].text=L"내용 손실";NativeMergeSnapshot unchanged=expected;
 assert(!NativeExpectedMergedCells(badBefore,spans,unchanged));assert(NativeMergeSnapshotsEqual(unchanged,expected));
 auto overlap=spans;overlap.push_back({0,0,2,1});assert(!NativeValidateMergePlan(rows,overlap));
 assert(!NativeExpectedMergedCells(before,overlap,unchanged));
 assert(!NativeValidateMergePlan(rows,{{3,3,2,1}}));
 assert(!NativeValidateMergePlan(rows,{{0,0,0,1}}));
 assert(!NativeValidateMergePlan(rows,{{0,0,1,1}}));
 std::vector<std::vector<std::wstring>> tooBig(9,std::vector<std::wstring>(8));
 assert(!NativeValidateMergePlan(tooBig,{{0,0,9,8}}));
 assert(!NativeMergeSelectionMatches({}, {0,0,9,8}));
}
