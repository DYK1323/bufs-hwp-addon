#ifndef NATIVE_TERMINOLOGY_STANDALONE
#include "stdafx.h"
#endif
#include "native_terminology_store.h"
#include <windows.h>
#include <stdexcept>
#include <set>
#include <utility>

namespace {
const DWORD maxBytes = 8 * 1024 * 1024;
bool ValidDictionary(const std::vector<NativeTerminologyGroup>& groups) {
 if (NativeValidateTerminology(groups) != NativeTerminologyValidation::Valid) return false;
 std::set<std::wstring> preferred;
 for (const auto& group : groups) if (!preferred.insert(group.preferred).second) return false;
 return true;
}
struct FileHandle {
 HANDLE value = INVALID_HANDLE_VALUE;
 explicit FileHandle(HANDLE h) : value(h) {}
 ~FileHandle() { if (value != INVALID_HANDLE_VALUE) CloseHandle(value); }
 bool close() { if (value == INVALID_HANDLE_VALUE) return true; HANDLE h = value; value = INVALID_HANDLE_VALUE; return CloseHandle(h) != FALSE; }
};

std::wstring Decode(const std::string& bytes) {
 if (bytes.empty()) throw std::runtime_error("empty file");
 size_t skip = bytes.size() >= 3 && bytes.compare(0,3,"\xef\xbb\xbf") == 0 ? 3 : 0;
 if (skip == bytes.size()) throw std::runtime_error("empty file");
 int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data()+skip, static_cast<int>(bytes.size()-skip), nullptr, 0);
 if (!n) throw std::runtime_error("invalid UTF-8");
 std::wstring out(static_cast<size_t>(n), L'\0');
 if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data()+skip, static_cast<int>(bytes.size()-skip), &out[0], n)) throw std::runtime_error("invalid UTF-8");
 return out;
}
std::string Encode(const std::wstring& value) {
 int n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value.data(), static_cast<int>(value.size()), nullptr, 0, nullptr, nullptr);
 if (!n) throw std::runtime_error("invalid Unicode");
 std::string out(static_cast<size_t>(n), '\0');
 if (!WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, value.data(), static_cast<int>(value.size()), &out[0], n, nullptr, nullptr)) throw std::runtime_error("invalid Unicode");
 return out;
}

