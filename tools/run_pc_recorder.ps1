# Native PC only. Ctrl+Alt+1 warms the cache model, Ctrl+Alt+2 requests one capture.
[CmdletBinding()]
param([string]$Game = 'E:/xbox360/NCAA14/game', [string]$UserData,
      [switch]$Test, [int]$Seconds = 900, [int]$Every = 10, [string]$Script)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$dir = Join-Path $root 'app/out/pc_census'
$exe = Join-Path $dir 'renut.exe'
if (!(Test-Path $exe)) { throw 'Build with tools\build_pc_recorder.bat first.' }
if (Get-Process renut -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $exe }) {
    throw 'A recorder is already running.'
}
if (!$UserData) { $UserData = Join-Path $root 'out/pc_probe_profile' }
$logs = Join-Path $dir 'logs'
$run = Join-Path $root ("out/recorder/" + (Get-Date -Format 'yyyyMMdd-HHmmss'))
New-Item -ItemType Directory -Force -Path $logs,$run,$UserData | Out-Null
$old = Get-ChildItem -LiteralPath $logs -File -Filter 'miss_*'
if ($old) {
    $backup = New-Item -ItemType Directory -Path (Join-Path $run 'previous')
    foreach ($file in $old) { Move-Item -LiteralPath $file.FullName -Destination $backup.FullName }
}
$log = Join-Path $run 'recorder.log'
$pad = Join-Path $run 'pad.txt'
$options = @("--log_file=$log","--game_data_root=$Game","--user_data_root=$UserData",
    '--window_start_minimized=false','--fullscreen=false','--log_file_writer=false',
    '--banjo_cpu_enhancements=false','--banjo_diag_runtime_census=false')
if ($Test) {
    $options += @('--audio_mute=true',"--nfsmw_captura_cada_s=$Every",'--nfsmw_captura_max=150',"--input_live_file=$pad")
    if ($Script) { $options += "--input_script=$Script" }
}
$options = @($options | ForEach-Object { if ($_ -match ' ') { '"' + $_ + '"' } else { $_ } })
$env:SDL_AUDIO_DRIVER = 'directsound'
$p = Start-Process -FilePath $exe -ArgumentList $options -PassThru -WorkingDirectory $dir -WindowStyle Normal -RedirectStandardError (Join-Path $run 'stderr.txt') -RedirectStandardOutput (Join-Path $run 'stdout.txt')
Write-Output "PID $($p.Id)    $run    $logs"
if ($Test) {
    if (!$p.WaitForExit($Seconds * 1000)) {
        $null = $p.CloseMainWindow()
        if (!$p.WaitForExit(8000)) { $p.Kill() }
    }
    exit $p.ExitCode
}
# Register just the two chords while this process is running.
Add-Type @"
using System;
using System.Runtime.InteropServices;
public static class RecorderKeys {
  [StructLayout(LayoutKind.Sequential)] public struct MSG {
    public IntPtr hwnd; public uint message; public UIntPtr key; public IntPtr lParam;
    public uint time; public int x, y; public uint reserved;
  }
  [DllImport("user32.dll")] public static extern bool RegisterHotKey(IntPtr hwnd,int id,uint mods,uint key);
  [DllImport("user32.dll")] public static extern bool UnregisterHotKey(IntPtr hwnd,int id);
  [DllImport("user32.dll")] static extern bool PeekMessage(out MSG m, IntPtr hwnd,uint lo,uint hi,uint remove);
  public static int Read() { MSG m; return PeekMessage(out m,IntPtr.Zero,0x312,0x312,1) ? (int)m.key.ToUInt32() : 0; }
}
"@
try {
    foreach ($id in 1,2) {
        if (![RecorderKeys]::RegisterHotKey([IntPtr]::Zero,$id,0x4003,(0x30+$id))) {
            Write-Warning "Ctrl+Alt+$id is unavailable. The file triggers in $logs still work."
        }
    }
    Write-Output 'Ctrl+Alt+1 warms the model. Ctrl+Alt+2 records a trace. Wait for two beeps before another.'
    $next = 1
    $busy = $false
    while (!$p.HasExited) {
        $key = [RecorderKeys]::Read()
        if ($key -eq 1) {
            New-Item -ItemType File -Force (Join-Path $logs 'miss_on') | Out-Null
            [Console]::Beep(1200,120)
        }
        if ($key -eq 2 -and !$busy) {
            New-Item -ItemType File -Force (Join-Path $logs 'miss_trace.go') | Out-Null
            $busy = $true
            [Console]::Beep(900,120)
        }
        $file = Join-Path $logs "miss_trace_$next.bin"
        if ($busy -and (Test-Path $file) -and (Get-Item $file).Length -eq 452984832) {
            Write-Output "Saved $file"
            $next++
            $busy = $false
            [Console]::Beep(700,120)
            [Console]::Beep(700,120)
        }
        Start-Sleep -Milliseconds 100
    }
} finally {
    foreach ($id in 1,2) { [void][RecorderKeys]::UnregisterHotKey([IntPtr]::Zero,$id) }
}
