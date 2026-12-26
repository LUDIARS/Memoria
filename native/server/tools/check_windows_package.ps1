# Domain: native-foundation
# memoria-server の一式 (cmake --install … --component memoria-server) が、ほかの Windows の PC でも動く形かを確かめる。CI の windows が使う
param([Parameter(Mandatory)][string]$Package)
$ErrorActionPreference = 'Stop'
$folder = (Resolve-Path -LiteralPath $Package).Path

# 1. Windows に初めから入っている物のほかは、全部が一式の中にある。この機械の System32 や PATH で見つかっても、相手の PC にあるとは限らない
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$dumpbin = & $vswhere -latest -products * -find '**\Hostx64\x64\dumpbin.exe' | Select-Object -First 1
if (-not $dumpbin) { throw 'dumpbin が無い' }
$ofWindows = '^(api-ms-win-.*|kernel32|user32|advapi32|ws2_32|iphlpapi|psapi|wevtapi|crypt32|bcrypt|ole32|oleaut32|shell32|shlwapi|wlanapi|winhttp|ntdll|gdi32|secur32|dbghelp|version|userenv|rpcrt4|sechost|ucrtbase)\.dll$'
$missing = foreach ($file in Get-ChildItem -LiteralPath $folder -File | Where-Object Extension -In '.exe', '.dll') {
  $needed = & $dumpbin /nologo /dependents $file.FullName | Select-String -Pattern '^\s+(\S+\.dll)\s*$' | ForEach-Object { $_.Matches[0].Groups[1].Value }
  foreach ($name in $needed) {
    if ($name -notmatch $ofWindows -and -not (Test-Path -LiteralPath (Join-Path $folder $name))) { "$($file.Name) -> $name" }
  }
}
Get-ChildItem -LiteralPath $folder -Recurse -File | ForEach-Object { '{0,12:N0}  {1}' -f $_.Length, $_.FullName.Substring($folder.Length + 1) }
if ($missing) { throw "一式に無い DLL がある: $($missing -join ', ')" }

# 2. PATH が System32 だけでも起動し、決めたアドレスで画面のファイルまで配る
$data = Join-Path ([IO.Path]::GetTempPath()) "memoria-package-$PID"
New-Item -ItemType Directory -Path $data | Out-Null
$probe = [Net.Sockets.TcpListener]::new([Net.IPAddress]::Loopback, 0)
$probe.Start()
$port = $probe.LocalEndpoint.Port
$probe.Stop()
$start = [Diagnostics.ProcessStartInfo]::new((Join-Path $folder 'memoria-server.exe'))
$start.WorkingDirectory = $data
$start.UseShellExecute = $false
$start.Environment.Clear()
$settings = @{
  SystemRoot = $env:SystemRoot; SystemDrive = $env:SystemDrive; TEMP = $data; TMP = $data; USERPROFILE = $data; PATH = (Join-Path $env:SystemRoot 'System32')
  MEMORIA_PORT = "$port"; MEMORIA_LISTEN_ADDRESS = '127.0.0.1'; MEMORIA_DATA = $data; MEMORIA_MQTT_BROKER = 'off'; MEMORIA_WIFI_LOCATION = 'off'
}
foreach ($name in $settings.Keys) { $start.Environment[$name] = $settings[$name] }
$server = [Diagnostics.Process]::Start($start)
try {
  $until = [DateTime]::UtcNow.AddSeconds(60)
  while ($true) {
    if ($server.HasExited) { throw "本体が終了コード $($server.ExitCode) で終わった" }
    try { $health = Invoke-WebRequest -Uri "http://127.0.0.1:$port/api/health" -TimeoutSec 5; break } catch { if ([DateTime]::UtcNow -gt $until) { throw }; Start-Sleep -Milliseconds 200 }
  }
  $script = Invoke-WebRequest -Uri "http://127.0.0.1:$port/ui/assets/ui.js" -TimeoutSec 5
  if ($health.StatusCode -ne 200 -or $script.StatusCode -ne 200) { throw '答えが 200 ではない' }
  Write-Host "一式だけで動いた (port $port)"
} finally {
  if (-not $server.HasExited) { $server.Kill(); $server.WaitForExit() }
  Remove-Item -LiteralPath $data -Recurse -Force -ErrorAction SilentlyContinue
}
