# 注册南风输入法 TSF 文本服务
param([string]$Config = "Debug")
$root = Split-Path -Parent $PSScriptRoot
$dll = Join-Path $root "build\tsf\SouthWindInput.dll"
if (-not (Test-Path $dll)) {
    Write-Error "DLL 不存在: $dll（请先运行 tools\build.bat）"
    exit 1
}
$p = Start-Process regsvr32 -ArgumentList "/s", "`"$dll`"" -Wait -PassThru
if ($p.ExitCode -ne 0) {
    Write-Error "regsvr32 失败 code=$($p.ExitCode)（若为 5/拒绝访问，请以管理员运行）"
    exit $p.ExitCode
}
Write-Host "OK: 南风输入法已注册"
Write-Host "下一步：设置 → 时间和语言 → 语言 → 中文(简体，中国) → 键盘 → 添加『南风输入法』"
