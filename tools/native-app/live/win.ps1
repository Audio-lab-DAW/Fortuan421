# win.ps1 OLD_ZIP: the published old app finds, downloads and installs the newest release, then opens by itself
param([string]$Zip)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
Add-Type 'using System; using System.Runtime.InteropServices; public class U { [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] static extern IntPtr GetMenu(IntPtr h); [DllImport("user32.dll")] static extern IntPtr GetSubMenu(IntPtr m, int i); [DllImport("user32.dll")] static extern int GetMenuItemCount(IntPtr m);
  [DllImport("user32.dll")] static extern uint GetMenuItemID(IntPtr m, int i); [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetMenuStringW(IntPtr m, uint i, System.Text.StringBuilder s, int n, uint f);
  public static uint Find(IntPtr h, string t) { var m = GetMenu(h); for (int i = 0; i < GetMenuItemCount(m); i++) { var s = GetSubMenu(m, i); for (int j = 0; j < GetMenuItemCount(s); j++) { var b = new System.Text.StringBuilder(200); GetMenuStringW(s, (uint)j, b, 200, 0x400); if (b.ToString().Replace("&", "").StartsWith(t)) return GetMenuItemID(s, j); } } return 0; } }'
New-Item -ItemType Directory -Force shots, inst | Out-Null
function Shot($n) { try { $b = [System.Windows.Forms.SystemInformation]::VirtualScreen; $i = New-Object System.Drawing.Bitmap $b.Width, $b.Height; $g = [System.Drawing.Graphics]::FromImage($i); $g.CopyFromScreen($b.X, $b.Y, 0, 0, $i.Size); $i.Save("$pwd\shots\$n.png")
  $k = 900 / $i.Width; $t = New-Object System.Drawing.Bitmap $i, 900, ([int]($i.Height * $k)); $ms = New-Object System.IO.MemoryStream; $t.Save($ms, [System.Drawing.Imaging.ImageFormat]::Jpeg)
  Write-Host "SHOT $n $([Convert]::ToBase64String($ms.ToArray()))" } catch { "shot: $_" } }
Expand-Archive $Zip inst -Force
$exe = (Resolve-Path 'inst\Fortuan Native\Fortuan Native.exe').Path
function Ver { Start-Process $exe -ArgumentList '--update-probe', "$pwd\v.txt" -Wait; (Get-Content v.txt -Raw).Trim() }
function App { Get-Process 'Fortuan Native' -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $exe } }
$old = Ver
$m = Invoke-RestMethod "https://github.com/$env:GITHUB_REPOSITORY/releases/latest/download/fortuan-native-manifest.json"
if ($m -is [string]) { $m = $m | ConvertFrom-Json }
$new = "$($m.version) $($m.build)"
"installed: $old   published: $new"
if ($old -eq $new) { 'nothing newer is published'; exit 1 }
$p = Start-Process $exe -PassThru
$t0 = Get-Date
for ($i = 1; $i -le 9; $i++) { Start-Sleep -Milliseconds 700; Shot "0-start$i-$([int]((Get-Date) - $t0).TotalMilliseconds)" }
while (((Get-Date) - $t0).TotalSeconds -lt 15) { Start-Sleep -Milliseconds 200 }
Shot '1-found'
Get-Content "$env:APPDATA\Fortuan Native\update-log.txt" -Raw -ErrorAction SilentlyContinue
$set = "$env:APPDATA\Fortuan Native"
$p.Refresh(); "window: $($p.MainWindowHandle) '$($p.MainWindowTitle)' responding $($p.Responding)"
function Files { Get-ChildItem $set -Recurse -File -ErrorAction SilentlyContinue | Select-Object -First 12 | ForEach-Object { "  $($_.FullName.Substring($set.Length)) $($_.Length)" } }
Files
$closed = $false
if ($env:FN_LIVE_MENU) { $id = [U]::Find($p.MainWindowHandle, 'Check for Updates'); "menu: $id"; [U]::PostMessage($p.MainWindowHandle, 0x111, [IntPtr][int]$id, [IntPtr]0) | Out-Null; Start-Sleep 5; Shot '1b-menu' }
for ($i = 0; $i -lt 12; $i++) {
  $p.Refresh(); if ($p.HasExited) { $closed = $true; break }
  if ($p.MainWindowHandle -ne 0) { [U]::PostMessage($p.MainWindowHandle, 0x100, [IntPtr]13, [IntPtr]1) | Out-Null; [U]::PostMessage($p.MainWindowHandle, 0x101, [IntPtr]13, [IntPtr]1) | Out-Null }
  Start-Sleep 1; if ($i -lt 6) { Shot "2-step$i" }; Start-Sleep 3
}
"the old app closed: $closed"
if (-not $closed) { Shot '3-stuck'; Files; Stop-Process $p; 'FAIL'; exit 1 }
Get-Content "$env:APPDATA\Fortuan Native\update-log.txt" -Raw -ErrorAction SilentlyContinue
$q = $null
for ($i = 0; $i -lt 60 -and -not $q; $i++) { Start-Sleep 1; $q = App | Where-Object { $_.Id -ne $p.Id } | Select-Object -First 1 }
"the new version opened by itself: $([bool]$q)"
Start-Sleep 12; Shot '4-after'
$up = $q -and -not $q.HasExited
"it stays open: $up"
if ($up) { Stop-Process $q; Start-Sleep 2 }
$now = Ver
"installed now: $now"
if ($now -eq $new -and $up) { 'PASS' } else { 'FAIL'; exit 1 }
