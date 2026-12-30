param(
    [ValidateSet("InitKey","Build","Test","Sign","CheckPublished")][string]$Task = "Build",
    [string]$Archive = (Join-Path $PSScriptRoot "..\Builds\Phase4"),
    [string]$Version = "0.9.11"
)
$ErrorActionPreference = 'Stop'
$Public = Join-Path $PSScriptRoot "Release.pub"
$KeyHome = Join-Path $env:LOCALAPPDATA "ForestPatrol\Publishing"
$Secret = Join-Path $KeyHome "WindowsUpdate.dpapi"
$Window = Join-Path $Archive "ForestPatrol-Launcher.exe"
$Terms = Join-Path $PSScriptRoot "..\Playtest.txt"
$Compiler = Join-Path $env:WINDIR "Microsoft.NET\Framework64\v4.0.30319\csc.exe"
$Utf8 = [Text.UTF8Encoding]::new($false)

function New-PatrolSigner {
    $Provider = [Security.Cryptography.CspParameters]::new(24)
    $Signer = [Security.Cryptography.RSACryptoServiceProvider]::new(3072,$Provider)
    $Signer.PersistKeyInCsp = $false
    return $Signer
}

if ($Task -eq "InitKey") {
    if ((Test-Path -LiteralPath $Secret) -or (Test-Path -LiteralPath $Public)) {
        throw "Release identity already exists. Never replace it when preparing a new version."
    }
    $Signer = New-PatrolSigner
    try {
        [void][IO.Directory]::CreateDirectory($KeyHome)
        $Blob = $Signer.ExportCspBlob($true)
        $Protected = [Security.Cryptography.ProtectedData]::Protect($Blob,$null,[Security.Cryptography.DataProtectionScope]::CurrentUser)
        [IO.File]::WriteAllBytes($Secret,$Protected)
        [IO.File]::WriteAllText($Public,$Signer.ToXmlString($false),$Utf8)
        Write-Host "Created a user-protected release identity. Only the public portion is in the project."
    } finally {
        if ($Blob) { [Array]::Clear($Blob,0,$Blob.Length) }
        $Signer.Dispose()
    }
    return
}

[void][IO.Directory]::CreateDirectory($Archive)
$Archive = (Resolve-Path -LiteralPath $Archive).Path
$GameZip = Join-Path $Archive 'ForestPatrol-Windows.zip'
if ($Task -eq 'Sign' -or ($Task -eq 'Test' -and (Test-Path -LiteralPath $GameZip))) {
    # Run the same distribution check before local signing and in the release workflow.
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $Package = [System.IO.Compression.ZipFile]::OpenRead($GameZip)
    try {
        $Binary = "Windows/ForestPatrol/Binaries/Win64/"
        if (-not $Package.GetEntry($Binary + "ForestPatrol-Win64-Shipping.exe") -or
            ($Binary + "ForestPatrol.exe") -in $Package.Entries.FullName) {
            throw "Only the public Shipping build can be released. Check for a Development executable."
        }
    } finally {
        $Package.Dispose()
    }
}
if ($Task -eq "Sign") {
    if ($Version -cnotmatch '^(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})$') { throw "Use a three-part version." }
    $Zip = Get-Item -LiteralPath $GameZip
    if ($Zip.Length -lt 1MB -or $Zip.Length -gt 1GB) { throw "Unexpected game package size." }
    $Digest = (Get-FileHash -LiteralPath $Zip.FullName -Algorithm SHA256).Hash
    $Signer = New-PatrolSigner
    try {
        $Blob = [Security.Cryptography.ProtectedData]::Unprotect([IO.File]::ReadAllBytes($Secret),$null,[Security.Cryptography.DataProtectionScope]::CurrentUser)
        $Signer.ImportCspBlob($Blob)
        if ($Signer.ToXmlString($false) -cne [IO.File]::ReadAllText($Public)) { throw "Release identity mismatch." }
        $Record = "ForestPatrol/Windows/1`n$Version`n$($Zip.Length)`n$Digest`n"
        $Signature = $Signer.SignData($Utf8.GetBytes($Record),[Security.Cryptography.CryptoConfig]::MapNameToOID("SHA256"))
        $Payload = $Record + [Convert]::ToBase64String($Signature) + "`n"
        [IO.File]::WriteAllText("$Archive\ForestPatrol.update",$Payload,$Utf8)
        Write-Host "Signed $Version ($($Zip.Length) bytes) $Digest"
    } finally {
        if ($Blob) { [Array]::Clear($Blob,0,$Blob.Length) }
        $Signer.Dispose()
    }
    return
}

$Options = @('/nologo','/optimize+','/warnaserror+','/platform:x64','/langversion:5',
    '/r:System.IO.Compression.dll','/r:System.IO.Compression.FileSystem.dll','/r:System.Windows.Forms.dll',
    '/r:System.Drawing.dll',"/resource:$Public,Release.pub","/resource:$Terms,Playtest.txt")
if ($Task -eq "Build") {
    & $Compiler @Options /target:winexe "/out:$Window" "/win32icon:$PSScriptRoot\Badge.ico" "$PSScriptRoot\Update.cs" "$PSScriptRoot\Shortcut.cs" "$PSScriptRoot\Launcher.cs"
    if ($LASTEXITCODE -ne 0) { throw "Launcher build failed." }
    Get-Item -LiteralPath $Window | Select-Object FullName,Length
} else {
    $Temp = Join-Path $PSScriptRoot "..\Intermediate\UpdateTests"
    [void][IO.Directory]::CreateDirectory($Temp)
    if ($Task -eq "CheckPublished") {
        & $Compiler @Options /target:exe "/out:$Temp\CheckPublished.exe" "$PSScriptRoot\Update.cs" "$PSScriptRoot\CheckPublished.cs"
        if ($LASTEXITCODE -ne 0) { throw "Could not build the public update check." }
        & "$Temp\CheckPublished.exe" $Archive $Version
        if ($LASTEXITCODE -ne 0) { throw "Check of the published download failed." }
        return
    }
    & $Compiler @Options /target:exe "/out:$Temp\UpdateTests.exe" "$PSScriptRoot\Update.cs" "$PSScriptRoot\Shortcut.cs" "$PSScriptRoot\UpdateTests.cs"
    if ($LASTEXITCODE -ne 0) { throw "Launcher tests failed to build." }
    & "$Temp\UpdateTests.exe" $Archive
    if ($LASTEXITCODE -ne 0) { throw "Launcher tests failed." }
}
