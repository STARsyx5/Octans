[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Path,
    [string]$Cli = (Join-Path $env:ProgramFiles 'Octans\octans-cli.exe'),
    [switch]$Install,
    [switch]$AllowActive,
    [switch]$NoReload
)

$ErrorActionPreference = 'Stop'
$Cli = (Get-Item -LiteralPath $Cli -ErrorAction Stop).FullName
$source = Get-Item -LiteralPath $Path -ErrorAction Stop
$directory = Join-Path $env:APPDATA 'Octans'
$target = Join-Path $directory 'devices.ini'
$utf8 = [Text.UTF8Encoding]::new($false, $true)
# GetEncoding(0) 在 .NET Framework 与 .NET 中均表示 Windows 系统 ANSI 代码页。
$ansi = [Text.Encoding]::GetEncoding(0)

function Read-DeviceText([string]$File) {
    $bytes = [IO.File]::ReadAllBytes($File)
    if ($bytes.Length -gt 262144) { throw '文件超过引擎允许的 256 KB。' }
    if ($bytes.Length -ge 2 -and $bytes[0] -eq 255 -and $bytes[1] -eq 254) {
        $content = [Text.UnicodeEncoding]::new($false, $true, $true).GetString($bytes, 2, $bytes.Length - 2)
    } else {
        $text = $bytes
        if ($bytes.Length -ge 3 -and $bytes[0] -eq 239 -and $bytes[1] -eq 187 -and $bytes[2] -eq 191) {
            $text = [byte[]]::new($bytes.Length - 3)
            [Array]::Copy($bytes, 3, $text, 0, $text.Length)
        }
        # 与引擎一致：优先严格 UTF-8，旧版 ANSI 文件按系统代码页回退。
        try { $content = $utf8.GetString($text) }
        catch [Text.DecoderFallbackException] { $content = $ansi.GetString($text) }
    }
    if ($content.Contains([char]0)) { throw '检测到空字符，请检查编码。' }
    return $content
}

function Read-DeviceRules([string]$File) {
    $rows = @(& $Cli list-rules $File)
    if ($LASTEXITCODE -ne 0) { throw '引擎无法解析规则，请检查版本、模板名和文件内容。' }
    return $rows
}

$rule = Read-DeviceText $source.FullName
$section = $null
$fields = @{}
$identity = 'vid','pid','usage_page','usage','interface','name','kind','conn','brand'
$protocol = 'tx','req_hex','req_len','checksum','resp_head','batt_offset','batt_mode','chg_offset','chg_mask','chg_eq'
foreach ($line in ($rule -split '[\r\n]+')) {
    $line = $line.Trim(' ', [char]9)
    if (!$line -or $line.StartsWith(';') -or $line.StartsWith('#')) { continue }
    if ($line -match '^\[([a-zA-Z0-9_-]{1,63})\]$') {
        if ($section) { throw '一次只能导入一个设备。' }
        $section = $Matches[1]
        continue
    }
    if (!$section -or $line -notmatch '^([a-zA-Z_]+) *= *([^;\x00-\x1f]+)$') { throw "规则格式错误 $line" }
    $key = $Matches[1]
    $value = $Matches[2].Trim(' ')
    if (!$value -or $fields.ContainsKey($key) -or $key -notin ($identity + $protocol + 'proto')) {
        throw "字段为空、重复或未支持 $key"
    }
    $fields[$key] = $value
}
foreach ($key in 'vid','pid','usage_page','usage') {
    if ($fields[$key] -notmatch '^[0-9a-f]{4}$' -or $fields[$key] -in '0000','FFFF') { throw "必须精确指定 $key" }
}
if ($fields.usage_page -notmatch '^FF' -or $fields.interface -notmatch '^\d{1,3}$' -or [int]$fields.interface -gt 127) {
    throw '仅接受明确的厂商用途页和接口号。'
}
if ("$($fields.vid):$($fields.pid)" -in '3554:FA09','A8A5:2255') { throw '该接收器有特殊保护，请使用内置协议。' }
if (!$fields.name -or $fields.name.Length -gt 63 -or $fields.brand.Length -gt 31 -or
    $fields.kind -notin 'mouse','keyboard','headset','earbuds','gamepad','stylus','speaker' -or
    $fields.conn -notin '2.4g','wired','nearlink','bluetooth') { throw '设备名称、类型或连接方式无效。' }

if ($fields.proto) {
    if ($fields.proto -notmatch '^[a-z0-9_]{1,63}$' -or ($protocol | Where-Object { $fields.ContainsKey($_) })) {
        throw '内置模板不能与收发字段混用。'
    }
} else {
    if ($fields.tx -notin 'listen','feature','output','output_intr' -or
        $fields.resp_head -notmatch '^[0-9a-f]{2}( [0-9a-f]{2}){0,15}$' -or
        $fields.batt_mode -notin 'percent','step10','step5','scale255','mv_be','mv_le' -or
        $fields.batt_offset -notmatch '^[0-9]{1,2}$' -or [int]$fields.batt_offset -ge 96 -or
        [int]$fields.batt_offset -lt ($fields.resp_head -split ' ').Count) { throw '响应头、电量偏移或解析模式无效。' }
    if ($fields.chg_offset -or $fields.chg_mask -or $fields.chg_eq) {
        if ($fields.chg_offset -notmatch '^[0-9]{1,2}$' -or [int]$fields.chg_offset -ge 96 -or
            [bool]$fields.chg_mask -eq [bool]$fields.chg_eq -or
            ($fields.chg_mask + $fields.chg_eq) -notmatch '^[0-9a-f]{2}$' -or $fields.chg_mask -eq '00') {
            throw '充电状态必须提供偏移和一个有效的掩码或匹配值。'
        }
    }
    if ($fields.tx -in 'output','output_intr' -or $fields.req_hex -or $fields.req_len -or $fields.checksum) {
        if ($fields.tx -eq 'listen' -or $fields.req_hex -notmatch '^[0-9a-f]{2}( [0-9a-f]{2}){0,84}$' -or
            $fields.req_len -notmatch '^[0-9]{1,2}$' -or [int]$fields.req_len -gt 96 -or
            [int]$fields.req_len -lt ($fields.req_hex -split ' ').Count -or
            ($fields.checksum -and $fields.checksum -notin 'xor_all','compx_55','sum_mod256') -or
            ($fields.checksum -eq 'compx_55' -and [int]$fields.req_len -lt 17)) { throw '请求内容、长度或校验方式无效。' }
    }
}

