# 注销南风输入法 TSF 文本服务
param([string]$Config = "Debug")
$root = Split-Path -Parent $PSScriptRoot
$dll = Join-Path $root "build\tsf\SouthWindInput.dll"
if (-not (Test-Path $dll)) {
    Write-Error "DLL 不存在: $dll"
    exit 1
}
$p = Start-Process regsvr32 -ArgumentList "/u", "/s", "`"$dll`"" -Wait -PassThru
if ($p.ExitCode -ne 0) {
    Write-Error "regsvr32 /u 失败 code=$($p.ExitCode)"
    exit $p.ExitCode
}
Write-Host "OK: 南风输入法已注销"
