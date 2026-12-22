#pragma once
#include "native_presets.h"
#include "native_html_table.h"
BOOL ApplyNativeTable(CHwpObject& hwp, const NativePreset& preset);
BOOL ApplyNativeTitleCells(CHwpObject& hwp, const NativePreset& preset);
BOOL ConvertNativeMarkdown(CHwpObject& hwp, const NativePreset& preset);
bool ParseNativeBatchMarkdown(const std::vector<std::wstring>& lines, std::vector<std::vector<std::wstring>>& rows);
bool ParseNativeMarkdownText(const std::wstring& text, std::vector<std::vector<std::wstring>>& rows);
using NativeTableCellsCallback = bool (*)(CHwpObject&, void*);
BOOL ConvertNativeMarkdownRows(CHwpObject& hwp, const NativePreset& preset, const std::vector<std::vector<std::wstring>>& rows, NativeTableCellsCallback callback=nullptr, void* context=nullptr, const std::vector<NativeHtmlTableMerge>* merges=nullptr);
void SetNativeTableTestMode(bool enabled);
std::wstring NativeTableLastError();

bool NativeExcelFormat(CHwpObject& hwp, int step);

BOOL ApplyNativeObjectMargins(CHwpObject& hwp, const NativePreset& preset, bool clear, bool table);
bool SetNativeCaptionGap(CHwpObject& hwp, bool table);
