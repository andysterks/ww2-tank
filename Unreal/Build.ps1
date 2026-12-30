param(
    [ValidateSet("Editor", "Assets", "Play", "Package", "Test", "Check", "Verify", "Preview", "AmbushPreview", "StationPreview", "BattleCheck", "CrewCheck", "HostedCheck", "AmbushCheck", "SquadCheck", "RoleCheck", "FigureCheck", "ReplayCheck", "Zip")]
    [string] $Task = "Editor",
    [string] $EngineRoot = $env:UE_59_ROOT,
    [string] $Python = "python",
    [string] $Archive = (Join-Path $PSScriptRoot "Builds\Phase4"),
    [switch] $Admin,
    [switch] $UHD,
    [switch] $ReplayFilm
)
$ErrorActionPreference = "Stop"
$Project = Join-Path $PSScriptRoot "ForestPatrol.uproject"

if ($Admin -and -not $PSBoundParameters.ContainsKey("Archive")) {
    $Archive = Join-Path $PSScriptRoot "Builds\Admin"
}
$BinaryPath = Join-Path $Archive "Windows\ForestPatrol\Binaries\Win64"
$PublicExe = Join-Path $BinaryPath "ForestPatrol-Win64-Shipping.exe"
$LocalExe = Join-Path $BinaryPath "ForestPatrol.exe"
if ($Task -eq "Package" -and (($Admin -and (Test-Path -LiteralPath $PublicExe)) -or
    (-not $Admin -and (Test-Path -LiteralPath $LocalExe)))) {
    throw "Use separate archive directories for the public game and the local admin build."
}

function Confirm-PatrolCommand([string] $Name) {
    if ($LASTEXITCODE -ne 0) { throw "$Name exited with code $LASTEXITCODE" }
}

if ($Task -eq "Test") {
    & (Join-Path $PSScriptRoot "Tests\Run.cmd")
    Confirm-PatrolCommand "Road tests"
    return
}

