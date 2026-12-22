[CmdletBinding()]
param()
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
Add-Type -AssemblyName System.Windows.Forms
Import-Module (Join-Path $PSScriptRoot 'Autotext.psm1') -Force
function Notify([string]$message,[string]$title='BUFS 설치') { [void][Windows.Forms.MessageBox]::Show($message,$title,'OK','Information') }
function Test-RequiredRuntime {
    $base = [Microsoft.Win32.RegistryKey]::OpenBaseKey([Microsoft.Win32.RegistryHive]::LocalMachine, [Microsoft.Win32.RegistryView]::Registry32)
    try {
        $key = $base.OpenSubKey('SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\x86')
        if (-not $key) { return $false }
        try {
            if ($key.GetValue('Installed', 0) -ne 1) { return $false }
            $version = [version](([string]$key.GetValue('Version', '')).TrimStart([char[]]'vV'))
            return $version -ge [version]'14.44.35211.0'
        } catch { return $false } finally { $key.Dispose() }
    } finally { $base.Dispose() }
}
function Test-HwpTypeLibraries {
    # 추가기능이 한글을 호출하려면 두 타입 라이브러리가 등록돼 있고 파일이 있어야 한다.
    foreach ($guid in '{7D2B6F3C-1D95-4E0C-BF5A-5EE564186FBC}', '{2277A13C-9649-4B1F-9AAF-2E10C559032F}') {
        $found = @(Get-ChildItem -LiteralPath "Registry::HKEY_CLASSES_ROOT\TypeLib\$guid" -Recurse -ErrorAction SilentlyContinue |
            Where-Object { $_.PSChildName -in 'win32', 'win64' } |
            Where-Object { $path = [string]$_.GetValue(''); $path -and (Test-Path -LiteralPath $path) })
        if ($found.Count -eq 0) { return $false }
    }
    return $true
}
function Get-HwpExePath {
    try {
        $clsid = (Get-Item -LiteralPath 'Registry::HKEY_CLASSES_ROOT\HWPFrame.HwpObject\CLSID').GetValue('')
        foreach ($root in 'CLSID', 'WOW6432Node\CLSID') {
            $key = Get-Item -LiteralPath "Registry::HKEY_CLASSES_ROOT\$root\$clsid\LocalServer32" -ErrorAction SilentlyContinue
            if ($key -and ([string]$key.GetValue('')) -match '^"?(.+?Hwp\.exe)') { return $Matches[1] }
        }
    } catch {}
    return 'C:\Program Files (x86)\Hnc\Office 2024\HOffice130\Bin\Hwp.exe'
}
function Confirm-HwpClosed {
    $processes = @(Get-Process -Name Hwp -ErrorAction SilentlyContinue)
    if ($processes.Count -eq 0) { return $true }
    $answer = [Windows.Forms.MessageBox]::Show(
        "한글 프로세스가 실행 중입니다. 설치를 계속하려면 한글을 강제 종료해야 합니다.`n`n저장하지 않은 문서의 내용은 사라집니다. 저장을 확인한 뒤 계속하시겠습니까?",
        '한글 종료 확인', [Windows.Forms.MessageBoxButtons]::OKCancel,
        [Windows.Forms.MessageBoxIcon]::Warning, [Windows.Forms.MessageBoxDefaultButton]::Button2)
    if ($answer -ne [Windows.Forms.DialogResult]::OK) { return $false }
    foreach ($process in $processes) {
        try { Stop-Process -Id $process.Id -Force -ErrorAction Stop }
        catch { if (Get-Process -Id $process.Id -ErrorAction SilentlyContinue) { throw } }
    }
    foreach ($process in $processes) { try { $null = $process.WaitForExit(5000) } catch {} }
    if (Get-Process -Name Hwp -ErrorAction SilentlyContinue) { throw '한글을 종료하지 못했습니다. 작업 관리자에서 확인한 뒤 다시 시도해 주세요.' }
    return $true
}

