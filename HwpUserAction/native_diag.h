#pragma once
// 다른 PC의 실패 원인을 확인하기 위한 기록. 기록 자체의 실패는 무시한다.
#include <string>
#include <vector>
#include <exception>
#pragma comment(lib, "version.lib")

inline const wchar_t*& DiagStage() { static const wchar_t* stage = L""; return stage; }

inline std::wstring DiagHwpVersion() {
 wchar_t path[MAX_PATH] = {};
 if (!GetModuleFileNameW(nullptr, path, MAX_PATH)) return L"unknown";
 DWORD ignored = 0, size = GetFileVersionInfoSizeW(path, &ignored);
 if (!size) return L"unknown";
 std::vector<BYTE> data(size);
 VS_FIXEDFILEINFO* info = nullptr; UINT length = 0;
 if (!GetFileVersionInfoW(path, 0, size, data.data()) || !VerQueryValueW(data.data(), L"\\", (void**)&info, &length) || !info) return L"unknown";
 wchar_t text[64];
 swprintf_s(text, L"%u.%u.%u.%u", HIWORD(info->dwFileVersionMS), LOWORD(info->dwFileVersionMS), HIWORD(info->dwFileVersionLS), LOWORD(info->dwFileVersionLS));
 return text;
}

inline std::wstring DiagLogPath() {
 wchar_t base[MAX_PATH] = {};
 DWORD n = GetEnvironmentVariableW(L"APPDATA", base, MAX_PATH);
 if (!n || n >= MAX_PATH) return L"";
 std::wstring folder = std::wstring(base) + L"\\BUFS-HWP-Addon";
 CreateDirectoryW(folder.c_str(), nullptr);
 return folder + L"\\diagnostic.log";
}

inline void DiagLog(const std::wstring& line) {
 const std::wstring path = DiagLogPath();
 if (path.empty()) return;
 HANDLE file = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
 if (file == INVALID_HANDLE_VALUE) return;
 LARGE_INTEGER size = {};
 if (GetFileSizeEx(file, &size) && size.QuadPart < 1024 * 1024) {
  SYSTEMTIME now; GetLocalTime(&now);
  wchar_t stamp[64];
  swprintf_s(stamp, L"%04u-%02u-%02u %02u:%02u:%02u [%lu] ", now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute, now.wSecond, GetCurrentProcessId());
  const std::wstring text = stamp + line + L"\r\n";
  int length = WideCharToMultiByte(CP_UTF8, 0, text.data(), (int)text.size(), nullptr, 0, nullptr, nullptr);
  if (length > 0) {
   std::string bytes(length, ' ');
   WideCharToMultiByte(CP_UTF8, 0, text.data(), (int)text.size(), &bytes[0], length, nullptr, nullptr);
   DWORD written = 0; WriteFile(file, bytes.data(), (DWORD)bytes.size(), &written, nullptr);
  }
 }
 CloseHandle(file);
}

inline std::wstring DiagDescribe(CException* error) {
 std::wstring result = static_cast<LPCWSTR>(CStringW(error->GetRuntimeClass()->m_lpszClassName));
 wchar_t code[64] = {};
 if (error->IsKindOf(RUNTIME_CLASS(COleDispatchException))) {
  auto dispatch = static_cast<COleDispatchException*>(error);
  swprintf_s(code, L" code=%u scode=0x%08lX ", dispatch->m_wCode, (unsigned long)dispatch->m_scError);
  result += code; result += static_cast<LPCWSTR>(dispatch->m_strDescription);
 } else if (error->IsKindOf(RUNTIME_CLASS(COleException))) {
  swprintf_s(code, L" scode=0x%08lX ", (unsigned long)static_cast<COleException*>(error)->m_sc);
  result += code;
 }
 wchar_t message[512] = {};
 if (error->GetErrorMessage(message, 512)) { result += L" "; result += message; }
 return result;
}

inline void DiagReport(const char* action, const std::wstring& detail) {
 std::wstring text = L"기능: " + std::wstring(static_cast<LPCWSTR>(CStringW(action))) +
  L"\n단계: " + DiagStage() + L"\n한글: " + DiagHwpVersion() +
  L"\n빌드: " + static_cast<LPCWSTR>(CStringW(__DATE__ " " __TIME__)) + L"\n오류: " + detail;
 std::wstring line = text;
 for (auto& c : line) if (c == L'\n' || c == L'\r') c = L' ';
 DiagLog(L"FAIL " + line);
 MessageBoxW(GetForegroundWindow(), (L"BUFS 작업에 실패했습니다. 이 창을 캡처해 전달해 주세요.\n\n" + text + L"\n\n기록: " + DiagLogPath()).c_str(), L"BUFS", MB_OK | MB_ICONERROR);
}
