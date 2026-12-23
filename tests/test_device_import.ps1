param([string]$Cli = "$PSScriptRoot\..\build\octans-cli.exe")
$ErrorActionPreference = 'Stop'
$importer = "$PSScriptRoot\..\.agents\skills\octans-device\Import-Device.ps1"
$previous = $env:APPDATA
$root = Join-Path ([IO.Path]::GetTempPath()) "Octans-$([guid]::NewGuid())"
$source = Join-Path $root '测试规则.ini'
$target = Join-Path $root 'Octans\devices.ini'
$sample = @'
[demo_1]
name=测试耳机
kind=headset
conn=2.4g
vid=FEEE
pid=1200
interface=1
usage_page=FF02
usage=0002
tx=listen
resp_head=01 32
batt_mode=percent
batt_offset=3
'@
function Assert-ImportBlocked([string]$Rule) {
    $before = [IO.File]::ReadAllBytes($target)
    [IO.File]::WriteAllText($source, $Rule)
    $blocked = $false
    try { & $importer -Path $source -Cli $Cli -Install -NoReload | Out-Null }
    catch { $blocked = $true }
    if (!$blocked -or ![Linq.Enumerable]::SequenceEqual($before, [IO.File]::ReadAllBytes($target))) {
        throw "拒绝测试失败 $Rule"
    }
}
$jobs = @()
try {
    [void][IO.Directory]::CreateDirectory($root)
    $env:APPDATA = $root
    [IO.File]::WriteAllText($source, $sample)
    & $importer -Path $source -Cli $Cli | Out-Null
    if (Test-Path -LiteralPath $target) { throw '离线检查写入了配置。' }
    & $importer -Path $source -Cli $Cli -Install -NoReload | Out-Null
    $rows = @(& $Cli list-rules)
    if ($rows.Count -ne 1 -or $rows[0] -notmatch '测试耳机') { throw '首次导入失败。' }
    $other = $sample.Replace('demo_1','demo_2')
    $second = $other.Replace('1200','1201').Replace('耳机','鼠标').Replace('headset','mouse')
    Assert-ImportBlocked $sample
    Assert-ImportBlocked $other
    Assert-ImportBlocked $second.Replace('1201','FFFF')
    Assert-ImportBlocked $second.Replace('listen','feature')
    Assert-ImportBlocked $second.Replace('FF02','0001')
    Assert-ImportBlocked $second.Replace('1201','FA09').Replace('FEEE','3554')
    Assert-ImportBlocked $second.Replace('batt_offset=3','batt_offset=1')
    Assert-ImportBlocked ($second + [Environment]::NewLine + $sample)
    [IO.File]::WriteAllText($source, $second)
    & $importer -Path $source -Cli $Cli -Install -NoReload | Out-Null
    $after = @(& $Cli list-rules)
    if ($after.Count -ne 2 -or $after[0] -cne $rows[0] -or $after[1] -notmatch '测试鼠标') { throw '重新加载失败。' }
    $backup = Get-ChildItem -LiteralPath "$root\Octans" -Filter '*.bak'
    if (!$backup -or (& $Cli list-rules $backup.FullName) -cne $rows[0]) { throw '备份无效。' }
    [IO.File]::Copy($backup.FullName, $target, $true)
    if ((& $Cli list-rules) -cne $rows[0]) { throw '还原失败。' }
    function Assert-RulesFail([string]$File, [string]$Message) {
        try { & $Cli list-rules $File 2>$null | Out-Null }
        catch [Management.Automation.RemoteException] { }
        if ($LASTEXITCODE -eq 0) { throw $Message }
    }
    # 模板授权不能依赖中文 stdout：即使控制台被设为 CP936，主动模板也必须要求授权。
    $template = $sample.Replace('demo_1','template_active').Replace('1200','1205')
    foreach ($old in 'tx','resp_head','batt_mode','batt_offset') {
        $template = [regex]::Replace($template, "(?m)^$old=[^\r\n]*(\r?\n|$)", '')
    }
    $template = $template.TrimEnd() + [Environment]::NewLine + 'proto=razer_pa'
    [IO.File]::WriteAllText($source, $template)
    $oldCodePage = [Console]::OutputEncoding
    $blockedTemplate = $false
    try {
        [Console]::OutputEncoding = [Text.Encoding]::GetEncoding(936)
        & $importer -Path $source -Cli $Cli -Install -NoReload | Out-Null
    } catch {
        $blockedTemplate = $true
    } finally { [Console]::OutputEncoding = $oldCodePage }
    if (!$blockedTemplate) { throw 'CP936 控制台下主动内置模板未被拒绝。' }
    & $importer -Path $source -Cli $Cli -Install -NoReload -AllowActive | Out-Null
    $templateRows = @(& $Cli list-rules)
    if ($LASTEXITCODE -ne 0 -or $templateRows.Count -ne 2 -or $templateRows[1] -notmatch 'template_active') {
        throw '显式授权后主动模板安装失败。'
    }
    Assert-RulesFail (Join-Path $root 'missing.ini') '缺失规则文件必须返回失败。'
    $broken = Join-Path $root 'broken.ini'
    [IO.File]::WriteAllText($broken, 'not a rule')
    Assert-RulesFail $broken '无有效规则的文件必须返回失败。'
    $ansiTarget = Join-Path $root 'Octans\ansi.ini'
    $ansiRule = $sample.Replace('demo_1','legacy_1').Replace('测试耳机','旧鼠标').Replace('headset','mouse')
    # 引擎以 CP_ACP 回退，因此测试必须使用同一系统代码页，不能固定为 CP936。
    [IO.File]::WriteAllText($ansiTarget, $ansiRule, [Text.Encoding]::GetEncoding(0))
    $legacyName = [string][char]0x65e7 + [string][char]0x9f20 + [string][char]0x6807
    $ansiRows = @(& $Cli list-rules $ansiTarget)
    if ($LASTEXITCODE -ne 0 -or $ansiRows.Count -ne 1 -or
        ($ansiRows[0] -split "`t")[-1] -cne $legacyName) {
        throw '引擎未正确读取系统 ANSI 规则。'
    }
    if ($ansiRows[0].IndexOf([char]0xFFFD) -ge 0) { throw 'ANSI 输出包含替换字符。' }
    [IO.File]::WriteAllText($source, $sample.Replace('demo_1','ansi_import').Replace('1200','1204'))
    [IO.File]::Copy($ansiTarget, $target, $true)
    try { & $importer -Path $source -Cli $Cli -Install -NoReload | Out-Null }
    catch { throw '导入器未兼容既有中文 ANSI 配置。' }
    # 成功保存允许把旧 ANSI 内容转为 UTF-16；这里核验旧规则语义没有变化。
    $ansiAfter = @(& $Cli list-rules)
    if ($ansiAfter.Count -ne 2 -or ($ansiAfter[0] -split "`t")[-1] -cne $legacyName -or
        $ansiAfter[1] -notmatch 'ansi_import') {
        throw 'ANSI 配置未能保留旧规则并追加新规则。'
    }
    # 已存在但内容损坏的默认配置也必须返回失败。
    $savedAnsiText = [IO.File]::ReadAllText($target)
    [IO.File]::WriteAllText($target, 'not a rule')
    try { & $Cli list-rules 2>$null | Out-Null }
    catch [Management.Automation.RemoteException] { }
    if ($LASTEXITCODE -eq 0) { throw '损坏的默认配置必须返回失败。' }
    [IO.File]::WriteAllText($target, $savedAnsiText, [Text.Encoding]::Unicode)
    if ((@(& $Cli list-rules)).Count -ne 2) { throw '还原 ANSI 测试配置失败。' }
    # 两个合作进程同时导入不同设备时，独立锁必须让两条规则都保留。
    $raceA = Join-Path $root 'race-a.ini'
    $raceB = Join-Path $root 'race-b.ini'
    [IO.File]::WriteAllText($raceA, $sample.Replace('demo_1','race_1').Replace('1200','1202'))
    [IO.File]::WriteAllText($raceB, $sample.Replace('demo_1','race_2').Replace('1200','1203'))
    $jobs += Start-Job -ScriptBlock {
        param($Importer, $Rule, $Executable)
        & $Importer -Path $Rule -Cli $Executable -Install -NoReload
    } -ArgumentList $importer, $raceA, $Cli
    $jobs += Start-Job -ScriptBlock {
        param($Importer, $Rule, $Executable)
        & $Importer -Path $Rule -Cli $Executable -Install -NoReload
    } -ArgumentList $importer, $raceB, $Cli
    foreach ($job in $jobs) {
        if (!(Wait-Job $job -Timeout 30)) { throw '并发导入超时。' }
        if ($job.State -ne 'Completed') { Receive-Job $job; throw '并发导入失败。' }
        Receive-Job $job | Out-Null
    }
    $raced = @(& $Cli list-rules)
    if ($raced.Count -ne 4 -or !($raced -match ([string][char]0x65e7 + [string][char]0x9f20 + [string][char]0x6807)) -or
        !($raced -match 'race_1') -or !($raced -match 'race_2')) {
        throw "并发导入丢失规则：期望 4 条，实际 $($raced.Count) 条；$($raced -join ' | ')"
    }
    Write-Output '用户规则导入、拒绝、备份、重载、还原、ANSI 兼容与并发检查通过。'
} finally {
    foreach ($job in $jobs) {
        if ($job.State -eq 'Running') { Stop-Job $job }
        Remove-Job $job -Force -ErrorAction SilentlyContinue
    }
    $env:APPDATA = $previous
    if ((Split-Path $root -Parent) -eq [IO.Path]::GetTempPath().TrimEnd('\') -and
        (Split-Path $root -Leaf) -match '^Octans-[0-9a-f-]{36}$') {
        Remove-Item -LiteralPath $root -Recurse -Force
    }
}
