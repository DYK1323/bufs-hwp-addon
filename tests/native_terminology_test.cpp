#include "../HwpUserAction/native_terminology.h"
#include <cassert>

int main() {
 using Group = NativeTerminologyGroup;
 using Choice = NativeTerminologyParticleChoice;
 using Validation = NativeTerminologyValidation;
 assert(NativeValidateTerminology({}) == Validation::Valid);
 assert(NativeValidateTerminology({Group{L"", {L"x"}}}) == Validation::Empty);
 assert(NativeValidateTerminology({Group{L"a", {L""}}}) == Validation::Empty);
 assert(NativeValidateTerminology({Group{L"a", {L" \t"}}}) == Validation::Empty);
 assert(NativeValidateTerminology({Group{L"a", {L"a"}}}) == Validation::Unchanged);
 assert(NativeValidateTerminology({Group{L"a", {L"x"}}, Group{L"b", {L"x"}}}) == Validation::Duplicate);
 assert(NativeValidateTerminology({Group{L"a", {L"x", L"x"}}}) == Validation::Duplicate);

 const std::vector<Group> dictionary = {{L"누리집", {L"홈페이지", L"웹사이트"}}};
 auto scan = NativeScanTerminology(L"홈페이지를 확인하고 웹사이트로 이동", dictionary);
 assert(scan.matches.size() == 2 && scan.overlappingSources == 0);
 assert(scan.matches[0].particle.original == L"를" && scan.matches[0].particle.proposed == L"을");
 assert(scan.matches[1].particle.original == L"로" && scan.matches[1].particle.proposed == L"으로");
 NativeTerminologyEdit edit;
 assert(!NativeMakeTerminologyEdit(scan.matches[0], Choice::Unresolved, L"", edit));
 assert(NativeMakeTerminologyEdit(scan.matches[0], Choice::Apply, L"", edit));
 assert(edit.before == L"홈페이지를" && edit.after == L"누리집을");
 assert(NativeMakeTerminologyEdit(scan.matches[0], Choice::Keep, L"", edit));
 assert(edit.after == L"누리집를");

 assert(NativeTerminologyFindParticle(L"는", 0, L"집").proposed == L"은");
 assert(NativeTerminologyFindParticle(L"이", 0, L"학교").proposed == L"가");
 assert(NativeTerminologyFindParticle(L"를", 0, L"집").proposed == L"을");
 assert(NativeTerminologyFindParticle(L"와", 0, L"집").proposed == L"과");
 assert(NativeTerminologyFindParticle(L"으로", 0, L"길").proposed == L"로");
 assert(NativeTerminologyFindParticle(L"으로", 0, L"학교").proposed == L"로");
 assert(NativeTerminologyFindParticle(L"로", 0, L"집").proposed == L"으로");
 auto unknown = NativeScanTerminology(L"집을", {{L"API", {L"집"}}});
 assert(unknown.matches[0].particle.proposed.empty());
 assert(!NativeMakeTerminologyEdit(unknown.matches[0], Choice::Apply, L"", edit));
 assert(NativeMakeTerminologyEdit(unknown.matches[0], Choice::Custom, L"를", edit));
 assert(edit.after == L"API를");
 auto disabled = NativeScanTerminology(L"집을", {{L"방", {L"집"}, false}});
 assert(!NativeMakeTerminologyEdit(disabled.matches[0], Choice::Apply, L"", edit));
 assert(NativeMakeTerminologyEdit(disabled.matches[0], Choice::Keep, L"", edit));

 // Earlier start wins even when a later overlapping candidate is longer.
 auto overlap = NativeScanTerminology(L"abcde", {{L"X", {L"abc", L"bcde", L"ab"}}});
 assert(overlap.matches.size() == 1 && overlap.matches[0].source == L"abc");
 assert(overlap.overlappingSources == 2);
 auto ambiguous = NativeScanTerminology(L"집으로", {{L"방", {L"집"}}, {L"경로", {L"으로"}}});
 assert(ambiguous.matches.size() == 2 && ambiguous.matches[0].overlapConflict && ambiguous.matches[1].overlapConflict);
 assert(!NativeMakeTerminologyEdit(ambiguous.matches[0], Choice::Keep, L"", edit));
 assert(!NativeMakeTerminologyEdit(ambiguous.matches[1], Choice::Unresolved, L"", edit));
 auto embedded = NativeScanTerminology(L"홈페이지가이드", dictionary);
 assert(embedded.matches.size() == 1 && embedded.matches[0].particle.original == L"가");
 assert(!NativeMakeTerminologyEdit(embedded.matches[0], Choice::Unresolved, L"", edit));
 // Long expressions take precedence over their embedded short expression.
 auto cqi = NativeScanTerminology(L"강좌 개선사항(CQI) / 강의자기평가(CQI) / CQI",
  {{L"교과목 CQI", {L"강좌 개선사항(CQI)", L"강의자기평가(CQI)", L"CQI"}}});
 assert(cqi.matches.size() == 3);
 assert(cqi.matches[0].source == L"강좌 개선사항(CQI)");
 assert(cqi.matches[1].source == L"강의자기평가(CQI)");
 assert(cqi.matches[2].source == L"CQI");
 // Already preferred terms do not yield embedded source matches, even with particles.
 auto psc = NativeScanTerminology(L"신입생PSC세미나와 PSC세미나, PSC세미나안내",
  {{L"신입생PSC세미나", {L"PSC세미나"}}});
 assert(psc.matches.size() == 2);
 assert(psc.matches[0].start == std::wstring(L"신입생PSC세미나와 ").size());
 assert(psc.matches[1].source == L"PSC세미나");
 // Partial overlaps with a preferred term are still legitimate candidates.
 auto partial = NativeScanTerminology(L"abcde", {{L"abc", {L"cde"}}});
 assert(partial.matches.size() == 1 && partial.matches[0].start == 2);
 // A different group's preferred text must not suppress its own source.
 auto crossGroup = NativeScanTerminology(L"신입생PSC세미나",
  {{L"신입생PSC세미나", {L"예전명"}}, {L"PSC강의", {L"PSC세미나"}}});
 assert(crossGroup.matches.size() == 1 && crossGroup.matches[0].group == 1);
 // Both prefix and suffix forms of a preferred term are covered.
 auto affixes = NativeScanTerminology(L"abc xyabc abcxy abc", {{L"xyabc", {L"abc"}}});
 assert(affixes.matches.size() == 3);
 auto noCascade = NativeScanTerminology(L"a", {{L"b", {L"a"}}, {L"c", {L"b"}}});
 assert(noCascade.matches.size() == 1 && noCascade.matches[0].preferred == L"b");
 assert(NativeMakeTerminologyEdit(noCascade.matches[0], Choice::Unresolved, L"", edit));
 assert(edit.before == L"a" && edit.after == L"b");

 // The replacement contains the source: apply only the original matches,
 // and do not rediscover the source inside already-preferred expressions.
 const std::vector<Group> containing = {{L"홍길동(인)", {L"홍길동"}}};
 std::wstring text = L"홍길동 / 홍길동(인) / 홍길동";
 const auto original = NativeScanTerminology(text, containing);
 assert(original.matches.size() == 2);
 for (auto it = original.matches.rbegin(); it != original.matches.rend(); ++it) {
  assert(NativeMakeTerminologyEdit(*it, Choice::Unresolved, L"", edit));
  assert(text.substr(edit.start, edit.length) == edit.before);
  text.replace(edit.start, edit.length, edit.after);
 }
 assert(text == L"홍길동(인) / 홍길동(인) / 홍길동(인)");
 assert(NativeScanTerminology(text, containing).matches.empty());
}
