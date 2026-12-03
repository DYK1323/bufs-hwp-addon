#include "../HwpUserAction/stdafx.h"
#include "../HwpUserAction/native_report.h"
#include <cassert>
int wmain(int argc,wchar_t** argv){
 assert(argc==3);CoInitialize(nullptr);
 SYSTEMTIME now={};now.wYear=2026;now.wMonth=12;now.wDay=3;
 assert(ReportDate(L"오늘",now)==L"2026. 12. 3.");assert(ReportDate(L"",now)==L"2026. 12. 3.");
 assert(ReportDate(L"20261203",now)==L"2026. 12. 3.");assert(ReportDate(L"2026-02-29",now)==L"2026-02-29");assert(ReportDate(L"2024-02-29",now)==L"2024. 2. 29.");
 ReportMargins margins;std::map<std::wstring,std::wstring> fields={{L"{{제목}}",L"주간회의 & 자료"}};std::wstring reason;
 DeleteFileW(argv[2]);assert(titlezip::buildReport(argv[1],argv[2],fields,margins,reason));
 assert(margins.left==5669 && margins.right==5669 && margins.top==4252 && margins.bottom==4252 && margins.header==2835 && margins.footer==2835);
 CoUninitialize();return 0;
}
