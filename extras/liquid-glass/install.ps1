# Windows PowerShell 5.1+ or PowerShell 7
[CmdletBinding()]
param([Parameter(Mandatory=$true)][string]$Package)
$ErrorActionPreference = 'Stop'
$source = (Resolve-Path -LiteralPath $Package).Path
$target = Join-Path $env:LOCALAPPDATA 'Programs\vlc-liquid-glass'
$exe = Join-Path $target 'vlc.exe'
foreach ($name in 'vlc.exe','vlc-cache-gen.exe','plugins\gui\libqt_plugin.dll','graphite.qss','portable\vlcrc','fonts\Inter-Regular.ttf') {
    if (!(Test-Path -LiteralPath (Join-Path $source $name) -PathType Leaf)) { throw "Missing $name in package" }
}
if (Test-Path -LiteralPath $target) { throw "Already installed in $target. Uninstall that copy first." }
New-Item -ItemType Directory -Path $target | Out-Null
Get-ChildItem -LiteralPath $source -Force | Copy-Item -Destination $target -Recurse
$cache = Start-Process (Join-Path $target 'vlc-cache-gen.exe') -ArgumentList ('"' + $target + '\plugins"') -WindowStyle Hidden -PassThru -Wait
if ($cache.ExitCode -ne 0) { throw "VLC plugin cache failed. Exit $($cache.ExitCode)" }
$shell = New-Object -ComObject WScript.Shell
foreach ($location in 'Desktop','Programs') {
    $link = $shell.CreateShortcut((Join-Path ([Environment]::GetFolderPath($location)) 'VLC Liquid Glass.lnk'))
    $link.TargetPath = $exe
    $link.WorkingDirectory = $target
    $link.IconLocation = "$target\liquid-glass.ico,0"
    $link.Arguments = '--no-one-instance'
    $link.Description = 'VLC Liquid Glass'
    $link.Save()
}
Write-Output $exe
