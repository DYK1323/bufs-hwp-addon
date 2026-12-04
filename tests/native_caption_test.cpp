#include "../HwpUserAction/native_caption_parser.h"
#include <cassert>
int main(){
 NativeCaptionParts p;
 assert(ParseNativeCaption(L"[\uadf8\ub9bc 2.2-] \uad50\uc591\uad50\uc721 \uc9c0\uc6d0 \uc870\uc9c1",p));
 assert(p.prefix==L"[\uadf8\ub9bc 2.2-" && p.number.empty() && p.suffix==L"] \uad50\uc591\uad50\uc721 \uc9c0\uc6d0 \uc870\uc9c1");
 assert(ParseNativeCaption(L"[\ud45c 2.4-1] \uc81c\ubaa9",p));
 assert(p.prefix==L"[\ud45c 2.4-" && p.number==L"1" && p.suffix==L"] \uc81c\ubaa9");
 assert(!ParseNativeCaption(L"[\ud45c -]",p));
}
