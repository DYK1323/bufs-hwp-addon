#include "../HwpUserAction/native_html_table.h"
#include <cassert>

int main() {
 std::vector<std::vector<std::wstring>> rows;
 assert(ParseNativeHtmlTable(L" \n<TABLE class='x'><thead><tr><th>이름</th><th>내용</th></tr></thead><tbody><tr><td><b>홍길동</b></td><td>A &amp; B<br/>다음 &#xAC00; &#39;x&#39;</td></tr></tbody></TABLE>\r\n",rows));
 assert(rows.size()==2 && rows[0].size()==2);
 assert(rows[0][0]==L"이름" && rows[1][0]==L"홍길동" && rows[1][1]==L"A & B\r\n다음 가 'x'");
 assert(ParseNativeHtmlTable(L"<table><tr><td colspan=1>1</td></tr></table>",rows));
 assert(rows.size()==1 && rows[0][0]==L"1");
 assert(ParseNativeHtmlTable(L"<table><tr><td>앞<p>첫째 <b>강조</b></p>\n <p>둘째</p><div>셋째<div>넷째</div>다섯째</div>뒤</td></tr></table>",rows));
 assert(rows[0][0]==L"앞\r\n첫째 강조\r\n둘째\r\n셋째\r\n넷째\r\n다섯째\r\n뒤");
 assert(!ParseNativeHtmlTable(L"<table><tr><td rowspan='2'>1</td></tr></table>",rows) && rows.empty());
 assert(!ParseNativeHtmlTable(L"<table><tr><td>1</td><td>2</td></tr><tr><td>3</td></tr></table>",rows));
 assert(!ParseNativeHtmlTable(L"<table><tr><td><table><tr><td>x</td></tr></table></td></tr></table>",rows));
 assert(!ParseNativeHtmlTable(L"<table><tr><td>A &unknown;</td></tr></table>",rows));
 assert(ParseNativeHtmlTable(L"<table><tr><td>R&D활성화 지원 71명, A & B</td></tr></table>",rows));
 assert(rows[0][0]==L"R&D활성화 지원 71명, A & B");
 assert(!ParseNativeHtmlTable(L"<table><tr><td>A</tr></table>",rows));
 assert(!ParseNativeHtmlTable(L"before<table><tr><td>A</td></tr></table>",rows));
 assert(!ParseNativeHtmlTable(L"<table><tr><td>A</td></tr></table>after",rows));
 assert(!ParseNativeHtmlTable(L"<table><tr><td><img src='x'></td></tr></table>",rows));
 std::vector<NativeHtmlTableMerge> merges;
 assert(ParseNativeHtmlTable(L"<table><tr><th rowspan='2' colspan='2'>머리</th><th>끝</th></tr><tr><td>값</td></tr><tr><td>가</td><td colspan='2'>나</td></tr></table>",rows,&merges));
 assert(rows.size()==3 && rows[0].size()==3 && merges.size()==2);
 assert(rows[0][0]==L"머리" && rows[0][1].empty() && rows[0][2]==L"끝");
 assert(rows[1][0].empty() && rows[1][1].empty() && rows[1][2]==L"값");
 assert(rows[2][0]==L"가" && rows[2][1]==L"나" && rows[2][2].empty());
 assert(merges[0].row==0 && merges[0].col==0 && merges[0].rowspan==2 && merges[0].colspan==2);
 assert(merges[1].row==2 && merges[1].col==1 && merges[1].rowspan==1 && merges[1].colspan==2);
 assert(ParseNativeHtmlTable(L"<table><tr><td rowspan='2'>x</td></tr><tr></tr></table>",rows,&merges));
 assert(rows.size()==2 && rows[1][0].empty() && merges.size()==1);
 assert(!ParseNativeHtmlTable(L"<table><tr><td rowspan='2'>x</td></tr></table>",rows,&merges) && rows.empty() && merges.empty());
 assert(!ParseNativeHtmlTable(L"<table><tr><td>a</td><td rowspan='2'>b</td><td>c</td></tr><tr><td colspan='2'>d</td><td>e</td></tr></table>",rows,&merges));
 assert(!ParseNativeHtmlTable(L"<table><tr><td colspan='0'>x</td></tr></table>",rows,&merges));
 assert(!ParseNativeHtmlTable(L"<table><tr><td rowspan='2x'>x</td></tr></table>",rows,&merges));
 assert(!ParseNativeHtmlTable(L"<table><tr><td colspan='101'>x</td></tr></table>",rows,&merges));
 assert(!ParseNativeHtmlTable(L"<table><tr><td rowspan='1' rowspan='1'>x</td></tr></table>",rows,&merges));
 assert(!ParseNativeHtmlTable(L"<table><tr><td colspan='2'>x</td></tr></table>",rows));

 // A multi-section administrative report: six columns, two header rows,
 // adjacent horizontal and vertical merges, and mixed Korean/English text.
 const std::wstring report=LR"HTML(
<table class="report" border="1">
  <thead>
    <tr><th rowspan="2">구분</th><th colspan="3">2027 업무 계획</th><th rowspan="2">상태</th><th rowspan="2">비고</th></tr>
    <tr><th>분류</th><th>담당</th><th>일정</th></tr>
  </thead>
  <tbody>
    <tr>
      <td rowspan="2">기획 &amp; 운영</td><td>사전 조사</td><td>기획팀<br>Planning</td>
      <td>1~3월</td><td>진행</td><td><p>수요 조사</p><p>결과 &lt;보고&gt;</p></td>
    </tr>
    <tr><td>추진 계획</td><td>홍길동</td><td>4월</td><td>예정</td><td></td></tr>
    <tr><td colspan="2">예산 &amp; 집행</td><td>재무팀</td><td>5월</td><td>완료</td><td>총액 &#49;00만원</td></tr>
    <tr><td>평가</td><td>만족도</td><td>QA</td><td>12월</td><td>예정</td><td><div>1차</div><div>2차<br/>결과</div></td></tr>
  </tbody>
</table>
)HTML";
 assert(ParseNativeHtmlTable(report,rows,&merges));
 const std::vector<std::vector<std::wstring>> expected={
  {L"구분",L"2027 업무 계획",L"",L"",L"상태",L"비고"},
  {L"",L"분류",L"담당",L"일정",L"",L""},
  {L"기획 & 운영",L"사전 조사",L"기획팀\r\nPlanning",L"1~3월",L"진행",L"수요 조사\r\n결과 <보고>"},
  {L"",L"추진 계획",L"홍길동",L"4월",L"예정",L""},
  {L"예산 & 집행",L"",L"재무팀",L"5월",L"완료",L"총액 100만원"},
  {L"평가",L"만족도",L"QA",L"12월",L"예정",L"1차\r\n2차\r\n결과"}
 };
 assert(rows==expected && merges.size()==6);
 const NativeHtmlTableMerge expectedMerges[]={
  {0,0,2,1},{0,1,1,3},{0,4,2,1},{0,5,2,1},{2,0,2,1},{4,0,1,2}
 };
 for(size_t i=0;i<merges.size();++i){
  assert(merges[i].row==expectedMerges[i].row && merges[i].col==expectedMerges[i].col);
  assert(merges[i].rowspan==expectedMerges[i].rowspan && merges[i].colspan==expectedMerges[i].colspan);
 }
}
