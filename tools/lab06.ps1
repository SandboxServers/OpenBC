# LAB-06: the host's menus and the end of a round, seen by a person, then LAB-11's timing
# runs on the quiet PC (docs/validation/sitting.md). Windows only, like the game. About
# 10 minutes with the person. The game is a private copy (sitting\host in the lab folder):
# windowed, settings as on a first start, master server on this PC only. The person's own
# installations are not touched.
#   pwsh -File tools\lab06.ps1          the sitting
#   pwsh -File tools\lab06.ps1 -Try     no person: starts the original's dedicated server and
#                                       the bot, both out of sight, to check that the bot gets in
#   pwsh -File tools\lab06.ps1 -DryRun  starts nothing: prints what it would start
# The tools are those of the checkout this script lies in. The lab folder (stock-lab2,
# sitting) is the one above that checkout, or -Lab; the programs and their data are in
# sitting\bin of the lab folder, or -Bin. It says Done, and exits 0, only when the three
# timing runs came through (-Try: when the bot got in); else it says NOT DONE.
param([string]$Lab, [string]$Bin, [switch]$Try, [switch]$DryRun)
$ErrorActionPreference = 'Stop'
$tree = Split-Path $PSScriptRoot -Parent
if (-not $Lab) {
    $Lab = $tree
    while ($Lab -and -not (Test-Path (Join-Path $Lab 'stock-lab2'))) { $Lab = Split-Path $Lab -Parent }
    if (-not $Lab) { throw 'No lab folder (with stock-lab2 in it) above this checkout: name it with -Lab.' }
}
$Lab = (Resolve-Path $Lab).Path
$sit = "$Lab\sitting"
if (-not $Bin) { $Bin = "$sit\bin" }
$out = "$sit\out\lab06-$(Get-Date -Format yyyyMMdd-HHmm)"
Set-Location $tree

$need = @("$tree\tools\stock_lab.py", "$tree\tools\stock_controls.py",
    "$tree\manifests\vanilla-1.1-answers.txt", "$Lab\stock-lab2", "$Bin\openbc-play.exe",
    "$Bin\openbc-bot.exe", "$Bin\data\vanilla-1.1")
if (-not $Try) { $need += "$sit\host\stbc.exe", "$sit\options.fresh" }
$missing = @($need | Where-Object { -not (Test-Path $_) })
if ($missing -and -not $DryRun) { throw "Missing: $($missing -join ', ')" }
if (-not $DryRun) { New-Item -ItemType Directory -Force $out | Out-Null }

