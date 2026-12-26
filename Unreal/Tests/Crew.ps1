param(
    [Parameter(Mandatory)][string]$Archive,
    [ValidateSet("Duo","Trio","Both")][string]$Group = "Both",
    [ValidateRange(1025,65534)][int]$Port = 17881
)
$ErrorActionPreference = "Stop"
$Game = Join-Path $Archive "Windows\ForestPatrol\Binaries\Win64\ForestPatrol-Win64-Shipping.exe"
if (-not (Test-Path -LiteralPath $Game)) { throw "Package Forest Patrol before this check." }
$Directory = Join-Path (Split-Path -Parent $PSScriptRoot) "Saved\CrewCheck"
$Runs = [System.Collections.Generic.List[object]]::new()

function Start-PatrolPeer([string]$Role, [int]$HostPort, [string]$Invite = "") {
    $User = Join-Path $Directory $Role
    [void][IO.Directory]::CreateDirectory($User)
    $Options = '-PatrolCrewCheck={0} -UserDir="{1}" -MULTIHOME=127.0.0.1 -RenderOffscreen -d3d11 -unattended -nop4 -nosplash -nosound -windowed -ResX=960 -ResY=576 -ForceRes -NoVSync -corelimit=3' -f $Role,$User
    if ($Invite) {
        if ($Invite -notmatch '^127\.0\.0\.1:\d{1,5}#[A-F0-9]{10}$') { throw "Test only permits a local host." }
        $Options += ' -PatrolInvite=' + $Invite.Replace('#','_')
    } else {
        $Options += " -port=$HostPort"
    }
    $Started = [DateTime]::UtcNow
    $Process = Start-Process -FilePath $Game -ArgumentList $Options -PassThru -WindowStyle Hidden
    $Peer = [pscustomobject]@{Role=$Role; Output=(Join-Path $User "Saved"); Process=$Process; Started=$Started}
    [void]$Runs.Add($Peer)
    Write-Host "Started $Role ($($Process.Id))"
    return $Peer
}

function Wait-PatrolOutput($Peer, [string]$File, [int]$Seconds) {
    $Path = Join-Path $Peer.Output $File
    $Until = [DateTime]::UtcNow.AddSeconds($Seconds)
    do {
        $Info = Get-Item -LiteralPath $Path -ErrorAction SilentlyContinue
        if ($Info -and $Info.LastWriteTimeUtc -ge $Peer.Started -and $Info.Length -gt 0) {
            return (Get-Content -LiteralPath $Path -Raw).Trim()
        }
        if ($Peer.Process.HasExited) {
            $Report = Join-Path $Peer.Output 'PatrolCrewCheck.txt'
            if (Test-Path -LiteralPath $Report) { Write-Host (Get-Content -LiteralPath $Report -Raw) }
            throw "$($Peer.Role) exited before $File was written. Inspect $($Peer.Output)."
        }
        Start-Sleep -Milliseconds 250
    } while ([DateTime]::UtcNow -lt $Until)
    throw "Timed out waiting for $File from $($Peer.Role)."
}

function Confirm-PatrolPeer($Peer) {
    $Result = Wait-PatrolOutput $Peer "PatrolCrewCheck.txt" 114
    Write-Host $Result
    if (-not $Peer.Process.WaitForExit(18000) -or $Peer.Process.ExitCode -ne 0 -or $Result -notmatch '^PatrolCrewCheck PASS') {
        throw "Crew test failure for $($Peer.Role). Inspect $($Peer.Output)."
    }
}

try {
    if ($Group -ne "Trio") {
        $Server = Start-PatrolPeer "DuoHost" $Port
        $Invite = Wait-PatrolOutput $Server "PatrolInvite.txt" 70
        $BadCode = $Invite.Substring(0,$Invite.Length-1) + $(if ($Invite.EndsWith('F')) {'0'} else {'F'})
        $Wrong = Start-PatrolPeer "Wrong" $Port $BadCode
        Confirm-PatrolPeer $Wrong
        $Gunner = Start-PatrolPeer "DuoGunner" $Port $Invite
        Confirm-PatrolPeer $Gunner
        Confirm-PatrolPeer $Server
    }
    if ($Group -ne "Duo") {
        $Server = Start-PatrolPeer "Host" ($Port+1)
        $Invite = Wait-PatrolOutput $Server "PatrolInvite.txt" 70
        $Gunner = Start-PatrolPeer "Gunner" ($Port+1) $Invite
        Start-Sleep -Milliseconds 1800
        $Commander = Start-PatrolPeer "Commander" ($Port+1) $Invite
        Confirm-PatrolPeer $Gunner
        Confirm-PatrolPeer $Commander
        Confirm-PatrolPeer $Server
    }
    Write-Host "Forest Patrol crew checks passed. Captures are under $Directory."
}
finally {
    foreach ($Peer in $Runs) {
        if (-not $Peer.Process.HasExited -and -not $Peer.Process.WaitForExit(3000)) {
            # Only processes started above for this invocation.
            Stop-Process -InputObject $Peer.Process -ErrorAction SilentlyContinue
        }
        $Peer.Process.Dispose()
    }
}
