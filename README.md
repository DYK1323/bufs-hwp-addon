# BUFS native Hancom add-on

Python 실행 없이 한글 UserAction DLL 안에서 표 설정·자동화, Markdown 표 변환, 스타일 관리, 일괄처리 및 캡션 기능을 실행한다. 설정, 양식, 로고는 이 추가기능 전용 폴더인 `%APPDATA%/BUFS-HWP-Addon`에만 저장한다. 기존 Python Editor의 `%APPDATA%/BUFS-HWP-Editor`는 읽거나 쓰지 않으며 자동으로 가져오지도 않는다.

처음 실행할 때 `%APPDATA%/BUFS-HWP-Addon`에 표 설정 파일이 없으면 DLL에 포함된 기본 설정으로 생성한다. 기존 설정 파일은 유지하며, 일부 파일만 있는 경우 기존 활성 설정을 기준으로 없는 파일을 생성한다. 기본값은 빌드 시 `table-settings.json`에서 DLL에 포함된다.

`./build.ps1`로 x86 DLL을 빌드한다. Visual Studio 2022 C++ Build Tools, MFC, Windows SDK가 필요하다. 기본 출력은 `release/HwpUserAction.dll`이다.

기존 BUFS 시험 추가 기능은 사용 안 함으로 바꾸고 새 DLL을 한글의 COM 추가 기능으로 등록한 뒤 한글을 다시 시작한다. 문서마당이 표시되면 문서를 먼저 열고 BUFS 탭을 사용한다. 처음에는 복사한 문서에서 확인한다.

설정 창은 기본 설정, 제목셀, 선 프리셋, 색상 프리셋, 캡션 설정 탭을 제공한다. 캡션 원클릭은 제목에서 표 또는 그림 번호를 인식해 캡션을 만든다. 기존 프리셋에 이름은 같지만 값이 다른 색상이나 선이 있다면 공통 라이브러리로의 이관 시 차이가 자동 복원되지 않는다.

다른 PC에서 개발하려면 저장소를 복제하고 위 빌드 도구를 설치한 뒤 PowerShell에서 `./build.ps1`을 실행한다. DLL 빌드 결과물과 `%APPDATA%/BUFS-HWP-Addon`의 사용자 설정은 Git에 포함되지 않는다. 기존 설정을 옮기려면 원본을 보관하고 대상 PC의 설정과 충돌하지 않도록 해당 폴더를 별도로 복사한다. 한글에서 사용하려면 빌드한 DLL을 대상 PC의 COM 추가 기능에 등록해야 한다.

Markdown 변환 전 원문을 Windows 임시 폴더의 UTF-8 파일로 백업한다. 변환이 중단되면 안내된 복구 파일과 한글의 실행 취소를 사용한다.

`Markdown/HTML → 표`는 선택한 Markdown 표 또는 HTML `<table>` 텍스트를 한글 표로 변환한다. 일괄처리에서도 선택 범위 안의 완전한 표를 변환하며 동일한 표 설정과 셀 스타일 규칙을 적용한다. HTML의 `rowspan`과 `colspan` 병합을 처리하며 각 병합 영역은 최대 64칸이다. 병합 변환은 한글에서의 통합 검증이 아직 필요하다. 글자 서식은 일반 텍스트로 변환하고 `<br>`은 줄바꿈으로 처리한다. 중첩 표, 불완전한 격자 및 지원하지 않는 태그나 문자 엔티티가 있으면 해당 HTML 표를 변환하지 않는다. 일괄처리에서는 표의 시작부터 끝까지 전체 문단을 선택해야 한다.

`Objects`, `Image`, UserAction 인터페이스/리소스 기반은 한컴 개발자 포럼의 HncUserAction.zip 공개 예제에서 가져왔다: https://forum.developer.hancom.com/t/addon-useraction/1348 . 새 표 처리와 설정 코드는 native_tables.cpp, native_presets.cpp, 리본 구성은 UserActions.cpp에 있다. 예제의 라이선스/재배포 조건은 상용 배포 전에 별도 확인해야 한다.

제목행은 현재 첫 행만 지원하며, Markdown 셀 내부 서식은 일반 텍스트로 삽입한다.

