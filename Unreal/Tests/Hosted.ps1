param(
    [Parameter(Mandatory)][string]$Archive,
    [string]$Bundle = (Join-Path $PSScriptRoot "..\..\dist\server.cjs"),
    [ValidateRange(1024,65535)][int]$Port = 17893,
    [ValidateSet(0,2,6)][int]$AmbushPlayers = 0,
    [switch]$Live
)
$ErrorActionPreference = "Stop"
$Game = Join-Path $Archive "Windows\ForestPatrol\Binaries\Win64\ForestPatrol-Win64-Shipping.exe"
if (-not (Test-Path -LiteralPath $Game)) { throw "Build the Windows package before this check." }
$Output = Join-Path (Split-Path -Parent $PSScriptRoot) $(if ($Live) { "Saved\LiveCheck" } else { "Saved\HostedCheck" })
if ($AmbushPlayers) { $Output = Join-Path $Output "Ambush$AmbushPlayers" }
$Tag = if ($AmbushPlayers) { 'PatrolAmbushCheck' } else { 'PatrolCrewCheck' }
$Processes = [System.Collections.Generic.List[object]]::new()
$Service = $null
function Start-HostedClient([string]$Name, [string]$Code="") {
    $HomeFolder = Join-Path $Output $Name
    [void][IO.Directory]::CreateDirectory($HomeFolder)
    # The offscreen peers share one GPU. Give every process a frame budget
    # so recording a screenshot in one seat doesn't stall another seat.
    # This file lives inside the test's private -UserDir only.
    $Cfg = Join-Path $HomeFolder "Saved\Config\Windows"
    [void][IO.Directory]::CreateDirectory($Cfg)
    $Fps = if ($AmbushPlayers -eq 6) { 24 } else { 30 }
    $Settings = @(
        "[/Script/Engine.GameUserSettings]", "Version=5", "bUseVSync=False", "FrameRateLimit=$Fps.000000"
    )
    [IO.File]::WriteAllLines((Join-Path $Cfg "GameUserSettings.ini"), [string[]]$Settings)
    $Options = '-UserDir="{0}" -MULTIHOME=127.0.0.1 -RenderOffscreen -d3d11 -unattended -nop4 -nosplash -nosound -windowed -ForceRes -NoVSync' -f $HomeFolder
    if ($AmbushPlayers) {
        $Options += " -PatrolAmbushCheck=$Name -PatrolPlayers=$AmbushPlayers -PatrolIndex=$($Processes.Count)"
        $Options += if ($AmbushPlayers -eq 6) { ' -ResX=960 -ResY=540 -corelimit=2' } else { ' -ResX=1280 -ResY=720 -corelimit=3' }
    } else {
        $Options += " -PatrolHostedCheck=$Name -ResX=1152 -ResY=648 -corelimit=3"
    }
    if ($Live) { $Options += ' -PatrolLiveCheck' } else { $Options += " -PatrolLocalPort=$Port" }
    if ($Code) {
        if ($Code -cnotmatch '^[A-HJ-NP-Z2-9]{4}-[A-HJ-NP-Z2-9]{4}$') { throw "Invalid test room code." }
        $Options += " -PatrolInvite=$Code"
    }
    $Started = [DateTime]::UtcNow
    $Job = Start-Process -FilePath $Game -ArgumentList $Options -PassThru -WindowStyle Hidden
    $Peer = [pscustomobject]@{Name=$Name; Folder=(Join-Path $HomeFolder "Saved"); Process=$Job; Started=$Started}
    [void]$Processes.Add($Peer)
    Write-Host "Started $Name in process $($Job.Id)."
    return $Peer
}
function Wait-HostedFile($Peer, [string]$Name, [int]$Timeout) {
    $Path = Join-Path $Peer.Folder $Name
    $Until = [DateTime]::UtcNow.AddSeconds($Timeout)
    do {
        $Info = Get-Item -LiteralPath $Path -ErrorAction SilentlyContinue
        if ($Info -and $Info.Length -gt 0 -and $Info.LastWriteTimeUtc -ge $Peer.Started) {
            return (Get-Content -LiteralPath $Path -Raw).Trim()
        }
        if ($Peer.Process.HasExited) {
            $Report = Join-Path $Peer.Folder "$Tag.txt"
            if (Test-Path -LiteralPath $Report) { Write-Host (Get-Content -LiteralPath $Report -Raw) }
            throw "$($Peer.Name) exited before producing $Name."
        }
        Start-Sleep -Milliseconds 125
    } while ([DateTime]::UtcNow -lt $Until)
    throw "Timed out waiting for $Name from $($Peer.Name)."
}

try {
    if (-not $Live) {
        if (-not (Test-Path -LiteralPath $Bundle)) { throw "Run npm run build before testing online co-op." }
        $Launch = [Diagnostics.ProcessStartInfo]::new()
        $Launch.FileName = (Get-Command node.exe).Source
        $Launch.Arguments = '--max-old-space-size=192 "{0}"' -f (Resolve-Path -LiteralPath $Bundle).Path
        $Launch.CreateNoWindow = $true
        $Launch.UseShellExecute = $false
        $Launch.EnvironmentVariables["PORT"] = "$Port"
        $Launch.EnvironmentVariables["NODE_ENV"] = 'production'
        $Launch.EnvironmentVariables["PUBLIC_ORIGIN"] = 'https://tanks.sterkowitz.com'
        $Service = [Diagnostics.Process]::Start($Launch)
        $Ready = $false
        for ($i=0; $i -lt 40 -and -not $Ready; ++$i) {
            Start-Sleep -Milliseconds 250
            if ($Service.HasExited) { throw "Standalone server failed to start." }
            try {
                $Status = Invoke-RestMethod -Uri "http://127.0.0.1:$Port/healthz" -TimeoutSec 2
                $Ready = ($Status.windows -eq 7 -and (-not $AmbushPlayers -or $Status.ambush -eq 4))
            } catch { $Ready=$false }
        }
        if (-not $Ready -or $Service.HasExited) { throw "Wrong or unavailable Windows game service." }
    }
    $Founder = Start-HostedClient "Founder"
    $Code = Wait-HostedFile $Founder "PatrolInvite.txt" 45
    $Roles = if ($AmbushPlayers -eq 6) { 'Defender','Gunner','Engineer','Commander','Scout' }
        elseif ($AmbushPlayers -eq 2) { 'Defender' } else { 'Gunner','Commander' }
    foreach ($Role in $Roles) {
        $Client = Start-HostedClient $Role $Code
        if ((Wait-HostedFile $Client "PatrolInvite.txt" 45) -cne $Code) { throw "$Role entered the wrong crew." }
    }
    foreach ($Peer in $Processes) {
        $Result = Wait-HostedFile $Peer "$Tag.txt" 139
        Write-Host $Result
        if (-not $Peer.Process.WaitForExit(18000) -or $Peer.Process.ExitCode -ne 0 -or $Result -notmatch "^$Tag PASS") {
            throw "Hosted test failed. Inspect $Output."
        }
    }
    Write-Host "$($Processes.Count) hosted Windows clients passed. Reports and screenshots are under $Output."
}
finally {
    foreach ($Peer in $Processes) {
        if (-not $Peer.Process.HasExited -and -not $Peer.Process.WaitForExit(3000)) {
            Stop-Process -InputObject $Peer.Process -ErrorAction SilentlyContinue
        }
        $Peer.Process.Dispose()
    }
    if ($Service) {
        if (-not $Service.HasExited) { Stop-Process -InputObject $Service -ErrorAction SilentlyContinue }
        $Service.Dispose()
    }
}
