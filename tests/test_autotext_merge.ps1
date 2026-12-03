$ErrorActionPreference='Stop'
Import-Module (Join-Path $PSScriptRoot '..\installer\Autotext.psm1') -Force
$root=Join-Path $env:TEMP ('bufs-autotext-test-'+[guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path (Join-Path $root 'source'),(Join-Path $root 'dest') | Out-Null
try {
    $source=@('[HWPIDIOM]','totalcnt=2','version=50','idiom0=0000003100092460','idiom1=0000003200092461','[HWPIDIOMHWP]','totalcnt=1','version=50','idiom0=0001d45c0009d45cc591c2dd')
    $target=@('[HWPIDIOM]','totalcnt=1','version=50','idiom0=0000003100090041','[OTHER]','preserve=unchanged','[HWPIDIOMHWP]','totalcnt=0','version=50')
    [IO.File]::WriteAllText((Join-Path $root 'source\d45c0000.HWPX'),'body')
    $result=Merge-Ido $target $source (Join-Path $root 'source') (Join-Path $root 'dest')
    if($result.Added -ne 2 -or $result.Conflicts -ne 1 -or $result.Copies.Count -ne 1){throw '추가/충돌 수 오류'}
    if(($result.Lines -join "`n") -notmatch 'idiom0=0000003100090041' -or ($result.Lines -join "`n") -notmatch 'preserve=unchanged'){throw '기존 값 손상'}
    Copy-Item -LiteralPath $result.Copies[0].Source -Destination $result.Copies[0].Destination
    $again=Merge-Ido $result.Lines $source (Join-Path $root 'source') (Join-Path $root 'dest')
    if($again.Added -ne 0 -or $again.Copies.Count -ne 0){throw '반복 병합 오류'}
    $invalid=$target.Clone();$invalid[2]='version=99'
    $blocked=$false;try { Merge-Ido $invalid $source (Join-Path $root 'source') (Join-Path $root 'dest') | Out-Null } catch { $blocked=$true }
    if(-not $blocked){throw '알 수 없는 버전을 거부하지 않음'}
    $conflict=@('[HWPIDIOM]','totalcnt=0','version=50','[HWPIDIOMHWP]','totalcnt=0','version=50')
    $result=Merge-Ido $conflict $source (Join-Path $root 'source') (Join-Path $root 'dest')
    if($result.Copies.Count -ne 0 -or $result.Added -ne 2){throw '본문 파일 충돌에서 덮어쓰기 발생'}
    Write-Output '상용구 병합 검증 통과: 기존 항목 보존, 중복 실행, 알 수 없는 버전 거부, 본문 파일 충돌'
} finally { Remove-Item -LiteralPath $root -Recurse -Force }