일괄처리의 대제목 번호박스는 기본 HWPX 양식을 최초 실행 시 `%APPDATA%/BUFS-HWP-Addon/templates/builtin/대제목_번호박스.hwpx`에 생성한다. 스타일 편집에서 별도 HWPX 양식을 지정할 수 있다. 양식은 기본 양식과 같은 표 구조와 `{{no}}`, `{{header}}`, `{{bufs_title}}` 표식을 유지해야 한다. 양식 파일은 한글에 포함된 압축 라이브러리로 처리하며, 임시 파일은 처리 후 삭제한다.

사용자 승인으로 글자·본문 상용구 원본을 assets/autotext에 보관한다. DLL에는 포함하지 않으며, 공통 상용구 설치·병합 기능은 아직 구현되지 않았다.

`tests/test_style_roundtrip.py`는 기존 Python 편집기와 네이티브 시험 실행 파일을 함께 사용하는 통합 시험으로, 이 독립 폴더만으로 실행할 수 없다. 독립 DLL 빌드에는 필요하지 않다.

## 설치 도구 시험 버전

설치 패키지에는 Microsoft Visual C++ 재배포 가능 패키지(x86)가 `runtime/VC_redist.x86.exe`로 포함된다. 필요한 버전이 없으면 설치 도구가 해당 파일을 먼저 실행하도록 안내한다. 런타임 설치 후 `Install.cmd`를 다시 실행한다. 소스 저장소에서 직접 설치하는 경우에는 [Microsoft 공식 다운로드](https://aka.ms/vc14/vc_redist.x86.exe)를 이용한다.

`release/HwpUserAction.dll`을 빌드한 후 한글을 종료하고 `powershell -NoProfile -ExecutionPolicy Bypass -File .\installer\Install.ps1`을 실행한다. 상용구 병합에 동의하지 않으면 DLL 등록만 진행하며, 취소하면 변경하지 않는다. 동의하면 기존 글자·본문 상용구의 준말 및 본문 파일 충돌은 덮어쓰지 않고 건너뛴다. 기존 DLL과 HWP.IDO는 `%LOCALAPPDATA%\BUFS-HWP-Addon\backups`에 보관한다. DLL은 `%LOCALAPPDATA%\BUFS-HWP-Addon\HwpUserAction.dll`에 복사하고 현재 사용자 한글 추가기능 등록을 갱신한다.

현재 도구는 시험 단계다. 상용구 파일의 형식은 현재 관찰된 버전 50만 지원하며 다른 형식은 중단한다. 기존 파일의 준말·본문 파일 충돌은 자동 교체하지 않는다. 다른 PC의 기존 설정을 대상으로 한 실제 설치·병합 및 한글 추가기능 활성화 검증은 아직 수행하지 않았다. 별도의 사용자 동의 없는 자동 업데이트도 아직 없다.

추가기능 실행이 실패하면 기능, 단계, 한글 버전, 오류 내용을 오류창에 표시하고 `%APPDATA%/BUFS-HWP-Addon/diagnostic.log`에 기록한다.

## 용어통일 도우미 시험 기능

BUFS 탭의 `용어통일`을 누르면 한글과 함께 사용하는 별도 창이 열린다. `용어집 관리`에서 권장 용어 하나에 바꿀 표현 여러 개를 등록하고, `검사` 탭에서 권장 용어 묶음을 선택하거나 등록된 모든 묶음을 한 번에 검사한다. 결과는 권장 용어와 표현별로 거르고 쪽 번호와 앞뒤 문맥을 확인할 수 있다. 결과를 선택하면 검증된 위치로 이동한다. 용어집은 `%APPDATA%/BUFS-HWP-Addon/terminology.json`에 저장된다.

이번 단계에서는 검색과 이동만 제공한다. 창이 비활성화되거나 문서 편집 가능성이 생기면 이전 검색 결과의 이동을 막으므로 다시 검사해야 한다. 문서 상태 확인 과정에서 변경이 없어도 재검사를 요청할 수 있다. 한글의 모든 개체와 영역에 대한 검색 완전성은 보장하지 않는다. 치환, 조사 변경, 예외 지정, 색상 및 메모 표시는 아직 제공하지 않는다.
