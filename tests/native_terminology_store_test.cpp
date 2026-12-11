#include "../HwpUserAction/native_terminology_store.h"
#include <windows.h>
#include <cassert>
#include <fstream>
#include <string>

static void put(const std::wstring& path,const std::string& bytes) {
 std::ofstream f(path,std::ios::binary|std::ios::trunc);f.write(bytes.data(),static_cast<std::streamsize>(bytes.size()));assert(f.good());
}
static std::string get(const std::wstring& path) {
 std::ifstream f(path,std::ios::binary);return {std::istreambuf_iterator<char>(f),std::istreambuf_iterator<char>()};
}
int main() {
 wchar_t root[MAX_PATH]={},dir[MAX_PATH]={};assert(GetTempPathW(MAX_PATH,root));assert(GetTempFileNameW(root,L"bts",0,dir));
 assert(DeleteFileW(dir));assert(CreateDirectoryW(dir,nullptr));std::wstring path=std::wstring(dir)+L"\\terminology.json";
 std::vector<NativeTerminologyGroup> groups={{L"누리집",{L"홈페이지",L"웹사이트"},true},{L"길",{L"도로\"\\"},false}}, loaded;
 std::wstring error;assert(NativeTerminologyStoreLoad(path,loaded,error));assert(loaded.empty());
 assert(NativeTerminologyStoreSave(path,groups,error));assert(NativeTerminologyStoreLoad(path,loaded,error));
 assert(loaded.size()==2 && loaded[0].preferred==L"누리집" && loaded[0].sources==groups[0].sources && loaded[0].adjustParticles);
 assert(loaded[1].sources==groups[1].sources && !loaded[1].adjustParticles);
 auto original=get(path);
 assert(!NativeTerminologyStoreSave(path,{{L"누리집",{L"홈페이지"}},{L"다른 말",{L"홈페이지"}}},error));assert(get(path)==original);
 assert(!NativeTerminologyStoreSave(path,{{L"누리집",{L"홈페이지"}},{L"누리집",{L"웹사이트"}}},error));assert(get(path)==original);
 const std::string bad="{\"version\":1,\"groups\":[";put(path,bad);
 loaded=groups;assert(!NativeTerminologyStoreLoad(path,loaded,error));assert(loaded.size()==2 && loaded[0].preferred==groups[0].preferred);
 assert(!NativeTerminologyStoreSave(path,groups,error));assert(get(path)==bad);
 put(path,"{\"version\":2,\"groups\":[]}");assert(!NativeTerminologyStoreLoad(path,loaded,error));
 put(path,"{\"version\":1,\"version\":1,\"groups\":[]}");assert(!NativeTerminologyStoreLoad(path,loaded,error));
 put(path,"{\"version\":1,\"groups\":[],\"future\":true}");assert(!NativeTerminologyStoreSave(path,groups,error));
 put(path,"{\"version\":1,\"groups\":[{\"preferred\":\"same\",\"sources\":[\"one\"],\"adjustParticles\":true},{\"preferred\":\"same\",\"sources\":[\"two\"],\"adjustParticles\":true}]}");
 const auto duplicatePreferred=get(path);assert(!NativeTerminologyStoreLoad(path,loaded,error));assert(!NativeTerminologyStoreSave(path,groups,error));assert(get(path)==duplicatePreferred);
 put(path,"{\"version\":1,\"groups\":[{\"preferred\":\"\\ud800\",\"sources\":[\"a\"],\"adjustParticles\":true}]}");assert(!NativeTerminologyStoreLoad(path,loaded,error));
 assert(DeleteFileW(path.c_str()));assert(RemoveDirectoryW(dir));
 return 0;
}
