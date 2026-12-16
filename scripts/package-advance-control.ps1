[CmdletBinding()]
param(
    [string]$PluginPath,
    [string]$StageDir,
    [string]$ConfigTemplate,
    [string]$DefaultKeymap,
    [string]$EnglishTemplate,
    [string]$ChineseTemplate,
    [string]$IconsDir
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$repoRoot = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
if (-not $PluginPath) { $PluginPath = Join-Path $repoRoot 'custom-plugins\advance_control.asi' }
if (-not $StageDir) { $StageDir = Join-Path $repoRoot 'build\package' }
if (-not $ConfigTemplate) { $ConfigTemplate = Join-Path $repoRoot 'advance_control\advance_control.default.ini' }
if (-not $DefaultKeymap) { $DefaultKeymap = Join-Path $repoRoot 'advance_control\keymap.ini' }
if (-not $EnglishTemplate) { $EnglishTemplate = Join-Path $repoRoot 'advance_control\keymap.template.ini' }
if (-not $ChineseTemplate) { $ChineseTemplate = Join-Path $repoRoot 'advance_control\keymap.template-ZHC.ini' }
if (-not $IconsDir) { $IconsDir = Join-Path $repoRoot 'advance_control\icon' }

function Resolve-InputFile {
    param([Parameter(Mandatory)][string]$Path, [Parameter(Mandatory)][string]$Label)

    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) {
        throw "Missing $Label`: $Path"
    }
    return (Resolve-Path -LiteralPath $Path).Path
}

$plugin = Resolve-InputFile $PluginPath 'built ASI plugin'
$config = Resolve-InputFile $ConfigTemplate 'default config template'
$defaultKeymap = Resolve-InputFile $DefaultKeymap 'default keymap'
$english = Resolve-InputFile $EnglishTemplate 'English keymap template'
$chinese = Resolve-InputFile $ChineseTemplate 'Chinese keymap template'

if (-not (Test-Path -LiteralPath $IconsDir -PathType Container)) {
    throw "Missing icon directory: $IconsDir"
}
$iconsDirFull = (Resolve-Path -LiteralPath $IconsDir).Path
$icons = @(Get-ChildItem -LiteralPath $iconsDirFull -Filter '*.png' -File | Sort-Object Name)
if ($icons.Count -eq 0) {
    throw "No PNG icons found in: $iconsDirFull"
}

# Always rebuild the staging directory so stale files never leak into the package.
$stageFull = [System.IO.Path]::GetFullPath($StageDir)
$rootFull = [System.IO.Path]::GetFullPath($repoRoot).TrimEnd('\', '/')
$stageTrimmed = $stageFull.TrimEnd('\', '/')
if ($stageTrimmed -ieq $rootFull -or -not $stageFull.StartsWith($rootFull + [System.IO.Path]::DirectorySeparatorChar, [System.StringComparison]::OrdinalIgnoreCase)) {
    throw "StageDir must be inside the repository and not the repository root: $stageFull"
}
Write-Host "Preparing package directory: $stageFull"
if (Test-Path -LiteralPath $stageFull) {
    $stageItem = Get-Item -LiteralPath $stageFull
    if (-not $stageItem.PSIsContainer) {
        throw "StageDir exists and is not a directory: $stageFull"
    }
    Remove-Item -LiteralPath $stageItem.FullName -Recurse -Force
}

$pluginsDir = Join-Path $stageFull 'plugins'
$dataDir = Join-Path $pluginsDir 'advance_control'
$iconDir = Join-Path $dataDir 'icon'
New-Item -ItemType Directory -Force -Path $iconDir | Out-Null

Copy-Item -LiteralPath $plugin -Destination (Join-Path $pluginsDir 'advance_control.asi')
# Runtime configuration lives next to advance_control.asi.
Copy-Item -LiteralPath $config -Destination (Join-Path $pluginsDir 'advance_control.ini')
# Runtime data lives under plugins\advance_control\ relative to the ASI directory.
Copy-Item -LiteralPath $defaultKeymap -Destination (Join-Path $dataDir 'keymap.ini')
Copy-Item -LiteralPath $english -Destination (Join-Path $dataDir 'keymap.template.ini')
Copy-Item -LiteralPath $chinese -Destination (Join-Path $dataDir 'keymap.template-ZHC.ini')
foreach ($icon in $icons) {
    Copy-Item -LiteralPath $icon.FullName -Destination $iconDir
}

$configText = Get-Content -LiteralPath (Join-Path $pluginsDir 'advance_control.ini') -Raw
if ($configText -notmatch '(?m)^\s*enabled=1\s*$') {
    throw "Default config must contain enabled=1: $config"
}

$required = @(
    'plugins\advance_control.asi',
    'plugins\advance_control.ini',
    'plugins\advance_control\keymap.ini',
    'plugins\advance_control\keymap.template.ini',
    'plugins\advance_control\keymap.template-ZHC.ini'
)
foreach ($relative in $required) {
    $item = Join-Path $stageFull $relative
    if (-not (Test-Path -LiteralPath $item -PathType Leaf)) {
        throw "Package file missing: $relative"
    }
}
$stagedIcons = @(Get-ChildItem -LiteralPath $iconDir -Filter '*.png' -File)
if ($stagedIcons.Count -ne $icons.Count) {
    throw "Icon copy count mismatch: $($stagedIcons.Count) != $($icons.Count)"
}
$keymapHash = (Get-FileHash -LiteralPath $defaultKeymap -Algorithm SHA256).Hash
$stagedKeymapHash = (Get-FileHash -LiteralPath (Join-Path $dataDir 'keymap.ini') -Algorithm SHA256).Hash
if ($keymapHash -ne $stagedKeymapHash) {
    throw "Packaged keymap.ini does not match default keymap: $defaultKeymap"
}

Write-Host "Package ready: $stageFull"
Write-Host "  plugins\advance_control.asi"
Write-Host "  plugins\advance_control.ini (enabled=1)"
Write-Host "  plugins\advance_control\keymap.ini (fixed default from advance_control\keymap.ini)"
Write-Host "  plugins\advance_control\keymap.template.ini"
Write-Host "  plugins\advance_control\keymap.template-ZHC.ini"
Write-Host "  plugins\advance_control\icon\ ($($stagedIcons.Count) PNG icons)"
