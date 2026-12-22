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

 NativeStyleEntryData number;number.name=L"1.";number.markerValues={L"번호"};number.numberingGroupKey=L"body";number.numberingLevelValue=2;
 NativeStyleEntryData circle=number;circle.name=L"∘";circle.markerValues={L"원"};circle.numberingLevelValue=4;
 NativeStyleEntryData subtitle=number;subtitle.name=L"가.";subtitle.markerValues={L"소제목"};subtitle.numberingLevelValue=3;
 NativeStyleEntryData task=number;task.name=L"과제제목";task.markerValues={L"[과제]"};task.numberingLevelValue=1;
 set.paragraphEntries={table,number,circle,subtitle,task};
 assert(BuildNativeStylePrompt(set,prompt));
 assert(prompt.find(L"문단 계층은 `과제제목 → 1. → 가. → ∘`")!=std::wstring::npos);
 assert(prompt.find(L"계층이 `과제제목 → 1. → 가. → ∘`")!=std::wstring::npos);
 assert(prompt.find(L"`[과제]`, `번호`, `소제목`, `원`")!=std::wstring::npos);
 assert(prompt.find(L"* `[과제] 배경 및 목적`\n* `번호 추진 배경`\n* `소제목 제도 도입 필요`")!=std::wstring::npos);
 assert(prompt.find(L"셀 병합이 필요 없는 표는 Markdown pipe table")!=std::wstring::npos);
 assert(prompt.find(L"셀 병합이 필요한 표는 표 전체를 HTML `<table>...</table>`")!=std::wstring::npos);
 assert(prompt.find(L"세로 병합에는 `rowspan`, 가로 병합에는 `colspan`")!=std::wstring::npos);
 assert(prompt.find(L"두 형식의 표 모두 본문과 함께 하나의 `markdown` 코드블록")!=std::wstring::npos);
 assert(prompt.find(L"병합셀과 복잡한 중첩 표는 쓰지 않는다") == std::wstring::npos);

 NativeStyleEntryData appendix=task;appendix.name=L"부록";appendix.numberingGroupKey=L"appendix";
 NativeStyleEntryData peer=task;peer.name=L"별도과제";
 set.paragraphEntries={number,first,appendix,task,peer};
 assert(BuildNativeStylePrompt(set,prompt));
 assert(prompt.find(L"`과제제목 → 대제목 → 부록 → 별도과제 → 1.`")!=std::wstring::npos);

 NativeStyleEntryData tableArrow=task;tableArrow.name=L"표내용_▸";tableArrow.markerValues={L"▸"};tableArrow.numberingGroupKey=L"table";
 NativeStyleEntryData subheading=number;subheading.name=L"1)";subheading.markerValues={L"소소제목"};subheading.numberingLevelValue=4;
 circle.numberingLevelValue=5;
 NativeStyleEntryData dash=number;dash.name=L"-";dash.markerValues={L"-",L"바"};dash.numberingLevelValue=6;
 set.paragraphEntries={table,number,circle,subtitle,task,dash,tableArrow,subheading};
 assert(BuildNativeStylePrompt(set,prompt));
 assert(prompt.find(L"`과제제목 → 1. → 가. → 1) → ∘ → -`")!=std::wstring::npos);
 assert(prompt.find(L"▸")==std::wstring::npos);
 assert(prompt.find(L"`[과제]`, `번호`, `소제목`, `소소제목`, `원`, `-`")!=std::wstring::npos);
 assert(prompt.find(L"`- `으로 시작한다")!=std::wstring::npos);
 assert(prompt.find(L"지정된 스타일 식별자만 쓰고, 별도의 번호나 글머리기호를 붙이지 않는다")!=std::wstring::npos);
}
