param(
    [ValidateSet('Validate','Pack')][string]$Task = 'Validate',
    [Parameter(Mandatory)][string]$Archive,
    [Parameter(Mandatory)][string]$IdentityFile,
    [Parameter(Mandatory)][string]$MakePkg,
    [string]$Output = (Join-Path $PSScriptRoot '..\Builds\Store'),
    [string]$KeyFile = (Join-Path $env:LOCALAPPDATA 'ForestPatrol\Publishing\Store.lekb')
)
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$Project = (Resolve-Path "$PSScriptRoot\..").Path
$Archive = (Resolve-Path -LiteralPath $Archive).Path
$MakePkg = (Resolve-Path -LiteralPath $MakePkg).Path
$Signer = Get-AuthenticodeSignature -LiteralPath $MakePkg
if ($Signer.Status -ne 'Valid' -or $Signer.SignerCertificate.GetNameInfo('SimpleName',$false) -ne 'Microsoft Corporation') {
    throw 'Use makepkg.exe from the Microsoft GDK.'
}
$Identity = Get-Content -Raw -LiteralPath $IdentityFile | ConvertFrom-Json
if ($Identity.Name -cnotmatch '^[A-Za-z0-9.-]{3,50}$' -or
    $Identity.Publisher -notmatch '^CN=[a-f0-9-]{36}$' -or
    $Identity.StoreId -notmatch '^[0-9a-z]{12}$' -or
    $Identity.TitleId -notmatch '^[0-9a-f]{8}$' -or
    $Identity.MSAAppId -notmatch '^([0-9a-f]{16}|[0-9a-f-]{36})$' -or
    !$Identity.DisplayName -or !$Identity.PublisherDisplayName) { throw 'Check the product identity on Game setup.' }
$Manifest = Get-Content -LiteralPath "$Archive\ForestPatrol.update"
$Version = $Manifest[1]
if ("ProjectVersion=$Version" -cnotin (Get-Content "$Project\Config\DefaultGame.ini")) { throw 'Wrong game version.' }
$Zip = "$Archive\ForestPatrol-Windows.zip"
# Authenticate and exercise the exact public archive before staging its game content.
& "$Project\Launcher\Release.ps1" Test -Archive $Archive
if ((Get-FileHash -LiteralPath $Zip).Hash -cne $Manifest[3]) { throw 'Archive changed during verification.' }
$Build = Join-Path $Output ("Store-$Version-" + [guid]::NewGuid().ToString('N').Substring(0,8))
$Build = [IO.Directory]::CreateDirectory($Build).FullName
$Stage = Join-Path $Build 'Windows'
$Assets = Join-Path $Stage 'StoreAssets'
$Listing = Join-Path $Build 'Listing'
$Drop = Join-Path $Build 'Submission'
Add-Type -AssemblyName System.IO.Compression.FileSystem
[IO.Compression.ZipFile]::ExtractToDirectory($Zip,$Build)
foreach ($Dir in $Assets,$Listing,$Drop) { [void][IO.Directory]::CreateDirectory($Dir) }
# The Store runs the native game directly. Never ship the self-updater, the
# bootstrapper, debug files or machine-specific Unreal staging manifests.
foreach ($Name in 'ForestPatrol.exe','Manifest_NonUFSFiles_Win64.txt','Manifest_UFSFiles_Win64.txt') {
    $Item = Join-Path $Stage $Name
    if (Test-Path -LiteralPath $Item) { Remove-Item -LiteralPath $Item }
}
$Exe = 'ForestPatrol\Binaries\Win64\ForestPatrol-Win64-Shipping.exe'
$Binaries = @(Get-ChildItem $Stage -Recurse -File -Filter *.exe)
if ($Binaries.Count -ne 1 -or $Binaries[0].FullName -ne "$Stage\$Exe") { throw 'Unexpected game entry point.' }
foreach ($File in Get-ChildItem $Stage -Recurse -File) {
    if ($File.Extension -notin '.exe','.dll','.pak','.ucas','.utoc','.txt','.ini','.cur','.bin') { throw "Unexpected Store file $($File.Name)" }
    if ($File.Extension -eq '.dll' -and (Get-AuthenticodeSignature -LiteralPath $File.FullName).Status -ne 'Valid') {
        throw "Check the publisher of $($File.Name)"
    }
}
$UTF8 = [Text.UTF8Encoding]::new($false)
$Help = [IO.File]::ReadAllText("$Stage\Read me.txt")
$Help = $Help -replace '(?s)Start with ForestPatrol-Launcher.+?AMBUSH WITH A COMPUTER SQUAD', ("Open the game from Start. Microsoft Store manages updates." +
    [Environment]::NewLine + "Read Playtest.txt. Start with low volume. Alt + Enter toggles fullscreen." +
    [Environment]::NewLine + [Environment]::NewLine + "AMBUSH WITH A COMPUTER SQUAD")