// Strict versioned schema: unknown/duplicate members are rejected so that a
// newer format cannot be accidentally overwritten by an older add-on.
class Parser {
 const std::wstring& input; size_t pos = 0;
 void ws() { while (pos < input.size() && (input[pos] == L' ' || input[pos] == L'\t' || input[pos] == L'\r' || input[pos] == L'\n')) ++pos; }
 bool consume(wchar_t c) { ws(); if (pos < input.size() && input[pos] == c) { ++pos; return true; } return false; }
 void expect(wchar_t c) { if (!consume(c)) throw std::runtime_error("invalid JSON"); }
 wchar_t get() { if (pos >= input.size()) throw std::runtime_error("unexpected end"); return input[pos++]; }
 unsigned hex() { wchar_t c=get(); if (c>=L'0' && c<=L'9') return c-L'0'; if(c>=L'a' && c<=L'f') return c-L'a'+10; if(c>=L'A' && c<=L'F') return c-L'A'+10; throw std::runtime_error("invalid escape"); }
 unsigned hex4() { unsigned v=0; for(int i=0;i<4;++i) v=v*16+hex(); return v; }
 std::wstring string() {
  ws(); if(get()!=L'"') throw std::runtime_error("expected string"); std::wstring out;
  for (;;) {
   wchar_t c=get(); if(c==L'"') return out; if(c<0x20) throw std::runtime_error("invalid control");
   if(c==L'\\') { c=get(); switch(c) {
    case L'"': case L'\\': case L'/': break;
    case L'b': c=L'\b'; break; case L'f': c=L'\f'; break; case L'n': c=L'\n'; break;
    case L'r': c=L'\r'; break; case L't': c=L'\t'; break;
    case L'u': { unsigned value=hex4();
     if(value>=0xD800 && value<=0xDBFF) { if(get()!=L'\\' || get()!=L'u') throw std::runtime_error("invalid surrogate"); unsigned low=hex4(); if(low<0xDC00 || low>0xDFFF) throw std::runtime_error("invalid surrogate"); out.push_back(static_cast<wchar_t>(value)); c=static_cast<wchar_t>(low); }
     else { if(value>=0xDC00 && value<=0xDFFF) throw std::runtime_error("invalid surrogate"); c=static_cast<wchar_t>(value); } break;
    }
    default: throw std::runtime_error("invalid escape");
   }}
   out.push_back(c);
  }
 }
 bool flag() { ws(); if(input.compare(pos,4,L"true")==0){pos+=4;return true;} if(input.compare(pos,5,L"false")==0){pos+=5;return false;} throw std::runtime_error("expected bool"); }
 std::vector<std::wstring> strings() { std::vector<std::wstring> out; expect(L'['); if(consume(L']'))return out; do {out.push_back(string());} while(consume(L',')); expect(L']'); return out; }
 NativeTerminologyGroup group() {
  NativeTerminologyGroup out; std::set<std::wstring> names; expect(L'{');
  if(consume(L'}')) throw std::runtime_error("empty group");
  do { auto key=string(); if(!names.insert(key).second) throw std::runtime_error("duplicate member"); expect(L':');
   if(key==L"preferred")out.preferred=string(); else if(key==L"sources")out.sources=strings(); else if(key==L"adjustParticles")out.adjustParticles=flag(); else throw std::runtime_error("unknown member");
  } while(consume(L',')); expect(L'}');
  if(names.count(L"preferred")!=1 || names.count(L"sources")!=1 || names.count(L"adjustParticles")!=1) throw std::runtime_error("missing member");
  return out;
 }
 std::vector<NativeTerminologyGroup> groups() { std::vector<NativeTerminologyGroup> out; expect(L'['); if(consume(L']'))return out; do {out.push_back(group());}while(consume(L',')); expect(L']'); return out; }
public:
 explicit Parser(const std::wstring& s):input(s) {}
 std::vector<NativeTerminologyGroup> parse() {
  std::set<std::wstring> names; std::vector<NativeTerminologyGroup> out; expect(L'{');
  if(consume(L'}'))throw std::runtime_error("empty root");
  do {auto key=string(); if(!names.insert(key).second)throw std::runtime_error("duplicate member"); expect(L':');
   if(key==L"version") {ws(); if(get()!=L'1')throw std::runtime_error("unsupported version");}
   else if(key==L"groups")out=groups(); else throw std::runtime_error("unknown member");
  }while(consume(L','));expect(L'}');ws();if(pos!=input.size() || names.count(L"version")!=1 || names.count(L"groups")!=1)throw std::runtime_error("invalid root");
  if(!ValidDictionary(out))throw std::runtime_error("invalid dictionary");
  return out;
 }
};
std::wstring quote(const std::wstring& value) {
 std::wstring out=L"\""; const wchar_t* hex=L"0123456789abcdef";
 for(wchar_t c:value) { if(c==L'"'||c==L'\\'){out+=L'\\';out+=c;} else if(c<0x20){out+=L"\\u00";out+=hex[(c>>4)&15];out+=hex[c&15];} else out+=c; }
 return out+L'"';
}
std::string serialize(const std::vector<NativeTerminologyGroup>& groups) {
 std::wstring out=L"{\"version\":1,\"groups\":[";
 bool first=true; for(const auto& group:groups) {if(!first)out+=L',';first=false;out+=L"{\"preferred\":"+quote(group.preferred)+L",\"sources\":[";
  bool firstSource=true;for(const auto& source:group.sources){if(!firstSource)out+=L',';firstSource=false;out+=quote(source);}
  out+=L"],\"adjustParticles\":";out+=group.adjustParticles?L"true}":L"false}";
 }
 out+=L"]}\n"; auto bytes=Encode(out); if(bytes.size()>maxBytes)throw std::runtime_error("dictionary too large"); return bytes;
}
}

