#pragma once

#include <algorithm>
#include <cstddef>
#include <cwctype>
#include <map>
#include <string>
#include <vector>

// Offsets refer only to the supplied string, never to a Hancom document position.
struct NativeTerminologyGroup {
 std::wstring preferred;
 std::vector<std::wstring> sources;
 bool adjustParticles = true;
};

enum class NativeTerminologyValidation { Valid, Empty, Duplicate, Unchanged };

inline bool NativeTerminologyBlank(const std::wstring& text) {
 return text.empty() || std::all_of(text.begin(), text.end(), [](wchar_t ch) { return std::iswspace(ch) != 0; });
}

inline NativeTerminologyValidation NativeValidateTerminology(const std::vector<NativeTerminologyGroup>& groups) {
 std::map<std::wstring, size_t> sources;
 for (size_t i = 0; i < groups.size(); ++i) {
  const auto& group = groups[i];
  if (NativeTerminologyBlank(group.preferred) || group.sources.empty()) return NativeTerminologyValidation::Empty;
  for (const auto& source : group.sources) {
   if (NativeTerminologyBlank(source)) return NativeTerminologyValidation::Empty;
   if (source == group.preferred) return NativeTerminologyValidation::Unchanged;
   if (!sources.emplace(source, i).second) return NativeTerminologyValidation::Duplicate;
  }
 }
 return NativeTerminologyValidation::Valid;
}

struct NativeTerminologyParticle {
 std::wstring original;
 std::wstring proposed; // Empty means the pronunciation is unknown.
};

inline NativeTerminologyParticle NativeTerminologyFindParticle(const std::wstring& text, size_t pos, const std::wstring& preferred) {
 static const wchar_t* const variants[][2] = {
  {L"으로", L"로"}, {L"은", L"는"}, {L"이", L"가"}, {L"을", L"를"}, {L"과", L"와"}
 };
 NativeTerminologyParticle result;
 for (const auto& pair : variants) {
  for (int side = 0; side < 2; ++side) {
   const std::wstring candidate(pair[side]);
   if (text.compare(pos, candidate.size(), candidate) != 0) continue;
   result.original = candidate;
   if (preferred.empty()) return result;
   const unsigned int last = static_cast<unsigned int>(preferred.back());
   if (last < 0xAC00 || last > 0xD7A3) return result;
   const unsigned int finalConsonant = (last - 0xAC00) % 28;
   const bool consonant = finalConsonant != 0;
   const bool useFirst = pair == variants[0] ? consonant && finalConsonant != 8 : consonant;
   result.proposed = pair[useFirst ? 0 : 1];
   return result;
  }
 }
 return result;
}

struct NativeTerminologyMatch {
 size_t start = 0;
 size_t length = 0;
 size_t group = 0;
 std::wstring source;
 std::wstring preferred;
 NativeTerminologyParticle particle;
 bool particleAdjustmentEnabled = true;
 bool overlapConflict = false;
};

struct NativeTerminologyScan {
 NativeTerminologyValidation validation = NativeTerminologyValidation::Valid;
 std::vector<NativeTerminologyMatch> matches;
 size_t overlappingSources = 0;
};

inline bool NativeTerminologyOverlaps(size_t a, size_t aLength, size_t b, size_t bLength) {
 return a < b + bLength && b < a + aLength;
}

inline NativeTerminologyScan NativeScanTerminology(const std::wstring& text, const std::vector<NativeTerminologyGroup>& groups) {
 NativeTerminologyScan result;
 result.validation = NativeValidateTerminology(groups);
 if (result.validation != NativeTerminologyValidation::Valid) return result;
 std::vector<NativeTerminologyMatch> candidates;
 for (size_t group = 0; group < groups.size(); ++group) {
  for (const auto& source : groups[group].sources) {
   const auto& preferred = groups[group].preferred;
   const bool mayBePreferred = preferred.find(source) != std::wstring::npos;
   for (size_t pos = text.find(source); pos != std::wstring::npos; pos = text.find(source, pos + 1)) {
    // Suppress only occurrences completely inside this group's already-correct
    // preferred expression. Other groups and partial overlaps remain eligible.
    if (mayBePreferred) {
     const size_t preferredStart = text.rfind(preferred, pos);
     if (preferredStart != std::wstring::npos &&
         pos - preferredStart <= preferred.size() - source.size()) continue;
    }
    NativeTerminologyMatch item;
    item.start = pos; item.length = source.size(); item.group = group;
    item.source = source; item.preferred = groups[group].preferred;
    item.particleAdjustmentEnabled = groups[group].adjustParticles;
    item.particle = NativeTerminologyFindParticle(text, pos + source.size(), item.preferred);
    candidates.push_back(item);
   }
  }
 }
 std::sort(candidates.begin(), candidates.end(), [](const NativeTerminologyMatch& a, const NativeTerminologyMatch& b) {
  return a.start != b.start ? a.start < b.start : a.length > b.length;
 });
 size_t end = 0;
 for (const auto& item : candidates) {
  if (!result.matches.empty() && item.start < end) { ++result.overlappingSources; continue; }
  result.matches.push_back(item);
  end = item.start + item.length;
 }
 // A possible particle that overlaps any other source candidate is ambiguous,
 // including candidates omitted by the leftmost/longest source policy.
 for (auto& item : result.matches) {
  if (item.particle.original.empty()) continue;
  const size_t particleStart = item.start + item.length;
  for (const auto& candidate : candidates) {
   if (candidate.start == item.start && candidate.length == item.length) continue;
   if (NativeTerminologyOverlaps(particleStart, item.particle.original.size(), candidate.start, candidate.length)) {
    item.overlapConflict = true;
    for (auto& other : result.matches)
     if (other.start == candidate.start && other.length == candidate.length) other.overlapConflict = true;
   }
  }
 }
 return result;
}

enum class NativeTerminologyParticleChoice { Unresolved, Keep, Apply, Custom };
struct NativeTerminologyEdit { size_t start = 0; size_t length = 0; std::wstring before, after; };

// A result is intentionally unavailable until each particle candidate has an
// explicit decision. A UI's bulk selection must not bypass this function.
inline bool NativeMakeTerminologyEdit(const NativeTerminologyMatch& match, NativeTerminologyParticleChoice choice,
                                     const std::wstring& customParticle, NativeTerminologyEdit& edit) {
 if (match.overlapConflict) return false;
 std::wstring particle;
 if (!match.particle.original.empty()) {
  if (choice == NativeTerminologyParticleChoice::Unresolved) return false;
  if (choice == NativeTerminologyParticleChoice::Keep) particle = match.particle.original;
  else if (choice == NativeTerminologyParticleChoice::Apply) {
   if (!match.particleAdjustmentEnabled || match.particle.proposed.empty()) return false;
   particle = match.particle.proposed;
  } else if (choice == NativeTerminologyParticleChoice::Custom) {
   if (customParticle.empty()) return false;
   particle = customParticle;
  } else return false;
 } else if (choice != NativeTerminologyParticleChoice::Unresolved) return false;
 edit.start = match.start;
 edit.before = match.source + match.particle.original;
 edit.length = edit.before.size();
 edit.after = match.preferred + particle;
 return true;
}
