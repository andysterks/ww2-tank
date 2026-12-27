param(
    [ValidateSet("Editor", "Assets", "Play", "Package", "Test", "Check", "Verify", "Preview", "AmbushPreview", "StationPreview", "BattleCheck", "CrewCheck", "HostedCheck", "AmbushCheck", "SquadCheck", "RoleCheck", "Zip")]
    [string] $Task = "Editor",
    [string] $EngineRoot = $env:UE_59_ROOT,
    [string] $Python = "python",
    [string] $Archive = (Join-Path $PSScriptRoot "Builds\Phase4"),
    [switch] $UHD
)
$ErrorActionPreference = "Stop"
$Project = Join-Path $PSScriptRoot "ForestPatrol.uproject"

function Confirm-PatrolCommand([string] $Name) {
    if ($LASTEXITCODE -ne 0) { throw "$Name exited with code $LASTEXITCODE" }
}

if ($Task -eq "Test") {
    & (Join-Path $PSScriptRoot "Tests\Run.cmd")
    Confirm-PatrolCommand "Road tests"
    return
}

if ($Task -eq "Zip") {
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
if ($Task -in "AmbushCheck","SquadCheck","RoleCheck") {
    $Role = if ($Task -eq "SquadCheck") { "Squad" } elseif ($Task -eq "RoleCheck") { "Roles" } else { "Practice" }
    $Executable = Join-Path $Archive "Windows\ForestPatrol\Binaries\Win64\ForestPatrol-Win64-Shipping.exe"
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
    if ($Task -ne "AmbushCheck") { return }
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

if ($Task -eq "Assets" -or -not (Test-Path -LiteralPath "$PSScriptRoot\Content\Patrol\M_Solid.uasset") -or
    -not (Test-Path -LiteralPath "$PSScriptRoot\Content\Patrol\S_crash.uasset") -or
    -not (Test-Path -LiteralPath "$PSScriptRoot\Content\Patrol\S_ring.uasset") -or
    -not (Test-Path -LiteralPath "$PSScriptRoot\Content\Patrol\S_pull.uasset") -or
    -not (Test-Path -LiteralPath "$PSScriptRoot\Content\Patrol\S_report.uasset") -or
    -not (Test-Path -LiteralPath "$PSScriptRoot\Content\Patrol\S_vault.uasset") -or
    -not (Test-Path -LiteralPath "$PSScriptRoot\Content\Patrol\S_mp40.uasset") -or
    -not (Test-Path -LiteralPath "$PSScriptRoot\Content\Patrol\S_siren.uasset") -or
    -not (Test-Path -LiteralPath "$PSScriptRoot\Content\Patrol\M_Suppression.uasset") -or
    -not (Test-Path -LiteralPath "$PSScriptRoot\Content\Patrol\T_Cupola.uasset") -or
    -not (Test-Path -LiteralPath "$PSScriptRoot\Content\Patrol\T_Periscopic.uasset")) {
    & $Python "$PSScriptRoot\Tools\Prepare.py"
    Confirm-PatrolCommand "Texture and audio preparation"
    & "$Bin\UnrealEditor-Cmd.exe" $Project -run=pythonscript "-script=$PSScriptRoot\Tools\Bake.py" -unattended -nop4 -nosplash -nullrhi -corelimit=4 -nosound -stdout -FullStdOutLogOutput
    Confirm-PatrolCommand "Asset import"
    foreach ($RequiredAsset in 'M_Solid','M_Suppression','S_crash','S_ring','S_pull','S_step1','S_step2','S_step3','S_bolt','S_report','S_vault','S_mp40','S_siren','T_Cupola','T_Periscopic') {
        if (-not (Test-Path -LiteralPath "$PSScriptRoot\Content\Patrol\$RequiredAsset.uasset")) {
            throw "Asset import is missing $RequiredAsset."
        }
    }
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
    $Dependencies = Join-Path $EngineRoot 'Engine\Binaries\ThirdParty\AppLocalDependencies'
    & "$Batch\RunUAT.bat" BuildCookRun "-project=$Project" -platform=Win64 -clientconfig=Shipping -noP4 -unattended -skipbuildeditor '-AdditionalCookerOptions=-corelimit=4' -utf8output -build -cook -stage -pak -iostore -compressed -package -archive "-archivedirectory=$Archive" "-applocaldirectory=$Dependencies" -nodebuginfo '-ubtargs=-NoUBA -MaxParallelActions=3'
    Confirm-PatrolCommand "Packaging"
    if (-not (Test-Path -LiteralPath "$Archive\Windows\ForestPatrol.exe")) { throw "The Windows package was not created." }
    foreach ($Runtime in 'vcruntime140.dll','vcruntime140_1.dll','msvcp140.dll') {
        if (-not (Test-Path -LiteralPath "$Archive\Windows\ForestPatrol\Binaries\Win64\$Runtime")) {
            throw "The Windows package needs the local C++ runtime file $Runtime."
        }
    }
    Write-Output "Launch $Archive\Windows\ForestPatrol.exe"
}
