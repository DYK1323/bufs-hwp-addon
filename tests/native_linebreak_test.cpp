#include "../HwpUserAction/native_linebreak.h"
#include <cassert>
int main(){
 assert(NativeCleanLineBreaks(L"문장 중간\n이어지는 내용") == L"문장 중간 이어지는 내용");
 assert(NativeCleanLineBreaks(L"첫 줄\n① 항목\n- 다음\n1. 숫자\n가) 항목") == L"첫 줄\n① 항목\n- 다음\n1. 숫자\n가) 항목");
 assert(NativeCleanLineBreaks(L"안내:\n다음 줄\n\n다른 문단") == L"안내:\n다음 줄\n\n다른 문단");
 assert(NativeCleanLineBreaks(L"문장\n, 내용\r\n다음") == L"문장, 내용 다음");
 assert(NativeCleanLineBreaks(L"  여러   공백 \n  이어짐  ") == L"여러 공백 이어짐");
 assert(NativeCleanLineBreaks(L"첫줄\n\n\n\n끝") == L"첫줄\n\n끝");
}