$choice=[Windows.Forms.MessageBox]::Show("DLL과 함께 제공 상용구를 병합하시겠습니까?`n`n예: 기존 상용구를 보존하고 추가합니다.`n아니요: 상용구는 변경하지 않고 DLL만 설치합니다.`n취소: 설치하지 않습니다.",'BUFS 설치', [Windows.Forms.MessageBoxButtons]::YesNoCancel,[Windows.Forms.MessageBoxIcon]::Question,[Windows.Forms.MessageBoxDefaultButton]::Button2)
if($choice -eq [Windows.Forms.DialogResult]::Cancel) { return }
$installAutotext=$choice -eq [Windows.Forms.DialogResult]::Yes
$root=Split-Path -Parent $PSScriptRoot
$sourceDll=Join-Path $root 'release\HwpUserAction.dll'
$sourceIdo=Join-Path $root 'assets\autotext\HWP.IDO'
$sourceBody=Join-Path $root 'assets\autotext\IDIOM'
$destRoot=Join-Path $env:LOCALAPPDATA 'BUFS-HWP-Addon'
$destDll=Join-Path $destRoot 'HwpUserAction.dll'
$settingsRoot=Join-Path $env:APPDATA 'HNC\User\Hwp\60'
$destIdo=Join-Path $settingsRoot 'HWP.IDO'
$destBody=Join-Path $settingsRoot 'IDIOM'
$reg='HKCU:\Software\HNC\HwpUserAction\Modules'
$regName='BUFS에디터'
$created=[System.Collections.Generic.List[string]]::new()
$backups=$null; $oldReg=$null; $regHadValue=$false; $regWritten=$false; $dllWritten=$false; $idoWritten=$false
try {
    if (-not (Test-RequiredRuntime)) {
        $runtimePath = Join-Path $root 'runtime\VC_redist.x86.exe'
        $runtimeLocation = if (Test-Path -LiteralPath $runtimePath -PathType Leaf) { $runtimePath } else { 'https://aka.ms/vc14/vc_redist.x86.exe' }
        [void][Windows.Forms.MessageBox]::Show("이 추가기능에는 Microsoft Visual C++ 재배포 가능 패키지(x86)가 필요합니다.`n`n아래 파일을 실행해 설치한 다음 Install.cmd를 다시 실행해 주세요.`n$runtimeLocation`n`n설치 중 관리자 권한 확인이 나타날 수 있습니다.", '필수 구성 요소 설치', 'OK', 'Information')
        return
    }
    if (-not (Test-HwpTypeLibraries)) {
        $command = "Start-Process `"$(Get-HwpExePath)`" -ArgumentList '-regserver' -Verb RunAs -Wait"
        Write-Host $command
        [void][Windows.Forms.MessageBox]::Show("한글의 타입 라이브러리 등록이 빠져 있어 추가기능이 동작할 수 없습니다. 아직 아무것도 설치하거나 바꾸지 않았습니다.`n`n1. 한글을 모두 닫습니다.`n2. PowerShell에서 아래 명령을 실행하고 관리자 권한 확인에 동의합니다.`n`n$command`n`n3. 한글 창이 열리면 닫습니다.`n4. Install.cmd를 다시 실행합니다.`n`n그래도 같은 안내가 나오면 Windows의 '설치된 앱'에서 한컴오피스를 복구해 주세요.`n(이 창에서 Ctrl+C를 누르면 안내 전체가 복사됩니다.)", '한글 등록 확인', 'OK', 'Warning')
        return
    }
    if (-not (Confirm-HwpClosed)) { return }
    if(-not (Test-Path -LiteralPath $sourceDll -PathType Leaf)) { throw '설치 DLL이 없습니다. 먼저 빌드 또는 설치 패키지를 확인해 주세요.' }
    $merge=$null
    if($installAutotext) {
        if(-not (Test-Path -LiteralPath $sourceIdo -PathType Leaf)) { throw '배포 상용구 파일이 없습니다.' }
        $source=Read-Ido $sourceIdo; $target=Read-Ido $destIdo
        $merge=Merge-Ido $target $source $sourceBody $destBody
    }
    New-Item -ItemType Directory -Force -Path $destRoot | Out-Null
    $backupRoot=Join-Path $destRoot 'backups'
    $backups=Join-Path $backupRoot (Get-Date -Format 'yyyyMMdd-HHmmss-fffffff')
    New-Item -ItemType Directory -Force -Path $backups | Out-Null
    $dllExists=Test-Path -LiteralPath $destDll -PathType Leaf
    if($dllExists){Copy-Item -LiteralPath $destDll -Destination (Join-Path $backups 'HwpUserAction.dll')}
    $idoExists=$installAutotext -and (Test-Path -LiteralPath $destIdo -PathType Leaf)
    if($idoExists){Copy-Item -LiteralPath $destIdo -Destination (Join-Path $backups 'HWP.IDO')}
    if(Test-Path -LiteralPath $reg){$key=Get-Item -LiteralPath $reg; if($key.GetValueNames() -contains $regName){$regHadValue=$true;$oldReg=$key.GetValue($regName)}}
    $backupRecord=@{registered_before=$regHadValue;previous_path=$oldReg;ido_before=$idoExists;dll_before=$dllExists;time=(Get-Date).ToString('o')} | ConvertTo-Json
    [IO.File]::WriteAllText((Join-Path $backups 'installation.json'),$backupRecord,[Text.UTF8Encoding]::new($true))
    if (-not (Confirm-HwpClosed)) { return }
    if($installAutotext){
        New-Item -ItemType Directory -Force -Path $destBody | Out-Null
        foreach($item in $merge.Copies){ $stream=[IO.File]::Open($item.Destination,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None); $created.Add($item.Destination); try { $inputStream=[IO.File]::OpenRead($item.Source); try { $inputStream.CopyTo($stream) } finally { $inputStream.Dispose() } } finally { $stream.Dispose() } }
        $temp=Join-Path $settingsRoot ('.HWP-'+[guid]::NewGuid().ToString('N')+'.tmp')
        [IO.File]::WriteAllLines($temp,$merge.Lines,[Text.Encoding]::ASCII)
        try { $idoWritten=$true; Move-Item -LiteralPath $temp -Destination $destIdo -Force } finally { if(Test-Path -LiteralPath $temp){Remove-Item -LiteralPath $temp -Force} }
    }
    $dllWritten=$true; Copy-Item -LiteralPath $sourceDll -Destination $destDll -Force
    New-Item -Path $reg -Force | Out-Null
    $regWritten=$true; New-ItemProperty -Path $reg -Name $regName -Value $destDll -PropertyType String -Force | Out-Null
    if($installAutotext){Notify "설치 완료. 상용구 $($merge.Added)개를 추가하고 기존 항목 또는 파일과 겹친 $($merge.Conflicts)개는 유지했습니다.`n백업: $backups`n한글을 다시 시작해 주세요."}
    else {Notify "DLL 설치 완료. 상용구는 변경하지 않았습니다.`n백업: $backups`n한글을 다시 시작해 주세요."}
} catch {
    $errorMessage=$_.Exception.Message; $restoreErrors=[System.Collections.Generic.List[string]]::new()
    try { if($regWritten){if($regHadValue){New-ItemProperty -Path $reg -Name $regName -Value $oldReg -PropertyType String -Force | Out-Null}else{Remove-ItemProperty -Path $reg -Name $regName -ErrorAction Stop}} } catch {$restoreErrors.Add('등록')}
    try { if($dllWritten){if($dllExists){Copy-Item -LiteralPath (Join-Path $backups 'HwpUserAction.dll') -Destination $destDll -Force}else{Remove-Item -LiteralPath $destDll -Force}} } catch {$restoreErrors.Add('DLL')}
    try { if($idoWritten){if($idoExists){Copy-Item -LiteralPath (Join-Path $backups 'HWP.IDO') -Destination $destIdo -Force}else{Remove-Item -LiteralPath $destIdo -Force}} } catch {$restoreErrors.Add('상용구 목록')}
    foreach($path in $created){try{Remove-Item -LiteralPath $path -Force -ErrorAction Stop}catch{$restoreErrors.Add("본문 파일: $path")}}
    $extra=if($restoreErrors.Count){"`n복원 실패: $($restoreErrors -join ', ')`n백업: $backups"}else{''}
    [void][Windows.Forms.MessageBox]::Show("설치하지 못했습니다: $errorMessage$extra",'BUFS 설치 오류','OK','Error')
    throw
}
