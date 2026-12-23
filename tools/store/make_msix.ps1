# Packs the Windows app (the unzipped folder "Fortuan Native") as an unsigned .msix for the Microsoft Store, which signs it.
#   pwsh tools/store/make_msix.ps1 -App "x/Fortuan Native" -Version 1.837 -Build 779 -Out Fortuan-Store.msix
param([Parameter(Mandatory)][string]$App, [Parameter(Mandatory)][string]$Version, [Parameter(Mandatory)][int]$Build,
      [Parameter(Mandatory)][string]$Out, [string]$Name, [string]$Publisher, [string]$PublisherName, [string]$DisplayName)
$ErrorActionPreference = 'Stop'
# without Partner Center's values the package is only good for a test
if (!$Name) { $Name = 'Fortuan.StoreTest' }
if (!$Publisher) { $Publisher = 'CN=Fortuan Store Test' }
if (!$PublisherName) { $PublisherName = 'Fortuan Store Test' }
if (!$DisplayName) { $DisplayName = 'Fortuan' }
if ($Version -notmatch '^[1-9]\d*\.\d+$') { throw "version '$Version' is not like 1.837" }
$full = "$Version.$Build.0"   # the Store wants 0 as the last number

$sdk = Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\bin\10.*\x64\makeappx.exe" |
  Sort-Object { [version]$_.Directory.Parent.Name } | Select-Object -Last 1 | ForEach-Object DirectoryName
if (!$sdk) { throw 'The Windows SDK is not installed' }
function Run($exe) { & "$sdk\$exe" @args | Out-Host; if ($LASTEXITCODE) { throw "$exe failed ($LASTEXITCODE)" } }

$dir = Join-Path ([IO.Path]::GetTempPath()) "fortuan-msix-$PID"
New-Item -ItemType Directory $dir | Out-Null
Copy-Item "$App\*" $dir -Recurse
Copy-Item "$PSScriptRoot\assets" $dir -Recurse
Copy-Item "$PSScriptRoot\..\..\LICENSE", "$PSScriptRoot\..\..\NOTICE.md", "$PSScriptRoot\..\..\PRIVACY.md" $dir
$m = Get-Content "$PSScriptRoot\AppxManifest.xml" -Raw
$v = @{ NAME = $Name; PUBLISHER = $Publisher; VERSION = $full; DISPLAYNAME = $DisplayName; PUBLISHERNAME = $PublisherName }
foreach ($k in $v.Keys) { $m = $m.Replace("@$k@", [Security.SecurityElement]::Escape($v[$k])) }
[IO.File]::WriteAllText("$dir\AppxManifest.xml", $m)

# resources.pri: which picture for which screen
$cfg = "$dir.priconfig.xml"
Run makepri.exe createconfig /cf $cfg /dq en-US /o
Run makepri.exe new /pr $dir /cf $cfg /mn "$dir\AppxManifest.xml" /of "$dir\resources.pri" /o
Run makeappx.exe pack /d $dir /p $Out /o
Remove-Item $dir, $cfg -Recurse -Force
Write-Host "$Out  $Name  $full"
