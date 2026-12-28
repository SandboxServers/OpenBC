# The farm's worker for drawn fights: in a user's logged-on session, with that user's
# ordinary rights. See docs/guides/test-farm.md. Run as an administrator.
#
#   desktop.ps1 -Kit join-NAME.cmd -User SOMEBODY    join, and start at that user's logon
#   desktop.ps1 -Remove                              take it away again
#
# The kit is one made with: kit NAME --server --drawn N --slots 0 --first-lab 60 ...
param(
    [string]$Kit,
    [string]$User,
    [switch]$Remove,
    [string]$Root = 'C:\openbc-farm-drawn',
    [string]$Task = 'OpenBC-farm-drawn'
)
$ErrorActionPreference = 'Stop'
$dir = Join-Path $Root 'openbc-farm'

if ($Remove) {
    # Whether these are ours is asked before anything is written, stopped or removed.
    if ((Test-Path $Root) -and -not (Test-Path (Join-Path $Root '.openbc-farm'))) {
        throw "$Root does not look like the farm's folder: left alone"
    }
    $there = Get-ScheduledTask $Task -ErrorAction SilentlyContinue
    if ($there -and $there.Actions[0].WorkingDirectory -ne $dir) {
        throw "the task $Task does not run from $dir`: left alone"
    }
    # Not -Force: what is there may be a link to something else, and must not be emptied.
    $stop = Join-Path $dir 'stop'
    if ((Test-Path $dir) -and -not (Test-Path $stop)) { New-Item -ItemType File $stop | Out-Null }
    if ($there) {
        Start-Sleep 15      # the worker ends its fights by itself
        Stop-ScheduledTask $Task
        Unregister-ScheduledTask $Task -Confirm:$false
    }
    if (Test-Path $Root) {
        # rmdir takes a junction away without going into it, and takes read-only files.
        cmd /c rmdir /s /q $Root
        if (Test-Path $Root) { throw "$Root could not be removed altogether" }
    }
    "removed. On the scheduler's PC: farm.py forget NAME"
    return
}

if (-not $Kit -or -not $User) { throw 'desktop.ps1 -Kit join-NAME.cmd -User SOMEBODY' }
$sid = (New-Object Security.Principal.NTAccount($User)).Translate(
    [Security.Principal.SecurityIdentifier]).Value
# The kit runs here as administrator, with the Python it downloads. So the folder is ours
# alone until it has run: made by us, closed to everybody else, and empty when closed.
if (Test-Path $Root) { throw "$Root is there already: desktop.ps1 -Remove first" }
if (Get-ScheduledTask $Task -ErrorAction SilentlyContinue) {
    throw "there is a task $Task already: desktop.ps1 -Remove first"
}
New-Item -ItemType Directory $Root | Out-Null
icacls $Root /inheritance:r /grant '*S-1-5-32-544:(OI)(CI)F' '*S-1-5-18:(OI)(CI)F' /Q | Out-Null
if ($LASTEXITCODE -ne 0 -or (Get-ChildItem -Force $Root)) { throw "$Root could not be made our own" }
New-Item -ItemType File (Join-Path $Root '.openbc-farm') | Out-Null
$copy = Join-Path $Root (Split-Path $Kit -Leaf)
Copy-Item $Kit $copy
if (-not (Select-String -Path $copy -Pattern '^rem server=1' -Quiet)) {
    throw "$Kit is not a --server kit: it would start the worker here, as administrator"
}
cmd /c $copy
if ($LASTEXITCODE -ne 0 -or -not (Test-Path (Join-Path $dir 'worker.key'))) { throw 'not joined: see above' }
Remove-Item $copy
# Nothing runs as administrator from here on: now that user may write, and nobody else
# reads the key or the game.
icacls $Root /grant "*${sid}:(OI)(CI)M" /Q | Out-Null
if ($LASTEXITCODE -ne 0) { throw "$User could not be given the folder" }

$action = New-ScheduledTaskAction -Execute (Join-Path $dir 'python\pythonw.exe') `
    -Argument '-E -s -B farm\farm.py work --dir .' -WorkingDirectory $dir
$trigger = New-ScheduledTaskTrigger -AtLogOn -User $User
$principal = New-ScheduledTaskPrincipal -UserId $User -LogonType Interactive -RunLevel Limited
# The worker itself takes no jobs on battery; a task stopped for it would not come back.
$settings = New-ScheduledTaskSettingsSet -ExecutionTimeLimit 0 -RestartCount 999 `
    -RestartInterval (New-TimeSpan -Minutes 5) -MultipleInstances IgnoreNew `
    -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries
Register-ScheduledTask $Task -Action $action -Trigger $trigger -Principal $principal -Settings $settings -Force | Out-Null
Start-ScheduledTask $Task      # does nothing until that user is logged on
Start-Sleep 8
"task $((Get-ScheduledTask $Task).State)"
if (Test-Path (Join-Path $dir 'worker.log')) { Get-Content (Join-Path $dir 'worker.log') -Tail 4 }
