#pragma once
#include "native_presets.h"
#include <algorithm>
#include <cwctype>
#include <vector>

// Mirrors the desktop editor's AI prompt and uses the active set's own order.
inline bool BuildNativeStylePrompt(const NativeStyleSetData& set, std::wstring& prompt) {
 std::vector<std::pair<std::wstring,std::wstring>> entries;
 for(const auto& entry:set.paragraphEntries){
  if(entry.tableStyle||entry.captionStyle)continue;
  for(auto marker:entry.markerValues){
   auto first=marker.find_first_not_of(L" \t\r\n"),last=marker.find_last_not_of(L" \t\r\n");
   if(first!=std::wstring::npos){entries.emplace_back(entry.name,marker.substr(first,last-first+1));break;}
  }
 }
 prompt.clear();if(entries.empty())return false;
 std::wstring hierarchy,markers,identifiers;std::vector<std::wstring> unique;
 for(const auto& entry:entries){
  if(!hierarchy.empty())hierarchy+=L" → ";hierarchy+=entry.first;
  if(std::find(unique.begin(),unique.end(),entry.second)==unique.end())unique.push_back(entry.second);
  identifiers+=L"* "+entry.first+L" 문단은 반드시 `"+entry.second+L" `으로 시작한다.\n";
 }
 for(const auto& marker:unique){if(!markers.empty())markers+=L", ";markers+=L"`"+marker+L"`";}
 const auto& first=entries[0];const auto& second=entries.size()>1?entries[1]:first;const auto& third=entries.size()>2?entries[2]:second;
 prompt=L"[최우선 규칙]\n"
 L"1. 설명문, 안내문, 메모 없이 최종 본문만 출력한다.\n"
 L"2. 문서 맨 위에 `제목: 보고서 전체 제목`을 한 줄로 쓰고, 부서와 날짜를 알면 각각 `부서: 부서명`, `날짜: 날짜`를 뒤에 한 줄씩 연속해서 쓴다. 부서나 날짜를 모르면 해당 줄은 생략한다.\n";
 prompt+=L"3. `"+first.first+L"`은 한 보고서 안에서 여러 번 반복될 수 있는 본문 섹션 제목이다.\n";
 prompt+=L"4. `"+first.first+L"`은 배경, 현황, 운영 방안, 기대 효과처럼 본문을 여러 장으로 나누는 데 사용한다.\n";
 prompt+=L"5. 한 문서에는 `"+first.first+L"`이 여러 개 나올 수 있으며, 첫 `"+first.first+L"`이 문서 전체 제목을 대신하지 않는다.\n";
 prompt+=L"6. 맨 위의 제목·부서·날짜 줄에는 스타일 식별자를 붙이지 않는다. 표 행을 제외한 그 밖의 본문 문단은 반드시 "+markers+L" 중 하나로 시작한다.\n";
 prompt+=L"7. `가.`, `나.`, `1.`, `2.`, `①`, `-`, `•` 같은 실제 번호나 기호는 직접 쓰지 않는다.\n"
 L"8. 최종 본문 전체를 하나의 `markdown` 코드블록에 넣는다. 코드블록 안에 별도 코드블록을 중첩하지 않고 JSON, YAML, 마크다운 제목(#)은 쓰지 않는다.\n"
 L"9. 문단은 줄바꿈으로만 구분하고 문단 앞 공백이나 들여쓰기를 넣지 않는다. 제목·부서·날짜 줄 사이에는 빈 줄을 넣지 않는다.\n\n[구조 예시]\n"
 L"* `제목: 2027학년도 사업 운영 계획`\n* `부서: 기획처`\n* `날짜: 2026. 12. 3.`\n";
 prompt+=L"* `"+first.second+L" 배경 및 목적`\n* `"+second.second+L" 추진 배경`\n* `"+third.second+L" 제도 도입 필요`\n* `"+first.second+L" 운영 방안`\n\n[스타일 식별자 규칙]\n"+identifiers;
 prompt+=L"\n[계층 규칙]\n* 문단 계층은 `"+hierarchy+L"` 순서만 사용한다.\n";
 prompt+=L"* 상위 단계를 건너뛰고 하위 단계를 직접 쓰지 않는다.\n"
 L"* 같은 상위 문단 아래에서는 하위 단계를 쓴 뒤 다시 상위 단계로 돌아갈 수 있다.\n\n"
 L"[문체 규칙]\n"
 L"- 전체 문장은 행정 보고서용 개조식 문체로 작성한다.\n"
 L"- 각 문단은 하나의 내용만 포함하도록 짧고 간결하게 작성한다.\n"
 L"- 종결 표현은 `~함`, `~필요`, `~예정`, `~추진`, `~검토`, `~기대`, `~강화`, `~지원` 등 개조식 표현을 우선 사용한다.\n"
 L"- `~합니다`, `~했습니다`, `~이다`, `~입니다` 등의 완결형 서술문은 사용하지 않는다.\n"
 L"- 중복 표현과 수식어는 최소화한다.\n\n"
 L"[표 작성 규칙]\n"
 L"1. 표는 반드시 Markdown pipe table 형식으로 작성한다.\n"
 L"2. 표는 본문과 함께 하나의 `markdown` 코드블록에 넣고 표 앞뒤에 별도 코드블록 구분자를 쓰지 않는다.\n"
 L"3. 표 앞뒤 설명은 일반 문단으로 분리한다.\n"
 L"4. 셀 안 줄바꿈이 필요하면 `<br>`를 사용한다.\n"
 L"5. 병합셀과 복잡한 중첩 표는 쓰지 않는다.\n\n[출력 전 확인]\n";
 prompt+=L"* 문서 맨 위의 제목·부서·날짜 줄과 표 행 외에는 모든 문단이 "+markers+L" 중 하나로 시작하는지 확인한다.\n";
 prompt+=L"* 계층이 `"+hierarchy+L"` 순서를 어기지 않았는지 확인한다.\n";
 prompt+=L"* 실제 번호나 글머리기호를 쓰지 않았는지 확인한다.\n"
 L"* 제목부터 마지막 문단까지 하나의 `markdown` 코드블록에 담고, 표 앞뒤에 별도 코드블록 구분자가 없는지 확인한다.";
 return true;
}