if ($Task -eq "Zip") {
    if ($Admin -or (Test-Path -LiteralPath $LocalExe) -or -not (Test-Path -LiteralPath $PublicExe)) {
        throw "Only a public Shipping build can be packaged for the updater."
    }
    $GameFolder = Join-Path $Archive "Windows"
    if (-not (Test-Path -LiteralPath "$GameFolder\ForestPatrol.exe")) { throw "Create the Windows package first." }
    Copy-Item -LiteralPath "$PSScriptRoot\QuickStart.txt" -Destination "$GameFolder\Read me.txt" -Force
    Copy-Item -LiteralPath "$PSScriptRoot\Playtest.txt" -Destination "$GameFolder\Playtest.txt" -Force
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $Destination = Join-Path $Archive "ForestPatrol-Windows.zip"
    $Staging = Join-Path $Archive ("Patrol-" + [guid]::NewGuid().ToString("N") + ".tmp")
    $Zip = [System.IO.Compression.ZipFile]::Open($Staging,[System.IO.Compression.ZipArchiveMode]::Create)
    try {
        $Prefix = (Resolve-Path -LiteralPath $Archive).Path.TrimEnd('\') + '\'
        foreach ($Item in Get-ChildItem -LiteralPath $GameFolder -File -Recurse) {
            $Internal = $Item.FullName.Substring($Prefix.Length).Replace('\','/')
            if ($Internal -match '/Saved/|\.pdb$|\.log$|\.dmp$') { continue }
            [void][System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($Zip,$Item.FullName,$Internal,[System.IO.Compression.CompressionLevel]::Optimal)
        }
    } finally {
        $Zip.Dispose()
    }
    Move-Item -LiteralPath $Staging -Destination $Destination -Force
    Get-Item -LiteralPath $Destination | Select-Object FullName,Length
    return
}

if ($Task -eq "CrewCheck") {
    & (Join-Path $PSScriptRoot "Tests\Crew.ps1") -Archive $Archive
    return
}

if ($Task -eq "HostedCheck") {
    & (Join-Path $PSScriptRoot "Tests\Hosted.ps1") -Archive $Archive
    return
}
if ($Task -in "AmbushCheck","SquadCheck","RoleCheck","FigureCheck") {
    $Role = switch ($Task) {
        "SquadCheck" { "Squad" }
        "RoleCheck" { "Roles" }
        "FigureCheck" { "Figures" }
        default { if ($Admin) { "Practice" } else { "Modes" } }
    }
    $Executable = if ($Admin) { $LocalExe } else { $PublicExe }
    $CheckHome = Join-Path $PSScriptRoot "Saved\Ambush$Role"
    $Report = Join-Path $CheckHome "Saved\PatrolAmbushCheck.txt"
    $Options = '-PatrolAmbushCheck={1} -MULTIHOME=127.0.0.1 -UserDir="{0}" -RenderOffscreen -d3d11 -unattended -nop4 -nosplash -nosound -windowed -ResX=1440 -ResY=810 -ForceRes -NoVSync -corelimit=4 -UseFixedTimeStep -FPS=60' -f $CheckHome,$Role
    $Started = [DateTime]::UtcNow
    $Game = Start-Process -FilePath $Executable -ArgumentList $Options -WindowStyle Hidden -PassThru
    if (-not $Game.WaitForExit(150000)) {
        Stop-Process -InputObject $Game -ErrorAction SilentlyContinue
        throw "Ambush $Role timed out. Inspect $CheckHome."
    }
    $Info = Get-Item -LiteralPath $Report -ErrorAction SilentlyContinue
    if ($Info -and $Info.LastWriteTimeUtc -ge $Started) { Get-Content -LiteralPath $Report }
    if ($Game.ExitCode -ne 0 -or -not $Info -or $Info.LastWriteTimeUtc -lt $Started -or
        -not (Select-String -LiteralPath $Report -Pattern '^PatrolAmbushCheck PASS' -Quiet)) {
        throw "Ambush $Role failed (exit $($Game.ExitCode)). Inspect $CheckHome."
    }
    if ($Admin -or $Task -ne "AmbushCheck") { return }
    foreach ($Count in 2,6) {
        & (Join-Path $PSScriptRoot "Tests\Hosted.ps1") -Archive $Archive -AmbushPlayers $Count
    }
    return
}

if ($Task -eq "BattleCheck") {
    $Executable = Join-Path $Archive "Windows\ForestPatrol.exe"
    if (-not (Test-Path -LiteralPath $Executable)) { throw "Create the Windows package first." }
    $CheckHome = Join-Path $PSScriptRoot $(if ($UHD) { "Saved\BattleCheck4K" } else { "Saved\BattleCheck" })
    $Resolution = if ($UHD) { "-ResX=3840 -ResY=2160" } else { "-ResX=1600 -ResY=900" }
    $Report = Join-Path $CheckHome "Saved\PatrolBattleCheck.txt"
    $Arguments = '-PatrolBattleCheck -RenderOffscreen -unattended -nosplash -windowed {1} -ForceRes -NoVSync -corelimit=6 -UserDir="{0}"' -f $CheckHome,$Resolution
    $Started = [DateTime]::UtcNow
    $Game = Start-Process -FilePath $Executable -ArgumentList $Arguments -WindowStyle Hidden -Wait -PassThru
    $Result = Get-Item -LiteralPath $Report -ErrorAction SilentlyContinue
    if ($Game.ExitCode -ne 0 -or -not $Result -or $Result.LastWriteTimeUtc -lt $Started -or
        -not (Select-String -LiteralPath $Report -Pattern 'PatrolBattleCheck PASS' -Quiet)) {
        throw "The combat test did not pass (exit code $($Game.ExitCode)). Inspect $CheckHome."
    }
    Get-Content -LiteralPath $Report
    return
}

if ($Task -eq "Verify") {
    $Executable = Join-Path $Archive "Windows\ForestPatrol.exe"
    if (-not (Test-Path -LiteralPath $Executable)) { throw "Create the Windows package first." }
    $CheckName = if ($UHD) { "PackageCheck4K" } else { "PackageCheck" }
    $Resolution = if ($UHD) { "-ResX=3840 -ResY=2160" } else { "-ResX=1600 -ResY=900" }
    $CheckHome = Join-Path $PSScriptRoot "Saved\$CheckName"
    $Report = Join-Path $CheckHome "Saved\PatrolCheck.txt"
    $Arguments = '-PatrolCheck -RenderOffscreen -unattended -nosplash -windowed {1} -ForceRes -NoVSync -corelimit=6 -UserDir="{0}"' -f $CheckHome,$Resolution
    $Started = [DateTime]::UtcNow
    $Game = Start-Process -FilePath $Executable -ArgumentList $Arguments -WindowStyle Hidden -Wait -PassThru
    $Result = Get-Item -LiteralPath $Report -ErrorAction SilentlyContinue
    if ($Game.ExitCode -ne 0 -or -not $Result -or $Result.LastWriteTimeUtc -lt $Started -or
        -not (Select-String -LiteralPath $Report -Pattern 'FOREST_PATROL_TEST PASS' -Quiet)) {
        throw "The standalone test did not pass (exit code $($Game.ExitCode)). Inspect $CheckHome."
    }
    Get-Content -LiteralPath $Report
    Write-Output "Standalone captures are under $CheckHome\Saved\Screenshots."
    return
}

if (-not $EngineRoot) {
    $key = "HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.9"
    $EngineRoot = Get-ItemPropertyValue -Path $key -Name InstalledDirectory -ErrorAction SilentlyContinue
    if (-not $EngineRoot) { $EngineRoot = "$env:ProgramFiles\Epic Games\UE_5.9" }
}
$Batch = Join-Path $EngineRoot "Engine\Build\BatchFiles"
$Bin = Join-Path $EngineRoot "Engine\Binaries\Win64"
if (-not (Test-Path -LiteralPath "$Batch\Build.bat")) {
    throw "Unreal Engine 5.9 was not found. Set UE_59_ROOT or use -EngineRoot with the UE_5.9 folder."
}
& "$Batch\Build.bat" ForestPatrolEditor Win64 Development "-Project=$Project" -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=3 -NoUBA
Confirm-PatrolCommand "Editor build"
if ($Task -eq "Editor") { return }

$RequiredAssets = @('M_Solid','M_Suppression','S_crash','S_ring','S_pull','S_step1','S_step2','S_step3',
    'S_bolt','S_report','S_vault','S_mp40','S_siren','S_m2a','S_m2b','S_he','S_dirt1','S_dirt2','S_dirt3',
    'S_m1919a','S_m1919b','S_m1919c','S_m1919d',
    'S_steel1','S_steel2','S_steel3','S_steel4','S_steel5','S_cookfire','S_blowoff','T_Cupola','T_Periscopic')
if ($Task -eq "Assets" -or ($RequiredAssets | Where-Object {
    -not (Test-Path -LiteralPath "$PSScriptRoot\Content\Patrol\$_.uasset")
})) {
    & $Python "$PSScriptRoot\Tools\Prepare.py"
    Confirm-PatrolCommand "Texture and audio preparation"
    & "$Bin\UnrealEditor-Cmd.exe" $Project -run=pythonscript "-script=$PSScriptRoot\Tools\Bake.py" -unattended -nop4 -nosplash -nullrhi -corelimit=4 -nosound -stdout -FullStdOutLogOutput
    Confirm-PatrolCommand "Asset import"
    foreach ($RequiredAsset in $RequiredAssets) {
        if (-not (Test-Path -LiteralPath "$PSScriptRoot\Content\Patrol\$RequiredAsset.uasset")) {
            throw "Asset import is missing $RequiredAsset."
        }
    }
}
# Rebuild the fire material if either its graph or the embedded HLSL changed.
# This path doesn't require the character or texture preparation toolchain.
$FireSource = Get-Item -LiteralPath "$PSScriptRoot\Tools\BakeFire.py", "$PSScriptRoot\Tools\Fire.ush"
$FireWrite = ($FireSource | Sort-Object LastWriteTimeUtc -Descending | Select-Object -First 1).LastWriteTimeUtc
$FireAssets = 'M_Fire','T_Eddies' | ForEach-Object { "$PSScriptRoot\Content\Patrol\$_.uasset" }
if ($Task -eq "Assets" -or ($FireAssets | Where-Object {
    $Item = Get-Item -LiteralPath $_ -ErrorAction SilentlyContinue
    -not $Item -or $Item.LastWriteTimeUtc -lt $FireWrite
})) {
    & "$Bin\UnrealEditor-Cmd.exe" $Project -run=pythonscript "-script=$PSScriptRoot\Tools\BakeFire.py" -unattended -nop4 -nosplash -nullrhi -corelimit=4 -nosound -stdout -FullStdOutLogOutput
    Confirm-PatrolCommand "Fire material"
    foreach ($Path in $FireAssets) {
        if (-not (Test-Path -LiteralPath $Path)) { throw "Missing fire asset $Path." }
    }
}
$CharacterFolder = Join-Path $PSScriptRoot "Content\Patrol\Characters"
$CharacterAssets = @("SK_Otto", "SK_Commander", "SK_Otto_Loose", "SK_Commander_Loose") | ForEach-Object {
    "$_\SkeletalMeshes\$_.uasset"
    "$_\SkeletalMeshes\$($_)_Skeleton.uasset"
}
$CharacterAssets += @('T_Grain', 'T_Weft', 'T_Jack', 'T_Otto', 'M_Cloth', 'M_Duck', 'M_Hide', 'M_Iron',
    'M_Coat', 'M_Brass', 'M_Glass', 'M_Eye', 'M_Jack', 'M_Otto', 'M_Rubber', 'M_Stitch') |
    ForEach-Object { "$_.uasset" }
$CharacterSource = @(Get-ChildItem -LiteralPath "$PSScriptRoot\Design\Characters" -File |
    Where-Object { $_.Extension -in '.png','.glb' })
$CharacterSource += Get-Item -LiteralPath "$PSScriptRoot\Tools\BakeCharacters.py", "$PSScriptRoot\Tools\SeparateRig.py"
$NewestSource = ($CharacterSource | Sort-Object LastWriteTimeUtc -Descending | Select-Object -First 1).LastWriteTimeUtc
if ($Task -eq "Assets" -or ($CharacterAssets | Where-Object {
    $Asset = Get-Item -LiteralPath (Join-Path $CharacterFolder $_) -ErrorAction SilentlyContinue
    -not $Asset -or $Asset.LastWriteTimeUtc -lt $NewestSource
})) {
    & "$Bin\UnrealEditor-Cmd.exe" $Project -run=pythonscript "-script=$PSScriptRoot\Tools\BakeCharacters.py" -unattended -nop4 -nosplash -nullrhi -corelimit=4 -nosound -stdout -FullStdOutLogOutput
    Confirm-PatrolCommand "Character meshes"
    foreach ($Name in $CharacterAssets) {
        if (-not (Test-Path -LiteralPath (Join-Path $CharacterFolder $Name))) { throw "Missing character asset $Name." }
    }
}
if ($Task -eq "ReplayCheck") {
    # Exercise the regular clock, input, HUD and renderer, using isolated
    # editor profiles. These fixtures are excluded from the public build.
    $Scenes = @("Rocket", "Sherman", "Stuka", "Runner", "Rifle", "Patrol", "ShermanLoss", "PanzerLoss", "TurretCrush", "WalkUnder")
    $Options = if ($ReplayFilm) { @("-ReplayFilm","-DeterministicAudio","-FPS=30") } else { @("-nosound","-FPS=60") }
    for ($i=0; $i -lt $Scenes.Count; ++$i) {
        $Case = switch ($Scenes[$i]) {
            "ShermanLoss" { 2 }
            "PanzerLoss" { 5 }
            "TurretCrush" { 6 }
            "WalkUnder" { 7 }
            default { $i }
        }
        $Branch = if ($Scenes[$i].EndsWith("Loss") -or $Case -in 6,7) { "-ThrowTurret" }
                  elseif ($Case -in 2,5) { "-KeepTurret" } else { "" }
        $Profile = Join-Path $PSScriptRoot "Saved\ReplayCheck\$($Scenes[$i])"
        [void][IO.Directory]::CreateDirectory($Profile)
        $Report = Join-Path $Profile "Saved\PatrolAmbushCheck.txt"
        $Started = [DateTime]::UtcNow
        $Arguments = '"{0}" -game -PatrolAmbushCheck=Replay -ReplayCase={1} -MULTIHOME=127.0.0.1 -UserDir="{2}" -RenderOffscreen -d3d11 -unattended -nop4 -nosplash -windowed -ResX=1440 -ResY=810 -ForceRes -NoVSync -corelimit=4 -UseFixedTimeStep {3} -abslog="{2}\Capture.log"' -f $Project,$Case,$Profile,(($Options -join ' ') + ' ' + $Branch)
        $Game = Start-Process -FilePath "$Bin\UnrealEditor-Cmd.exe" -ArgumentList $Arguments -WindowStyle Hidden -PassThru
        if (-not $Game.WaitForExit(240000)) {
            Stop-Process -InputObject $Game -ErrorAction SilentlyContinue
            throw "Replay check timed out. Inspect $Profile."
        }
        if ($Game.ExitCode -ne 0) { throw "Replay capture exited with code $($Game.ExitCode). Inspect $Profile." }
        if (-not (Test-Path -LiteralPath $Report) -or (Get-Item -LiteralPath $Report).LastWriteTimeUtc -lt $Started -or
            -not (Select-String -LiteralPath $Report -Pattern "^PatrolAmbushCheck PASS Replay case $Case " -Quiet)) {
            throw "Replay check failed. Inspect $Profile."
        }
        if ($ReplayFilm) {
            $Track = Get-Item -LiteralPath "$Profile\Saved\BouncedWavFiles\Replay.wav"
            $Frames = Get-ChildItem -LiteralPath "$Profile\Saved\Screenshots\WindowsEditor\Replay" -Filter "Frame-*.png" |
                Where-Object { $_.LastWriteTimeUtc -ge $Started }
            $Summary = Get-Content -LiteralPath $Report -First 1
            if ($Track.LastWriteTimeUtc -lt $Started -or $Track.Length -lt 100000 -or
                $Summary -notmatch "playback (\d+) frames" -or $Frames.Count -ne [int]$Matches[1]) {
                throw "Missing replay audio or frames in $Profile."
            }
        }
        Get-Content -LiteralPath $Report -First 1
    }
    return
}

if ($Task -eq "Check") {
    $Report = Join-Path $PSScriptRoot "Saved\Logs\ForestPatrolCheck.log"
    & "$Bin\UnrealEditor-Cmd.exe" $Project -game -PatrolCheck -RenderOffscreen -d3d11 -unattended -nop4 -nosplash -windowed -ResX=1440 -ResY=900 -ForceRes -NoVSync -corelimit=6 "-abslog=$Report"
    Confirm-PatrolCommand "Range check"
    if (-not (Select-String -LiteralPath $Report -Pattern "FOREST_PATROL_TEST PASS" -Quiet)) {
        throw "The range check did not complete. Inspect $Report."
    }
    Write-Output "Range check passed. See $PSScriptRoot\Saved\Screenshots."
}
if ($Task -in "Preview","AmbushPreview","StationPreview") {
    $Report = Join-Path $PSScriptRoot "Saved\Logs\$Task.log"
    $Extra = @()
    $Title = "ForestPatrol"
    $Source = "PatrolFootage2"
    $Expected = "PATROL_PREVIEW frames=870 shots=3 hits=3 cleared=2"
    $Duration = 29
    if ($Task -eq "StationPreview") {
        $Extra += "-StationFilm"
        $Title = "Stations"
        $Source = "StationFootage"
        $Expected = "STATION_PREVIEW frames=330 outside=1"
        $Duration = 11
    }
    if ($Task -eq "AmbushPreview") {
        $Extra += "-AmbushFilm"
        $Title = "Ambush"
        $Source = "AmbushFootage"
        $Expected = "AMBUSH_PREVIEW frames=600 cleared=1 belt=[1-9][0-9]"
        $Duration = 20
    }
    $Started = [DateTime]::UtcNow
    & "$Bin\UnrealEditor-Cmd.exe" $Project -game -PatrolPreview @Extra -RenderOffscreen -d3d11 -unattended -nop4 -nosplash -windowed -ResX=1600 -ResY=900 -ForceRes -NoVSync -corelimit=6 -UseFixedTimeStep -FPS=30 -DeterministicAudio "-abslog=$Report"
    Confirm-PatrolCommand "Gameplay capture"
    if (-not (Select-String -LiteralPath $Report -Pattern $Expected -Quiet)) {
        throw "The preview did not complete. Inspect $Report."
    }
    $Frames = Join-Path $PSScriptRoot "Saved\$Source"
    $Sound = Join-Path $PSScriptRoot "Saved\BouncedWavFiles\$Title.wav"
    $Fresh = Get-ChildItem -LiteralPath $Frames -Filter 'Frame-*.png' | Where-Object { $_.LastWriteTimeUtc -ge $Started }
    if ($Fresh.Count -ne ($Duration * 30) -or (Get-Item -LiteralPath $Sound).LastWriteTimeUtc -lt $Started -or
        (Get-Item -LiteralPath $Sound).Length -lt 100000) {
        throw "Expected $($Duration * 30) frames and the in-game audio recording."
    }
    $FFmpeg = & $Python -c 'import imageio_ffmpeg;print(imageio_ffmpeg.get_ffmpeg_exe())'
    Confirm-PatrolCommand "Finding FFmpeg in the supplied Python environment"
    [void][IO.Directory]::CreateDirectory($Archive)
    $Movie = Join-Path $Archive "$Title-Preview.mp4"
    $Fades = "afade=t=in:st=0:d=0.2,afade=t=out:st=$($Duration - 1).55:d=0.45"
    & $FFmpeg -hide_banner -loglevel error -y -framerate 30 -start_number 0 -i "$Frames\Frame-%04d.png" -i $Sound -t $Duration -c:v libx264 -threads 6 -preset medium -crf 17 -pix_fmt yuv420p -movflags +faststart -c:a aac -b:a 192k -af $Fades $Movie
    Confirm-PatrolCommand "Gameplay encoding"
    Write-Output "Recorded $Movie"
}
if ($Task -eq "Play") {
    & "$Bin\UnrealEditor.exe" $Project -game -windowed -ResX=1600 -ResY=900 -nosplash
}
if ($Task -eq "Package") {
    $Client = if ($Admin) { "Development" } else { "Shipping" }
    $Dependencies = Join-Path $EngineRoot 'Engine\Binaries\ThirdParty\AppLocalDependencies'
    & "$Batch\RunUAT.bat" BuildCookRun "-project=$Project" -platform=Win64 "-clientconfig=$Client" -noP4 -unattended -skipbuildeditor '-AdditionalCookerOptions=-corelimit=4' -utf8output -build -cook -stage -pak -iostore -compressed -package -archive "-archivedirectory=$Archive" "-applocaldirectory=$Dependencies" -nodebuginfo '-ubtargs=-NoUBA -MaxParallelActions=3'
    Confirm-PatrolCommand "Packaging"
    if (-not (Test-Path -LiteralPath "$Archive\Windows\ForestPatrol.exe")) { throw "The Windows package was not created." }
    foreach ($Runtime in 'vcruntime140.dll','vcruntime140_1.dll','msvcp140.dll') {
        if (-not (Test-Path -LiteralPath "$Archive\Windows\ForestPatrol\Binaries\Win64\$Runtime")) {
            throw "The Windows package needs the local C++ runtime file $Runtime."
        }
    }
    $Expected = if ($Admin) { $LocalExe } else { $PublicExe }
    if (-not (Test-Path -LiteralPath $Expected)) { throw "Missing $Client binary at $Expected" }
    Write-Output "Launch $Archive\Windows\ForestPatrol.exe"
}
