#include "../HwpUserAction/native_excel.h"
#include <cassert>
int main(){
 assert(ExcelNumericPadding(L"   1,234") == 3);
 assert(ExcelNumericPadding(L"\u00a0\u3000₩1,234") == 2);
 assert(ExcelNumericPadding(L"  (−1,000)") == 2);
 assert(ExcelNumericPadding(L" \t- ₩ 123") == 2);
 assert(ExcelNumericPadding(L"   일반 텍스트") == 0);
 assert(ExcelNumericPadding(L"  ") == 0);
 assert(ExcelNumericPadding(L"123") == 0);
 assert(ExcelNumericPadding(L"  ₩표시") == 0);
}
