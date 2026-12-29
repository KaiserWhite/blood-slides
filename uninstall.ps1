# Remove Blood-slides of the current user. This needs no administrator rights.
# Use:  powershell -ExecutionPolicy Bypass -File uninstall.ps1
#
# The script removes only the things that install.ps1 made. It does not touch your pictures.
# It keeps each folder and each registry key that existed before, or that another program also uses.
# You can run the script again. It does nothing when the program is not installed.
#
# Give the same three parameters as for install.ps1. The code works in Windows PowerShell 5.1.

param(
    [string]$InstallDir = (Join-Path $env:LOCALAPPDATA 'Programs\Blood-slides'),
    [string]$RegistryRoot = 'HKCU:\Software',
    [string]$StartMenuDir = (Join-Path $env:APPDATA 'Microsoft\Windows\Start Menu\Programs')
)

Set-StrictMode -Version 2.0
$ErrorActionPreference = 'Stop'

# ---------------------------------------------------------------- names

# install.ps1 has the same names and the same list of types. Change both files together.
$ProgId = 'BloodSlides.Picture'
$AppName = 'Blood-slides'
$ExeName = 'blood-slides.exe'
$Types = @(
    'jpg', 'jpeg', 'jpe', 'jfif', 'png', 'gif', 'bmp', 'dib', 'webp', 'tif', 'tiff', 'heic', 'heif', 'qoi', 'ppm',
    'dng', 'cr2', 'cr3', 'nef', 'arw', 'orf', 'rw2', 'raf'
)
$RegistryRoot = $RegistryRoot.TrimEnd('\')
$OwnKey = Join-Path $RegistryRoot $AppName

# ---------------------------------------------------------------- helpers

# Read a list that install.ps1 saved: `NewKeys` or `NewFolders`. The longest path comes first,
# so a folder comes before the folder around it.
function Get-Made([string]$List) {
    if (-not (Test-Path -LiteralPath $OwnKey)) { return }
    (Get-Item -LiteralPath $OwnKey).GetValue($List, @()) | Sort-Object -Property Length -Descending
}

# Remove one file when it exists.
function Remove-OneFile([string]$Path) {
    if (Test-Path -LiteralPath $Path -PathType Leaf) { Remove-Item -LiteralPath $Path -Force }
}

# Remove a folder only when it is empty.
function Remove-EmptyFolder([string]$Path) {
    if (-not (Test-Path -LiteralPath $Path -PathType Container)) { return }
    if (-not (Get-ChildItem -LiteralPath $Path -Force)) { Remove-Item -LiteralPath $Path -Force }
}

# Remove a registry key that only this program uses, with all its content.
function Remove-OwnKey([string]$Path) {
    if (Test-Path -LiteralPath $Path) { Remove-Item -LiteralPath $Path -Recurse -Force }
}

# Remove one value and keep the other values of the key.
function Remove-Value([string]$Path, [string]$Name) {
    if (-not (Test-Path -LiteralPath $Path)) { return }
    if ((Get-Item -LiteralPath $Path).GetValueNames() -contains $Name) {
        Remove-ItemProperty -LiteralPath $Path -Name $Name -Force
    }
}

# Remove a registry key only when it has no values and no keys in it.
function Remove-EmptyKey([string]$Path) {
    if (-not (Test-Path -LiteralPath $Path)) { return }
    $key = Get-Item -LiteralPath $Path
    if ($key.ValueCount -eq 0 -and $key.SubKeyCount -eq 0) { Remove-Item -LiteralPath $Path -Force }
}

# Tell File Explorer that the file types changed.
function Update-Explorer {
    $code = '[DllImport("shell32.dll")] public static extern void SHChangeNotify(int id, uint flags, IntPtr a, IntPtr b);'
    $shell = Add-Type -MemberDefinition $code -Name 'Shell' -Namespace 'BloodSlidesSetup' -PassThru
    # 0x08000000 is SHCNE_ASSOCCHANGED.
    $shell::SHChangeNotify(0x08000000, 0, [IntPtr]::Zero, [IntPtr]::Zero)
}

# ---------------------------------------------------------------- 1. files and folders

# Remove the program first. When it still runs, the script stops here and the installation stays complete.
try {
    Remove-OneFile (Join-Path $InstallDir $ExeName)
} catch {
    throw "Cannot remove $ExeName. Close Blood-slides and run the script again. $($_.Exception.Message)"
}
Remove-OneFile (Join-Path $StartMenuDir "$AppName.lnk")
foreach ($folder in @(Get-Made 'NewFolders')) { Remove-EmptyFolder $folder }

# ---------------------------------------------------------------- 2. values in keys that other programs use

$classes = Join-Path $RegistryRoot 'Classes'
Remove-Value (Join-Path $RegistryRoot 'RegisteredApplications') $AppName
foreach ($type in $Types) { Remove-Value (Join-Path $classes ".$type\OpenWithProgids") $ProgId }

# ---------------------------------------------------------------- 3. keys that only this program uses

# Read the list before its key goes.
$newKeys = @(Get-Made 'NewKeys')
Remove-OwnKey (Join-Path $classes "Applications\$ExeName")
Remove-OwnKey (Join-Path $classes $ProgId)
Remove-OwnKey $OwnKey
foreach ($key in $newKeys) { Remove-EmptyKey $key }

Update-Explorer
Write-Output 'Blood-slides is removed.'
