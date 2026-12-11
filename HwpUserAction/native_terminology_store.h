#pragma once
#include "native_terminology.h"

// An empty path means APPDATA is unavailable. The directory is created on save.
std::wstring NativeTerminologyStoreDefaultPath();

// Missing file is a valid empty dictionary. Failures leave output and file intact.
bool NativeTerminologyStoreLoad(const std::wstring& path, std::vector<NativeTerminologyGroup>& groups, std::wstring& error);
// Rejects invalid input and an existing unreadable or invalid file; replaces atomically.
bool NativeTerminologyStoreSave(const std::wstring& path, const std::vector<NativeTerminologyGroup>& groups, std::wstring& error);
