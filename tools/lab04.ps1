# LAB-04: a person against the pilot, and the games' own clocks against the helper's,
# all on the original (docs/validation/sitting.md). Windows only, like the game. Run within
# a few hours of a restart of the PC, with no other fights going. About 6 minutes; the
# person is needed for the first one only.
#   pwsh -File tools\lab04.ps1            everything
#   pwsh -File tools\lab04.ps1 -NoPerson  without the person
#   pwsh -File tools\lab04.ps1 -Try       one short run of each kind out of the way, to check the script
#   pwsh -File tools\lab04.ps1 -DryRun    starts nothing: prints what it would start
# The tools are those of the checkout this script lies in. The lab folder (stock-lab2,
# sitting, fights-lab04) is the one above that checkout, or -Lab; the programs are in
# sitting\bin of the lab folder, or -Bin.
param([string]$Lab, [string]$Bin, [switch]$NoPerson, [switch]$Try, [switch]$DryRun)
$tree = Split-Path $PSScriptRoot -Parent
if (-not $Lab) {
    $Lab = $tree
    while ($Lab -and -not (Test-Path (Join-Path $Lab 'stock-lab2'))) { $Lab = Split-Path $Lab -Parent }
    if (-not $Lab) { throw 'No lab folder (with stock-lab2 in it) above this checkout: name it with -Lab.' }
}
$Lab = (Resolve-Path $Lab).Path
if (-not $Bin) { $Bin = "$Lab\sitting\bin" }
if ($Try) { $NoPerson = $true }
Set-Location $tree
$out = "$Lab\fights-lab04\$(Get-Date -Format yyyyMMdd-HHmm)"
$common = @('tools\stock_controls.py', "$Lab\stock-lab2", '--scene', 'manual', '--server', 'stock',
    '--launcher', "$Bin\openbc-play.exe", '--bin', $Bin, '--port', '22602')

$missing = @('tools\stock_controls.py', "$Lab\stock-lab2", "$Bin\openbc-play.exe" |
    Where-Object { -not (Test-Path $_) })
if ($missing -and -not $DryRun) { throw "Missing: $($missing -join ', ')" }

function Invoke-Tool([string[]]$a) {
    if (-not $DryRun) { python -B @a; return }
    $drawn = if ($env:OPENBC_NO_DRAW) { "OPENBC_NO_DRAW=$env:OPENBC_NO_DRAW " } else { '' }
    "would start: ${drawn}python -B $($a -join ' ')"
}

$up = (Get-Date) - (Get-CimInstance Win32_OperatingSystem).LastBootUpTime
"PC up for $([int]$up.TotalHours) h $($up.Minutes) min" | Tee-Object -Variable note
if ($DryRun) {
    "tree: $tree"; "lab:  $Lab"; "bin:  $Bin"
    if ($missing) { "MISSING: $($missing -join ', ')" }
} else {
    New-Item -ItemType Directory -Force $out | Out-Null
    $note | Set-Content "$out\uptime.txt"
}

if (-not $NoPerson) {
    if (-not $DryRun) {
        Write-Host "`nYOUR TURN: click Alpha's window and do what this terminal says, when it says NOW."
        Read-Host 'Press Enter to start'
    }
    Invoke-Tool ($common + @('--manual', '--out', "$out\m1"))
}
$pilot = 'p1', 'p2', 'p3'; $own = 'o1', 'o2'
$drawBefore = $env:OPENBC_NO_DRAW
if ($Try) {
    $env:OPENBC_NO_DRAW = '64'; $common += '--minimize'
    $pilot = @('p1'); $own = @('o1'); $out = "$out-try"
    if (-not $DryRun) { New-Item -ItemType Directory -Force $out | Out-Null }
}
foreach ($run in $pilot) { Invoke-Tool ($common + @('--out', "$out\$run")) }
if ($Try) { $env:OPENBC_NO_DRAW = $null }    # without the helper a game is drawn
foreach ($run in $own) { Invoke-Tool ($common + @('--own-clock', '--out', "$out\$run")) }
$env:OPENBC_NO_DRAW = $drawBefore
if (-not $NoPerson) {
    $compare = @('tools\stock_controls.py', '--compare', "$out\p1", "$out\m1", '--scatter', "$out\p2", "$out\p3", '--calibrate')
    if ($DryRun) { Invoke-Tool $compare } else { Invoke-Tool $compare | Tee-Object "$out\person.txt" }
}
if ($DryRun) { "`nDry run: nothing was started or written." }
else { Write-Host "`nDone: $out  (tell the session that reads the results)" }
