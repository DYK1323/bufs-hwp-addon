#pragma once
#include "native_html_table.h"
#include <map>
#include <set>
#include <utility>

// Cell addresses use Hancom's one-based column, row ordering.
using NativeMergeAddress = std::pair<int, int>;
struct NativeMergeCellSnapshot {
 long rowspan = 0, colspan = 0;
 std::wstring text;
};
using NativeMergeSnapshot = std::map<NativeMergeAddress, NativeMergeCellSnapshot>;

inline bool NativeValidateMergePlan(const std::vector<std::vector<std::wstring>>& rows,
                                    const std::vector<NativeHtmlTableMerge>& merges) {
 if (rows.empty() || rows[0].empty() || rows.size() > 500 || rows[0].size() > 100) return false;
 for (const auto& row : rows) if (row.size() != rows[0].size()) return false;
 std::set<std::pair<size_t, size_t>> used;
 for (const auto& m : merges) {
  if (!m.rowspan || !m.colspan || (m.rowspan == 1 && m.colspan == 1) ||
      m.row >= rows.size() || m.col >= rows[0].size() ||
      m.rowspan > rows.size() - m.row || m.colspan > rows[0].size() - m.col ||
      m.rowspan * m.colspan > 64) return false;
  for (size_t y=m.row; y<m.row+m.rowspan; ++y) for (size_t x=m.col; x<m.col+m.colspan; ++x) {
   if (!used.emplace(y,x).second || ((y!=m.row || x!=m.col) && !rows[y][x].empty())) return false;
  }
 }
 return true;
}

inline bool NativeMergeSelectionMatches(const std::set<NativeMergeAddress>& selected,
                                        const NativeHtmlTableMerge& m) {
 if (!m.rowspan || !m.colspan || m.row >= 500 || m.col >= 100 ||
     m.rowspan > 500-m.row || m.colspan > 100-m.col || m.rowspan*m.colspan > 64) return false;
 if (selected.size() != m.rowspan*m.colspan) return false;
 for (size_t y=m.row; y<m.row+m.rowspan; ++y) for (size_t x=m.col; x<m.col+m.colspan; ++x)
  if (!selected.count({static_cast<int>(x+1),static_cast<int>(y+1)})) return false;
 return true;
}

// Return a complete expected result without modifying the source snapshot.
inline bool NativeExpectedMergedCells(const NativeMergeSnapshot& before,
                                      const std::vector<NativeHtmlTableMerge>& merges,
                                      NativeMergeSnapshot& expected) {
 NativeMergeSnapshot next = before;
 for (const auto& m : merges) {
  if (!m.rowspan || !m.colspan || (m.rowspan==1 && m.colspan==1) || m.row>=500 || m.col>=100 ||
      m.rowspan>500-m.row || m.colspan>100-m.col || m.rowspan*m.colspan>64) return false;
  const NativeMergeAddress anchor{static_cast<int>(m.col+1),static_cast<int>(m.row+1)};
  auto first=next.find(anchor);
  if (first==next.end() || first->second.rowspan!=1 || first->second.colspan!=1) return false;
  for (size_t y=m.row;y<m.row+m.rowspan;++y) for (size_t x=m.col;x<m.col+m.colspan;++x) {
   const NativeMergeAddress address{static_cast<int>(x+1),static_cast<int>(y+1)};
   auto found=next.find(address);
   if(found==next.end() || found->second.rowspan!=1 || found->second.colspan!=1) return false;
   if(address!=anchor) { if(!found->second.text.empty()) return false; next.erase(found); }
  }
  first=next.find(anchor);first->second.rowspan=static_cast<long>(m.rowspan);first->second.colspan=static_cast<long>(m.colspan);
 }
 expected.swap(next);return true;
}

inline bool NativeMergeSnapshotsEqual(const NativeMergeSnapshot& expected, const NativeMergeSnapshot& actual) {
 if(expected.size()!=actual.size())return false;
 for(const auto& entry:expected) {
  const auto it=actual.find(entry.first);
  if(it==actual.end() || it->second.rowspan!=entry.second.rowspan || it->second.colspan!=entry.second.colspan || it->second.text!=entry.second.text)return false;
 }
 return true;
}
