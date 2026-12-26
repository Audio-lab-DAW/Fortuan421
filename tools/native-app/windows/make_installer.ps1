# Makes Fortuan-Windows.exe from the Windows update zip (Fortuan-Native-windows-x64.zip).
#   pwsh tools/native-app/windows/make_installer.ps1 -Zip <zip> -Out <dir> [-Name Fortuan]
# Inno Setup is fetched once, at a fixed version with a fixed checksum, when it is not on the machine.
param([Parameter(Mandatory)][string]$Zip, [string]$Out = "dist", [string]$Name = "Fortuan")
$ErrorActionPreference = 'Stop'
$innoVersion = '6.7.4'
$innoSha = 'a549929319f9120716677c685535ca4671e4b937b5fdc87e2585f32d8eb30e8c'
$tmp = if ($env:RUNNER_TEMP) { $env:RUNNER_TEMP } else { $env:TEMP }
$work = Join-Path $tmp 'fortuan-installer'
Remove-Item $work -Recurse -Force -ErrorAction SilentlyContinue
Expand-Archive -Path $Zip -DestinationPath $work
$exe = Get-ChildItem $work -Recurse -Filter 'Fortuan Native.exe' | Select-Object -First 1
if (-not $exe) { throw "no 'Fortuan Native.exe' in $Zip" }
$version = $exe.VersionInfo.ProductVersion
$raw = $exe.VersionInfo.FileVersionRaw
$fileVersion = '{0}.{1}.{2}.{3}' -f $raw.Major, $raw.Minor, $raw.Build, $raw.Revision

$dir = Join-Path $tmp "inno-$innoVersion"   # always this version, whatever the machine has
$iscc = Join-Path $dir 'ISCC.exe'
if (-not (Test-Path $iscc)) {
  $setup = Join-Path $tmp "innosetup-$innoVersion.exe"
  Invoke-WebRequest "https://github.com/jrsoftware/issrc/releases/download/is-$($innoVersion -replace '\.', '_')/innosetup-$innoVersion.exe" -OutFile $setup
  $got = (Get-FileHash $setup -Algorithm SHA256).Hash.ToLower()
  if ($got -ne $innoSha) { throw "Inno Setup $innoVersion has checksum $got, expected $innoSha" }
  $p = Start-Process $setup -ArgumentList '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', '/SP-', '/CURRENTUSER', "/DIR=`"$dir`"" -Wait -PassThru
  if ($p.ExitCode -ne 0) { throw "Inno Setup's own installer ended with $($p.ExitCode)" }
  if (-not (Test-Path $iscc)) { throw "Inno Setup was installed, but $iscc is not there" }
}
New-Item -ItemType Directory -Force $Out | Out-Null
$outDir = (Resolve-Path $Out).Path
& $iscc /Qp "/DAppName=$Name" "/DAppVersion=$version" "/DFileVersion=$fileVersion" "/DSrc=$($exe.DirectoryName)" "/DOutDir=$outDir" (Join-Path $PSScriptRoot 'fortuan.iss')
if ($LASTEXITCODE -ne 0) { throw "ISCC ended with $LASTEXITCODE" }
$made = Get-Item (Join-Path $outDir 'Fortuan-Windows.exe')
"{0}: {1} {2}, {3:N1} MB" -f $made.Name, $Name, $version, ($made.Length / 1MB)
