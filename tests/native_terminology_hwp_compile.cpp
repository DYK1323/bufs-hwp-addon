// Compile-only dependency check for the read-only HWP adapter.
#include "../HwpUserAction/stdafx.h"
#include "../HwpUserAction/HwpObjects.h"
#include <atlbase.h>
#include <tuple>
#include <vector>
#include <string>

namespace {
struct BatchPosition { long list=0,para=0,pos=0; };
bool batchRun(CHwpObject&,LPCWSTR){return true;}
bool batchSelected(CHwpObject&,BatchPosition&,BatchPosition&){return false;}
}
#include "../HwpUserAction/native_terminology_hwp.inc"
