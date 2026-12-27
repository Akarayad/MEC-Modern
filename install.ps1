# Installs or re-applies MEC Modern. Also installs Catalyst Clarity if its official zip is next to this script.
param([string]$Game = "C:\Program Files (x86)\Steam\steamapps\common\Mirrors Edge Catalyst")
$ErrorActionPreference = 'Stop'
# Windows PowerShell started from PowerShell 7 can inherit module paths it cannot use; put its own first.
if ($PSVersionTable.PSVersion.Major -le 5) { $env:PSModulePath = "$PSHOME\Modules;$env:PSModulePath" }
$files = Join-Path $PSScriptRoot 'files'; $name = 'Engine.BuildInfo_Win64_retail'
$orig = 'C95E58523194A068CE58FC541E419633900F01A112AAB62817CE407D556974D5'
$zip = Join-Path $PSScriptRoot 'catalyst-clarity-0.2.3.zip'
$zipHash = 'D56456CA23C64E3DAF07A1980B1E299E9D4DC51629FC89F3143199C282CF5F3A'
$clarityHash = 'B7EE0630B5B233F272B0E93A7C81116371AA0B744B0B272664398E062404E20B'
if (-not (Test-Path "$Game\MirrorsEdgeCatalyst.exe")) { throw "Game not found in $Game. Use -Game <folder>." }
if (Get-Process MirrorsEdgeCatalyst -ErrorAction SilentlyContinue) { throw 'Close the game first.' }

# Check everything before changing anything.
$cur = "$Game\$name.dll"; $bak = "$Game\${name}_original.dll"; $di = "$Game\dinput8.dll"
$curIsOrig = (Test-Path $cur) -and (Get-FileHash $cur).Hash -eq $orig
if (-not $curIsOrig -and (-not (Test-Path $bak) -or (Get-FileHash $bak).Hash -ne $orig)) { throw "The original $name.dll was not recognised. Repair the game in Steam, then run this again." }
$useZip = Test-Path $zip
if ($useZip) {
    if ((Get-FileHash $zip).Hash -ne $zipHash) { throw "The checksum of $zip is wrong. Download it again." }
    if ((Test-Path $di) -and (Get-FileHash $di).Hash -ne $clarityHash) { throw 'A different dinput8.dll is already installed (another mod or Clarity version). Remove it, or move the Clarity zip away to leave it alone.' }
}

if ($curIsOrig) { Copy-Item $cur $bak -Force }
Copy-Item "$files\$name.dll" $cur -Force
'MEC Modern installed. Press F7 in game.'
if ($useZip) {
    if (-not (Test-Path "$Game\catalyst_clarity.ini")) { Copy-Item "$files\catalyst_clarity.ini" $Game }
    Expand-Archive $zip $Game -Force
    'Catalyst Clarity installed. Press F8 in game.'
} elseif (-not (Test-Path $di)) {
    'Catalyst Clarity (DLSS/DLAA) was not installed. See the README to add it.'
}
