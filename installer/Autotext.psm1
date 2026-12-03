Set-StrictMode -Version Latest

function Read-Ido($Path) {
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) { return @() }
    $bytes = [IO.File]::ReadAllBytes($Path)
    if ($bytes | Where-Object { $_ -gt 127 -or $_ -eq 0 }) { throw "지원하지 않는 상용구 파일 인코딩: $Path" }
    return @([IO.File]::ReadAllLines($Path, [Text.Encoding]::ASCII))
}

function Get-IdoSection($Lines, [string]$Name) {
    $start = -1; $end = $Lines.Count
    for ($i=0; $i -lt $Lines.Count; $i++) {
        if ($Lines[$i] -match '^\s*\[([^\]]+)\]\s*$') {
            if ($start -ge 0) { $end = $i; break }
            if ($Matches[1] -ieq $Name) { $start = $i }
        }
    }
    $entries = [System.Collections.Generic.List[string]]::new()
    if ($start -ge 0) {
        $count = $null; $version = $null
        for ($i=$start+1; $i -lt $end; $i++) {
            $line=$Lines[$i]
            if ($line -match '^totalcnt=(\d+)\s*$') { if ($null -ne $count) { throw "중복 항목 수: $Name" }; $count=[int]$Matches[1] }
            elseif ($line -match '^version=(\d+)\s*$') { if ($null -ne $version) { throw "중복 버전: $Name" }; $version=[int]$Matches[1] }
            elseif ($line -match '^idiom(\d+)=([0-9a-fA-F]+)\s*$') {
                if ([int]$Matches[1] -ne $entries.Count) { throw "상용구 순서 오류: $Name" }
                $v=$Matches[2].ToLowerInvariant()
                if ($v.Length -lt 12 -or $v.Length % 4 -ne 0 -or $v.IndexOf('0009',4) -lt 8 -or $v.IndexOf('0009',4) % 4 -ne 0) { throw "지원하지 않는 상용구 형식: $Name" }
                $entries.Add($v)
            } elseif ($line.Trim() -ne '') { throw "지원하지 않는 상용구 설정: $Name" }
        }
        if ($null -eq $count -or $count -ne $entries.Count -or $version -ne 50) { throw "지원하지 않는 상용구 버전 또는 항목 수: $Name" }
    }
    return [pscustomobject]@{ Start=$start; End=$end; Entries=$entries }
}

function Get-IdoKey([string]$Value) {
    $split=$Value.IndexOf('0009',4)
    return $Value.Substring(4,$split-4).ToLowerInvariant()
}

function Merge-Ido([string[]]$TargetLines, [string[]]$SourceLines, [string]$SourceBody, [string]$TargetBody) {
    $lines=[System.Collections.Generic.List[string]]::new()
    foreach ($line in $TargetLines) { $lines.Add($line) }
    $copies=[System.Collections.Generic.List[object]]::new()
    $added=0; $conflicts=0
    foreach ($name in @('HWPIDIOM','HWPIDIOMHWP')) {
        $source=Get-IdoSection $SourceLines $name
        if ($source.Start -lt 0) { throw "배포 상용구 항목이 없습니다: $name" }
        $target=Get-IdoSection $lines.ToArray() $name
        $keys=@{}
        foreach($v in $target.Entries) { $keys[(Get-IdoKey $v)]=$true }
        foreach($v in $source.Entries) {
            $key=Get-IdoKey $v
            if ($keys.ContainsKey($key)) { $conflicts++; continue }
            if ($name -eq 'HWPIDIOMHWP') {
                $filename=$key.PadRight(8,'0')+'.HWPX'
                $src=Join-Path $SourceBody $filename; $dst=Join-Path $TargetBody $filename
                if (-not (Test-Path -LiteralPath $src -PathType Leaf)) { throw "본문 상용구 파일이 없습니다: $filename" }
                if (Test-Path -LiteralPath $dst) { $conflicts++; continue }
                $copies.Add([pscustomobject]@{Source=$src; Destination=$dst})
            }
            $target.Entries.Add($v); $keys[$key]=$true; $added++
        }
        $block=[System.Collections.Generic.List[string]]::new(); $block.Add("[$name]"); $block.Add("totalcnt=$($target.Entries.Count)"); $block.Add('version=50')
        for($i=0;$i -lt $target.Entries.Count;$i++) { $block.Add("idiom$i=$($target.Entries[$i])") }
        if($target.Start -ge 0) { $lines.RemoveRange($target.Start,$target.End-$target.Start); $lines.InsertRange($target.Start,$block) }
        else { $lines.AddRange($block) }
    }
    return [pscustomobject]@{ Lines=$lines.ToArray(); Copies=$copies.ToArray(); Added=$added; Conflicts=$conflicts }
}
Export-ModuleMember -Function Read-Ido,Get-IdoSection,Get-IdoKey,Merge-Ido
