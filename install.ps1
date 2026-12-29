# Install Blood-slides for the current user. This needs no administrator rights.
# Use:  powershell -ExecutionPolicy Bypass -File install.ps1
#
# The script does four things. uninstall.ps1 removes the same four things.
#   1. It copies blood-slides.exe to the install folder.
#   2. It makes a shortcut in the Start menu.
#   3. It tells Windows which picture types the program can open.
#   4. It adds the program to the list of default apps.
# The script does not change the default viewer. Windows lets only the user do this in Settings > Default apps.
# You can run the script again, for example after a new build.
#
# A test can give other places for the three parameters. Then the script does not touch the real ones.
# The code works in Windows PowerShell 5.1.

param(
    [string]$InstallDir = (Join-Path $env:LOCALAPPDATA 'Programs\Blood-slides'),
    [string]$RegistryRoot = 'HKCU:\Software',
    [string]$StartMenuDir = (Join-Path $env:APPDATA 'Microsoft\Windows\Start Menu\Programs')
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

# ---------------------------------------------------------------- names

# uninstall.ps1 has the same names and the same list of types. Change both files together.
$ProgId = 'BloodSlides.Picture'
$AppName = 'Blood-slides'
$ExeName = 'blood-slides.exe'

# The program can open each of these types. src/folder.blood has the full list of the program.
# The `image` package of Blood reads jpg, png, gif, bmp, webp, qoi and ppm. Windows reads the others.
$Types = @(
    'jpg', 'jpeg', 'jpe', 'jfif', 'png', 'gif', 'bmp', 'dib', 'webp', 'tif', 'tiff', 'heic', 'heif', 'qoi', 'ppm',
    'dng', 'cr2', 'cr3', 'nef', 'arw', 'orf', 'rw2', 'raf'
)

# This key belongs to the program. It also remembers which keys and folders the script made.
$RegistryRoot = $RegistryRoot.TrimEnd('\')
$OwnKey = Join-Path $RegistryRoot $AppName

# ---------------------------------------------------------------- helpers

# Remember a key or a folder that did not exist before. uninstall.ps1 reads these lists.
# `$script:Made` keeps the first keys until the key of the program exists.
$script:Made = @{ NewKeys = @(); NewFolders = @() }
function Save-Made([string]$List, [string]$Path) {
    $script:Made[$List] += $Path
    if (-not (Test-Path -LiteralPath $OwnKey)) { return }
    $old = @((Get-Item -LiteralPath $OwnKey).GetValue($List, @()))
    $all = [string[]](@($old + $script:Made[$List]) | Select-Object -Unique)
    New-ItemProperty -LiteralPath $OwnKey -Name $List -Value $all -PropertyType MultiString -Force | Out-Null
}

# Make a registry key and the keys above it. An existing key keeps its values.
function Add-Key([string]$Path) {
    if (Test-Path -LiteralPath $Path) { return }
    Add-Key (Split-Path -Path $Path -Parent)
    New-Item -Path $Path | Out-Null
    Save-Made 'NewKeys' $Path
}

# Make a folder and the folders above it.
function Add-Folder([string]$Path) {
    if (Test-Path -LiteralPath $Path) { return }
    Add-Folder (Split-Path -Path $Path -Parent)
    New-Item -ItemType Directory -Path $Path | Out-Null
    Save-Made 'NewFolders' $Path
}

# Write one text value. The name '(default)' is the value without a name.
function Set-Text([string]$Path, [string]$Name, [string]$Text) {
    Add-Key $Path
    New-ItemProperty -LiteralPath $Path -Name $Name -Value $Text -PropertyType String -Force | Out-Null
}

# Change a short path to a full path. The registry and the shortcut need full paths.
function Get-FullPath([string]$Path) {
    $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Path).TrimEnd('\')
}

# Tell File Explorer that the file types changed. Without this, it can show the old list until the next sign-in.
function Update-Explorer {
    $code = '[DllImport("shell32.dll")] public static extern void SHChangeNotify(int id, uint flags, IntPtr a, IntPtr b);'
    $shell = Add-Type -MemberDefinition $code -Name 'Shell' -Namespace 'BloodSlidesSetup' -PassThru
    # 0x08000000 is SHCNE_ASSOCCHANGED.
    $shell::SHChangeNotify(0x08000000, 0, [IntPtr]::Zero, [IntPtr]::Zero)
}

# ---------------------------------------------------------------- 1. the program

$source = Join-Path $PSScriptRoot $ExeName
if (-not (Test-Path -LiteralPath $source)) { throw "$ExeName is missing. Run first: npm run build" }

Add-Key $OwnKey
$InstallDir = Get-FullPath $InstallDir
Add-Folder $InstallDir
$exe = Join-Path $InstallDir $ExeName
try {
    Copy-Item -LiteralPath $source -Destination $exe -Force
} catch {
    throw "Cannot write $exe. Close Blood-slides and run the script again. $($_.Exception.Message)"
}

# ---------------------------------------------------------------- 2. the Start menu

$StartMenuDir = Get-FullPath $StartMenuDir
Add-Folder $StartMenuDir
$link = (New-Object -ComObject WScript.Shell).CreateShortcut((Join-Path $StartMenuDir "$AppName.lnk"))
$link.TargetPath = $exe
$link.WorkingDirectory = $InstallDir
$link.Description = 'View pictures and GIFs'
$link.Save()

# ---------------------------------------------------------------- 3. the file types

$classes = Join-Path $RegistryRoot 'Classes'
$command = '"{0}" "%1"' -f $exe

# The ProgID tells Windows how to open a picture with this program.
# The program has no icon yet, so the files show the picture icon of Windows.
$progKey = Join-Path $classes $ProgId
Set-Text $progKey '(default)' 'Picture'
Set-Text $progKey 'FriendlyTypeName' 'Picture'
Set-Text (Join-Path $progKey 'DefaultIcon') '(default)' "$env:SystemRoot\System32\imageres.dll,-72"
Set-Text (Join-Path $progKey 'shell\open\command') '(default)' $command

# This key gives the program its name in "Open with".
$appKey = Join-Path $classes "Applications\$ExeName"
Set-Text $appKey 'FriendlyAppName' $AppName
Set-Text (Join-Path $appKey 'shell\open\command') '(default)' $command

# "Open with" lists the program for each type. The script adds one value and keeps the values of other programs.
foreach ($type in $Types) {
    Set-Text (Join-Path $appKey 'SupportedTypes') ".$type" ''
    Set-Text (Join-Path $classes ".$type\OpenWithProgids") $ProgId ''
}

# ---------------------------------------------------------------- 4. the default apps

$abilities = Join-Path $OwnKey 'Capabilities'
Set-Text $abilities 'ApplicationName' $AppName
Set-Text $abilities 'ApplicationDescription' 'View pictures and GIFs'
foreach ($type in $Types) { Set-Text (Join-Path $abilities 'FileAssociations') ".$type" $ProgId }
# Windows wants this path without the name of the hive, for example "Software\Blood-slides\Capabilities".
$inHive = (Get-Item -LiteralPath $abilities).Name -replace '^HKEY_[A-Z_]+\\', ''
Set-Text (Join-Path $RegistryRoot 'RegisteredApplications') $AppName $inHive

Update-Explorer
Write-Output "Blood-slides is installed in $InstallDir"
Write-Output 'To make it the default viewer, open Settings > Apps > Default apps > Blood-slides.'
