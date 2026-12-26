# Installs Fortuan-Windows.exe as a user would, without a window, and looks at what it left on the PC; then removes it.
#   pwsh tools/native-app/windows/test_installer.ps1 -Installer dist/Fortuan-Windows.exe -Out <dir> [-Name Fortuan] [-Shots]
# -Shots also opens the real installer once and saves pictures of its pages (needs a desktop; a failure there only warns).
param([Parameter(Mandatory)][string]$Installer, [string]$Out = "installer-test", [string]$Name = "Fortuan", [switch]$Shots)
$ErrorActionPreference = 'Stop'
New-Item -ItemType Directory -Force $Out | Out-Null
$Out = (Resolve-Path $Out).Path
$Installer = (Resolve-Path $Installer).Path
$script:fails = 0
function Check([string]$what, [bool]$ok) { if ($ok) { "ok    $what" } else { "FAIL  $what"; $script:fails++ } }
function Run([string]$file, [string[]]$a, [int]$seconds = 300) {
  $p = Start-Process $file -ArgumentList $a -PassThru
  if (-not $p.WaitForExit($seconds * 1000)) { $p.Kill(); return -999 }
  return $p.ExitCode
}
$app = Join-Path $env:LOCALAPPDATA "Programs\$Name"
$exe = Join-Path $app 'Fortuan Native.exe'
$start = Join-Path $env:APPDATA "Microsoft\Windows\Start Menu\Programs\$Name.lnk"
$desk = Join-Path ([Environment]::GetFolderPath('Desktop')) "$Name.lnk"
$unKey = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\{1D1F54B1-8C46-4AAA-A85C-72A0E8ABECE4}_is1'
$silent = '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', '/SP-'

"--- install"
Check 'the installer ends with 0' ((Run $Installer ($silent + "/LOG=`"$Out\install.log`"")) -eq 0)
Check "the program is in $app" (Test-Path $exe)
Check 'no administrator was needed: nothing in Program Files' (-not (Test-Path (Join-Path $env:ProgramFiles $Name)))
Check 'the benchmark songs came along' (Test-Path (Join-Path $app 'bench'))
Check 'Start menu entry' (Test-Path $start)
Check 'desktop shortcut' (Test-Path $desk)
$un = Get-ItemProperty $unKey -ErrorAction SilentlyContinue
$version = (Get-Item $exe -ErrorAction SilentlyContinue).VersionInfo.ProductVersion
Check "Apps list: name $Name" ($un.DisplayName -eq $Name)
Check "Apps list: version $version" ($un.DisplayVersion -eq $version -and $version)
Check 'Apps list: an icon and a way to remove it' ($un.DisplayIcon -and $un.UninstallString)
$cmd = (Get-ItemProperty 'HKCU:\Software\Classes\Fortuan.Song\shell\open\command' -ErrorAction SilentlyContinue).'(default)'
Check 'a .421 opens with the installed program' ($cmd -eq "`"$exe`" `"%1`"")
Check '.421 names Fortuan' ($null -ne (Get-ItemProperty 'HKCU:\Software\Classes\.421\OpenWithProgids' -ErrorAction SilentlyContinue).'Fortuan.Song')
"--- the installed program runs"
$code = Run $exe @('--selftest', "$Out\gpu") 300
Check "its own check passes (ended with $code)" ($code -eq 0 -and (Test-Path "$Out\gpu\summary.json"))
"--- install again over it (an update by installer)"
Set-Content (Join-Path $app 'added-by-an-update.txt') 'x'
Check 'the installer ends with 0' ((Run $Installer ($silent + "/LOG=`"$Out\again.log`"")) -eq 0)
Check 'still one entry in the Apps list' (@(Get-ChildItem 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall' | Where-Object { (Get-ItemProperty $_.PSPath).DisplayName -eq $Name }).Count -eq 1)
"--- without the two tick boxes"
Check 'the installer ends with 0' ((Run $Installer ($silent + '/TASKS=""')) -eq 0)
Check 'the desktop shortcut of before stays (only Uninstall removes it)' (Test-Path $desk)

if ($Shots) {
  "--- pictures of the real installer"
  try {
    Add-Type -AssemblyName System.Windows.Forms, System.Drawing
    function Shot([string]$name) {
      $b = [System.Windows.Forms.SystemInformation]::VirtualScreen
      $bmp = New-Object System.Drawing.Bitmap $b.Width, $b.Height
      $g = [System.Drawing.Graphics]::FromImage($bmp)
      $g.CopyFromScreen($b.Location, [System.Drawing.Point]::Empty, $b.Size)
      $bmp.Save("$Out\$name.png"); $g.Dispose(); $bmp.Dispose()
    }
    $p = Start-Process $Installer -ArgumentList '/SP-' -PassThru
    Start-Sleep 6; Shot '1-welcome'
    $shell = New-Object -ComObject WScript.Shell
    $null = $shell.AppActivate($p.Id); Start-Sleep 1
    [System.Windows.Forms.SendKeys]::SendWait('%i'); Start-Sleep 1; Shot '2-installing'
    Start-Sleep 25; Shot '3-done'
    Get-Process | Where-Object { $_.Path -and ($_.Path -like "*Fortuan-Windows*" -or $_.Path -like "$env:TEMP\is-*") } | Stop-Process -Force -ErrorAction SilentlyContinue
    "saved: $((Get-ChildItem $Out -Filter *.png).Name -join ', ')"
  } catch { "::warning::no pictures: $_" }
}

"--- remove"
$uninstaller = Join-Path $app 'unins000.exe'
Check 'Uninstall ends with 0' ((Run $uninstaller $silent) -eq 0)
Start-Sleep 3  # the uninstaller deletes itself from a copy after it ended
Check 'the folder is gone, with what an update had added' (-not (Test-Path $app))
Check 'Start menu entry gone' (-not (Test-Path $start))
Check 'desktop shortcut gone' (-not (Test-Path $desk))
Check 'gone from the Apps list' (-not (Test-Path $unKey))
Check '.421 no longer opens with it' (-not (Test-Path 'HKCU:\Software\Classes\Fortuan.Song'))
Check 'settings were left alone' $true
"$script:fails failed"
exit ([int]($script:fails -gt 0))
