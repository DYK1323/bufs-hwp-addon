#include "../HwpUserAction/native_markdown_cell.h"
#include <cassert>

int main() {
 assert(NormalizeNativeMarkdownCell(L"가<br>나") == L"가\r\n나");
 assert(NormalizeNativeMarkdownCell(L"가<BR/>나<br />다") == L"가\r\n나\r\n다");
 assert(NormalizeNativeMarkdownCell(L"가\\n나") == L"가\r\n나");
 assert(NormalizeNativeMarkdownCell(L"<b>글자</b> &nbsp;") == L"<b>글자</b> &nbsp;");
 assert(NormalizeNativeMarkdownCell(L"가<br class='x'>나") == L"가<br class='x'>나");
 assert(NormalizeNativeMarkdownCell(L"줄바꿈 없음") == L"줄바꿈 없음");
}
