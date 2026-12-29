# The game as a program of its own, for Windows, into Saved\Package\<Config>.
#
#     powershell -ExecutionPolicy Bypass -File Tools\package.ps1 -Config Development     for looking for faults: it writes a log
#     powershell -ExecutionPolicy Bypass -File Tools\package.ps1 -Config Shipping -Zip   what goes to itch.io
#
# The first one cooks every surface and compiles every shader, and is slow; after it only what has
# changed is cooked again. The licence and the credits are put beside the game out of Release\.
param([ValidateSet("Development", "Shipping")][string]$Config = "Shipping", [switch]$Zip)

$root = Split-Path $PSScriptRoot
$uat = "C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\RunUAT.bat"
$out = "$root\Saved\Package\$Config"
$log = "$root\Saved\package_$Config.log"

& $uat BuildCookRun -project="$root\TheLastInvestigation.uproject" -noP4 -platform=Win64 -clientconfig="$Config" `
    -build -cook -iterate -stage -pak -iostore -compressed -prereqs -package -archive -archivedirectory="$out" `
    -utf8output -unattended -nodebuginfo *> $log
$code = $LASTEXITCODE
Select-String $log -Pattern "BUILD SUCCESSFUL|BUILD FAILED|error C\d|error LNK|LogCook: Error|: Error: " | Select-Object -Last 25 | ForEach-Object { $_.Line }
if ($code -ne 0) { "exit $code, see $log"; exit $code }

$game = "$out\Windows"
Copy-Item "$root\Release\License.txt", "$root\Release\Credits.txt" $game -Force
Remove-Item "$game\Manifest_*.txt"          # the packager's own lists, nothing for the player
# Unreal names it after the project, which may have no spaces. It only starts the real one, whose path is written inside it.
Move-Item "$game\TheLastInvestigation.exe" "$game\The Last Investigation.exe" -Force
"{0:N0} MB in {1}" -f ((Get-ChildItem $game -Recurse -File | Measure-Object Length -Sum).Sum / 1MB), $game
if ($Zip) {
    $name = "$root\Saved\Package\TheLastInvestigation_Windows.zip"
    if (Test-Path $name) { Remove-Item $name }
    & tar.exe -a -c -f $name -C $game .
    "{0:N0} MB {1}" -f ((Get-Item $name).Length / 1MB), $name
}