$parsed = @(Read-DeviceRules $source.FullName)
if ($parsed.Count -ne 1) { throw '引擎必须识别出一条有效规则。' }
Write-Output $parsed[0]
$lock = $null
try {
    if ($Install) {
        [void][IO.Directory]::CreateDirectory($directory)
        # 用独立锁文件串行化整个读取、冲突检查与替换过程。锁文件保留，避免删除时发生竞态。
        $lockPath = Join-Path $directory 'devices.import.lock'
        $deadline = [DateTime]::UtcNow.AddSeconds(10)
        while (!$lock) {
            try {
                $lock = [IO.File]::Open($lockPath, 'OpenOrCreate', 'ReadWrite', [IO.FileShare]::None)
            } catch [IO.IOException] {
                if ([DateTime]::UtcNow -ge $deadline) { throw '另一个导入正在保存规则，请稍后重试。' }
                Start-Sleep -Milliseconds 50
            }
        }
    }
    $exists = [IO.File]::Exists($target)
$original = if ($exists) { Read-DeviceText $target } else { '' }
if ($original -match ('(?im)^[ \t]*\[[ \t]*' + [regex]::Escape($section) + '[ \t]*\]')) {
    throw '同名规则已存在，未覆盖。'
}
$existing = @()
if ($original.Trim() -and $original -match '(?m)^\s*\[') {
    $existing = @(Read-DeviceRules $target)
    foreach ($row in $existing) {
        $parts = $row -split '\t'
        if ($parts.Count -ne 7) { throw '无法确认旧规则的匹配范围。' }
        if ($parts[4] -eq '自动') { continue }
        $device = $parts[1] -split ':'
        $usage = $parts[3] -split ':'
        if ($device[0] -in 'FFFF',$fields.vid -and $device[1] -in 'FFFF',$fields.pid -and
            [int]$parts[2] -in -1,([int]$fields.interface) -and $usage[0] -in '0000',$fields.usage_page -and
            $usage[1] -in '0000',$fields.usage) { throw "与已有手动规则重叠 $($parts[0])" }
    }
    if ($existing.Count -ge 32) { throw '规则已达 32 条，请先复核旧规则。' }
}
$merged = $original + [Environment]::NewLine + $rule + [Environment]::NewLine
if ([Text.Encoding]::Unicode.GetByteCount($merged) + 2 -gt 262144) { throw '合并后文件过大。' }
if (!$Install) { Write-Output '离线校验通过，未安装，未读取设备。'; return }
# 不依赖可能受终端代码页影响的本地化 stdout 做授权判定。
# 内置模板可能主动查询，统一要求显式授权；仅明确的 tx=listen 自定义规则免授权。
$active = !$fields.tx -or $fields.tx -ne 'listen'
if ($active -and !$AllowActive) { throw '主动查询或内置模板需要确认协议并显式传入 -AllowActive。' }

[void][IO.Directory]::CreateDirectory($directory)
$token = [guid]::NewGuid().ToString('N')
$temp = Join-Path $directory "devices-$token.tmp"
try {
    [IO.File]::WriteAllText($temp, $merged, [Text.Encoding]::Unicode)
    $loaded = @(Read-DeviceRules $temp)
    if ($loaded.Count -ne ($existing.Count + 1) -or $loaded[-1] -cne $parsed[0]) { throw '合并校验失败，未改动原文件。' }
    for ($index = 0; $index -lt $existing.Count; ++$index) {
        if ($loaded[$index] -cne $existing[$index]) { throw '旧规则解析结果有变化，取消保存。' }
    }
    if ($exists) {
        $backup = "$target.$(Get-Date -Format yyyyMMdd-HHmmss)-$token.bak"
        # 独立锁串行化合作写入；允许删除共享以兼容 File.Replace，并在替换前再次核对路径内容。
        $guard = [IO.File]::Open($target, 'Open', 'Read', ([IO.FileShare]::Read -bor [IO.FileShare]::Delete))
        try {
            if ((Read-DeviceText $target) -cne $original) { throw '原文件已被修改，请重新检查。' }
            [IO.File]::Replace($temp, $target, $backup)
        } finally { $guard.Dispose() }
        Write-Output "原文件备份 $backup"
    } else {
        [IO.File]::Move($temp, $target)
    }
} finally {
    if ([IO.File]::Exists($temp)) { [IO.File]::Delete($temp) }
}
Write-Output "已保存 [$section] 到 $target"
if (!$NoReload) { & $Cli reload-rules }
} finally {
    if ($lock) { $lock.Dispose() }
}