std::wstring NativeTerminologyStoreDefaultPath() {
 DWORD n=GetEnvironmentVariableW(L"APPDATA",nullptr,0);if(!n)return {};
 std::wstring dir(static_cast<size_t>(n),L'\0');DWORD actual=GetEnvironmentVariableW(L"APPDATA",&dir[0],n);
 if(!actual || actual>=n)return {};dir.resize(actual);return dir+L"\\BUFS-HWP-Addon\\terminology.json";
}
bool NativeTerminologyStoreLoad(const std::wstring& path,std::vector<NativeTerminologyGroup>& groups,std::wstring& error) {
 error.clear(); if(path.empty()){error=L"용어집 경로가 없습니다.";return false;}
 FileHandle file(CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr));
 if(file.value==INVALID_HANDLE_VALUE){DWORD e=GetLastError();if(e==ERROR_FILE_NOT_FOUND || e==ERROR_PATH_NOT_FOUND){groups.clear();return true;}error=L"용어집을 열 수 없습니다.";return false;}
 try {LARGE_INTEGER size={};if(!GetFileSizeEx(file.value,&size)||size.QuadPart<0||size.QuadPart>maxBytes)throw std::runtime_error("bad size");
  std::string bytes(static_cast<size_t>(size.QuadPart),'\0');DWORD read=0;if(!bytes.empty() && (!ReadFile(file.value,&bytes[0],static_cast<DWORD>(bytes.size()),&read,nullptr)||read!=bytes.size()))throw std::runtime_error("read failed");
  auto text=Decode(bytes);auto loaded=Parser(text).parse();groups=std::move(loaded);return true;
 }catch(...){error=L"용어집 파일이 손상되었거나 지원하지 않는 형식입니다. 원본 파일을 보존했습니다.";return false;}
}
bool NativeTerminologyStoreSave(const std::wstring& path,const std::vector<NativeTerminologyGroup>& groups,std::wstring& error) {
 error.clear();if(path.empty()){error=L"용어집 경로가 없습니다.";return false;}
 if(!ValidDictionary(groups)){error=L"비어 있거나 중복된 용어가 있습니다.";return false;}
 std::vector<NativeTerminologyGroup> old;if(!NativeTerminologyStoreLoad(path,old,error))return false;
 std::wstring dir;auto slash=path.find_last_of(L"\\/");if(slash==std::wstring::npos){error=L"용어집 폴더를 찾을 수 없습니다.";return false;}dir=path.substr(0,slash);
 if(!CreateDirectoryW(dir.c_str(),nullptr) && GetLastError()!=ERROR_ALREADY_EXISTS){error=L"용어집 폴더를 만들 수 없습니다.";return false;}
 wchar_t temp[MAX_PATH]={};if(!GetTempFileNameW(dir.c_str(),L"btr",0,temp)){error=L"임시 용어집을 만들 수 없습니다.";return false;}
 bool ok=false;try {auto bytes=serialize(groups);FileHandle file(CreateFileW(temp,GENERIC_WRITE,0,nullptr,TRUNCATE_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr));
  if(file.value==INVALID_HANDLE_VALUE)throw std::runtime_error("open temp");DWORD written=0;
  if(!WriteFile(file.value,bytes.data(),static_cast<DWORD>(bytes.size()),&written,nullptr)||written!=bytes.size()||!FlushFileBuffers(file.value)||!file.close())throw std::runtime_error("write");
  if(!MoveFileExW(temp,path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))throw std::runtime_error("replace");ok=true;
 }catch(...){error=L"용어집을 저장하지 못했습니다. 기존 파일을 보존했습니다.";}
 if(!ok)DeleteFileW(temp);return ok;
}
