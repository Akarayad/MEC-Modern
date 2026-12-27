# Removes MEC Modern. Add -RemoveClarity to remove Catalyst Clarity 0.2.3 too.
param([string]$Game = "C:\Program Files (x86)\Steam\steamapps\common\Mirrors Edge Catalyst", [switch]$RemoveClarity)
$ErrorActionPreference = 'Stop'
# Windows PowerShell started from PowerShell 7 can inherit module paths it cannot use; put its own first.
if ($PSVersionTable.PSVersion.Major -le 5) { $env:PSModulePath = "$PSHOME\Modules;$env:PSModulePath" }
$name = 'Engine.BuildInfo_Win64_retail'
$known = @{ 'dinput8.dll' = 'B7EE0630B5B233F272B0E93A7C81116371AA0B744B0B272664398E062404E20B'; 'nvngx_dlss.dll' = '3975567B8943C53ACCE397F2B72380092F84F162D00B0D2C7D08A1025C563983' }
if (-not (Test-Path "$Game\MirrorsEdgeCatalyst.exe")) { throw "Game not found in $Game. Use -Game <folder>." }
if (Get-Process MirrorsEdgeCatalyst -ErrorAction SilentlyContinue) { throw 'Close the game first.' }
if (Test-Path "$Game\${name}_original.dll") { Move-Item "$Game\${name}_original.dll" "$Game\$name.dll" -Force }
$extra = @('mec_modern.ini', 'mec_modern.log')
if ($RemoveClarity) {
    foreach ($f in $known.Keys) {
        if (-not (Test-Path "$Game\$f")) { continue }
        if ((Get-FileHash "$Game\$f").Hash -eq $known[$f]) { Remove-Item "$Game\$f" } else { "Left $f in place: it is not from Clarity 0.2.3." }
    }
    $extra += 'catalyst_clarity.ini', 'catalyst_clarity.log', 'catalyst_clarity_README.txt'
    if (Test-Path "$Game\catalyst_clarity_licenses") { Remove-Item "$Game\catalyst_clarity_licenses" -Recurse }
}
foreach ($f in $extra) { if (Test-Path "$Game\$f") { Remove-Item "$Game\$f" } }
'Removed. The original game file is back in place.'
