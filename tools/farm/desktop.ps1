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
    if (Test-Path $dir) { New-Item -ItemType File -Force (Join-Path $dir 'stop') | Out-Null }
    if (Get-ScheduledTask $Task -ErrorAction SilentlyContinue) {
        Start-Sleep 15      # the worker ends its fights by itself
        Stop-ScheduledTask $Task
        Unregister-ScheduledTask $Task -Confirm:$false
    }
    if (Test-Path $Root) {
        if (-not (Test-Path (Join-Path $Root '.openbc-farm'))) {
            throw "$Root does not look like the farm's folder: left alone"
        }
        attrib -r "$Root\*" /s /d
        Remove-Item -Recurse -Force $Root
    }
    "removed. On the scheduler's PC: farm.py forget NAME"
    return
}

if (-not $Kit -or -not $User) { throw 'desktop.ps1 -Kit join-NAME.cmd -User SOMEBODY' }
if (-not (Select-String -Path $Kit -Pattern '^rem server=1' -Quiet)) {
    throw "$Kit is not a --server kit: it would start the worker here, as administrator"
}
$sid = (New-Object Security.Principal.NTAccount($User)).Translate(
    [Security.Principal.SecurityIdentifier]).Value
New-Item -ItemType Directory -Force $Root | Out-Null
New-Item -ItemType File -Force (Join-Path $Root '.openbc-farm') | Out-Null
# That user, administrators and the system; nobody else reads the key or the game.
icacls $Root /inheritance:r /grant "*${sid}:(OI)(CI)M" '*S-1-5-32-544:(OI)(CI)F' '*S-1-5-18:(OI)(CI)F' /Q | Out-Null
$copy = Join-Path $Root (Split-Path $Kit -Leaf)
Copy-Item $Kit $copy -Force
cmd /c $copy
if ($LASTEXITCODE -ne 0 -or -not (Test-Path (Join-Path $dir 'worker.key'))) { throw 'not joined: see above' }
Remove-Item $copy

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