if ($Help -match 'ForestPatrol-Launcher') { throw 'Review the Store instructions.' }
[IO.File]::WriteAllText("$Stage\Read me.txt",$Help,$UTF8)
$Terms = [IO.File]::ReadAllText("$Stage\Playtest.txt") -replace 'The Windows launcher contacts GitHub for\r?\nupdates\.', 'Microsoft Store handles updates.'
[IO.File]::WriteAllText("$Stage\Playtest.txt",$Terms,$UTF8)
$Compiler = "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
$Draw = Join-Path $Build 'Draw.exe'
& $Compiler /nologo /optimize+ /warnaserror+ /target:exe /main:ForestPatrol.StoreArtwork "/out:$Draw" /r:System.IO.Compression.dll /r:System.IO.Compression.FileSystem.dll /r:System.Windows.Forms.dll /r:System.Drawing.dll "$Project\Launcher\Update.cs" "$Project\Launcher\Shortcut.cs" "$Project\Launcher\Launcher.cs" "$PSScriptRoot\Artwork.cs"
if ($LASTEXITCODE) { throw 'Store artwork compilation failed.' }
& $Draw $Assets $Listing
if ($LASTEXITCODE) { throw 'Store artwork failed.' }
Copy-Item -LiteralPath "$PSScriptRoot\Listing.md" -Destination $Listing
[xml]$Config = @'
<Game configVersion="1">
  <Identity Name="" Publisher="" Version="" />
  <ExecutableList>
    <Executable Name="" Id="Game" TargetDeviceFamily="PC" Architecture="x64"/>
  </ExecutableList>
  <DesktopRegistration>
    <DependencyList>
      <KnownDependency Name="VC14"/>
    </DependencyList>
  </DesktopRegistration>
  <ShellVisuals DefaultDisplayName="" PublisherDisplayName="" BackgroundColor="#0F1A16"
    Description="Drive a Sherman or defend the Ardennes in a first-person tank ambush."
    StoreLogo="StoreAssets\Badge100.png" Square44x44Logo="StoreAssets\Badge44.png"
    Square150x150Logo="StoreAssets\Badge150.png" Square480x480Logo="StoreAssets\Badge480.png"
    SplashScreenImage="StoreAssets\Splash.png"/>
  <StoreId/>
  <TitleId/>
  <MSAAppId/>
</Game>
'@
$Config.Game.Identity.Name = $Identity.Name
$Config.Game.Identity.Publisher = $Identity.Publisher
$Config.Game.Identity.Version = "$Version.0"
$Config.Game.ExecutableList.Executable.Name = $Exe
$Config.Game.ShellVisuals.DefaultDisplayName = $Identity.DisplayName
$Config.Game.ShellVisuals.PublisherDisplayName = $Identity.PublisherDisplayName
$Config.Game.StoreId = $Identity.StoreId
$Config.Game.TitleId = $Identity.TitleId
$Config.Game.MSAAppId = $Identity.MSAAppId
$Config.Save("$Stage\MicrosoftGame.config")
$Layout = Join-Path $Build 'layout.xml'
& $MakePkg genmap /d $Stage /f $Layout
if ($LASTEXITCODE) { throw 'Could not map the staged content.' }
# Genmap includes intermediate folders even when their only children are
# other directories. Each leaf has its own non-recursive file group.
[xml]$Map = Get-Content -Raw -LiteralPath $Layout
foreach ($Group in @($Map.SelectNodes('//FileGroup[@Include="*.*"]'))) {
    if (!(Get-ChildItem -LiteralPath (Join-Path $Stage $Group.SourcePath) -File -Force)) {
        [void]$Group.ParentNode.RemoveChild($Group)
    }
}
$Map.Save($Layout)
$Arguments = @('/pc','/d',$Stage,'/pd',$Drop,'/f',$Layout,'/loggable')
if ($Task -eq 'Pack') {
    if (!(Test-Path -LiteralPath $KeyFile -PathType Leaf)) {
        throw 'Create and protect a stable Store key with makepkg genkey /ekb before packing.'
    }
    $Arguments += @('/lk',(Resolve-Path -LiteralPath $KeyFile).Path)
}
Write-Output "Store build at $Build"
& $MakePkg $Task.ToLowerInvariant() @Arguments
if ($LASTEXITCODE) { throw "Microsoft GDK $Task failed. Check $Drop" }
if ($Task -eq 'Pack' -and (@(Get-ChildItem $Drop -File -Filter *.msixvc).Count -ne 1 -or
    @(Get-ChildItem $Drop -File -Filter *.ekb).Count -ne 1)) {
    throw 'Expected one release package and its submission license.'
}
# MakePkg can exit successfully with certification failures in the XML.
$Reports = @(Get-ChildItem -LiteralPath $Drop -File -Filter 'Validator*.xml')
if ($Reports.Count -ne 1) { throw "Expected a single submission validator report under $Drop." }
[xml]$Validation = Get-Content -LiteralPath $Reports[0].FullName -Raw
$Summary = $Validation.SelectSingleNode('/XboxOneSubmissionValidator/ValidationSummary')
if (!$Summary -or $Summary.TotalFailures -cne '0' -or $Validation.SelectNodes('//failure[@Id]').Count) {
    $Issues = $Validation.SelectNodes('//failure[@Id]') | ForEach-Object { $_.Id } | Sort-Object -Unique
    throw "Microsoft GDK validation failed ($($Issues -join ', ')). See $($Reports[0].FullName)"
}
Write-Output "GDK validator passed with 0 failures and $($Summary.TotalWarnings) warnings."
if ($Validation.SelectSingleNode('//*[@Id="ILI_ExecutableNotRsaSigned"]')) {
    Write-Warning 'The game executable lacks an RSA publisher signature. Verify a Store installation on a PC with Smart App Control enabled.'
}
Get-ChildItem $Drop -File | Get-FileHash -Algorithm SHA256 | Format-List