# Start-Process joins its arguments with blanks: quote those that hold one.
function Start-Tool([string]$exe, [string[]]$a, [hashtable]$more = @{}) {
    $a = @($a | ForEach-Object { if ($_ -match '\s') { "`"$_`"" } else { $_ } })
    Start-Process $exe -ArgumentList $a -PassThru @more
}
$botArgs = @('--from', '127.0.0.2', '--name', 'Bot', '--data', "$Bin\data\vanilla-1.1",
    '--answers', "$tree\manifests\vanilla-1.1-answers.txt",
    '--behavior', 'idle', '--weapons', 'none', '--respawn', '15')
function Start-Bot([int]$port) {
    Start-Tool "$Bin\openbc-bot.exe" (@('--join', "127.0.0.1:$port") + $botArgs) @{
        WorkingDirectory = $tree; WindowStyle = 'Hidden'
        RedirectStandardOutput = "$out\bot.log"; RedirectStandardError = "$out\bot.err" }
}
$dediArgs = @('-B', 'tools\stock_lab.py', "$Lab\stock-lab2", 'dedi',
    '--launcher', "$Bin\openbc-play.exe", '--log', "$out\dedi.log", '--seconds', '60')
$reload = @('-B', 'tools\stock_controls.py', "$Lab\stock-lab2", '--scene', 'reload', '--server', 'stock',
    '--launcher', "$Bin\openbc-play.exe", '--bin', $Bin, '--port', '22602', '--minimize', '--tap')

if ($DryRun) {
    "tree: $tree"; "lab:  $Lab"; "bin:  $Bin"; "out:  $out"
    if ($missing) { "MISSING: $($missing -join ', ')" }
    if ($Try) {
        "would start: OPENBC_NO_DRAW=64 OPENBC_GAME_PORT=22602 python $($dediArgs -join ' ')"
        "would start: $Bin\openbc-bot.exe --join 127.0.0.1:22602 $($botArgs -join ' ')"
    } else {
        "would copy:  $sit\options.fresh over $sit\host\options.cfg"
        "would start: $Bin\openbc-play.exe $sit\host\stbc.exe"
        "would start: $Bin\openbc-bot.exe --join 127.0.0.1:22101 $($botArgs -join ' ')"
        foreach ($n in 1..3) { "would start: python $($reload -join ' ') --out $out\lab11-alone-$n" }
    }
    "`nDry run: nothing was started or written."
    return
}

if ($Try) {
    $env:OPENBC_NO_DRAW = '64'; $env:OPENBC_GAME_PORT = '22602'
    $dedi = $null; $bot = $null
    try {
        $dedi = Start-Tool python $dediArgs @{ WorkingDirectory = $tree; WindowStyle = 'Hidden'
            RedirectStandardOutput = "$out\dedi.out"; RedirectStandardError = "$out\dedi.err" }
        Start-Sleep 25
        $bot = Start-Bot 22602
        Start-Sleep 20
        if (-not $bot.HasExited) { Stop-Process $bot }
        $dedi.WaitForExit()
    }
    finally {
        # Also when interrupted. The game goes with stock_lab.py, which holds it in a job.
        foreach ($p in $bot, $dedi) { if ($p -and -not $p.HasExited) { Stop-Process $p } }
        $env:OPENBC_NO_DRAW = $null; $env:OPENBC_GAME_PORT = $null
    }
    Get-Content "$out\bot.log", "$out\bot.err"
    $ok = [bool](Select-String -Path "$out\bot.log" -Pattern 'Bot: in game' -Quiet)
    "Bot got in: $ok. Logs: $out"
    if ($ok) { exit 0 }
    "NOT DONE: the bot did not get in."
    exit 1
}

if (Get-NetUDPEndpoint -LocalPort 22101 -ErrorAction SilentlyContinue) {
    throw 'Something is already using port 22101. Close that game or server, then run this again.'
}
Copy-Item "$sit\options.fresh" "$sit\host\options.cfg" -Force
$shots = Join-Path ([Environment]::GetFolderPath('MyPictures')) 'Screenshots'
$began = Get-Date
# Started on its own the game stops with "Renderer Creation Failure": it needs the launcher.
$layer = $env:__COMPAT_LAYER
$env:__COMPAT_LAYER = 'RunAsInvoker DWM8And16BitMitigation'
$null = Start-Tool "$Bin\openbc-play.exe" @("$sit\host\stbc.exe") @{ WorkingDirectory = "$sit\host" }
$env:__COMPAT_LAYER = $layer
$bot = $null
try {
    Write-Host "`nThe game is starting, in a window. Go through steps 6 and 7 of sitting.md."
    Read-Host 'When your ship is flying (after Start), come back here and press Enter'
    $in = $false
    while (-not $in) {
        $bot = Start-Bot 22101
        foreach ($i in 1..40) {
            Start-Sleep 1
            if (Select-String -Path "$out\bot.log" -Pattern 'Bot: in game' -Quiet) { $in = $true; break }
        }
        if ($in) { Write-Host 'The bot is in. Go on with step 9.'; break }
        if (-not $bot.HasExited) { Stop-Process $bot }
        Write-Host 'The bot did not get in:'; Get-Content "$out\bot.log", "$out\bot.err"
        if ((Read-Host 'Enter to try again, or type s and Enter to go on without it') -eq 's') { break }
    }
    Read-Host "`nWhen you have quit the game, press Enter"
}
finally {
    if ($bot -and -not $bot.HasExited) { Stop-Process $bot }
    $new = @(Get-ChildItem $shots -File -ErrorAction SilentlyContinue |
        Where-Object LastWriteTime -gt $began)
    foreach ($f in $new) { Copy-Item $f.FullName $out }
    Copy-Item "$sit\host\options.cfg" "$out\options.after.cfg"
    Write-Host "`n$($new.Count) photos kept (12 expected), in $out"
    Write-Host 'Say afterwards anything that struck you.'
}

# LAB-11's other half: three timing runs with nothing else on the PC, nobody needed. The
# windows are the original's, drawn and minimized, like the runs under load they are held against.
Write-Host "`nNothing more for you to do. Three unattended runs follow, about 10 minutes; leave the PC alone until Done."
$failed = @()
foreach ($n in 1..3) {
    $global:LASTEXITCODE = $null
    python @reload --out "$out\lab11-alone-$n"
    if ($LASTEXITCODE -ne 0) { $failed += "lab11-alone-$n (exit $LASTEXITCODE)" }
}
if ($failed) {
    Write-Host "`nNOT DONE: failed: $($failed -join ', '). $out  (tell the session that reads the results)"
    exit 1
}
Write-Host "`nDone: $out  (tell the session that reads the results)"
exit 0
