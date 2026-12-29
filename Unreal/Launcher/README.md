# Windows distribution

Open [ForestPatrol-Launcher.exe](https://github.com/andysterks/ww2-tank/releases/latest/download/ForestPatrol-Launcher.exe) to check for new game builds. The optional desktop shortcut keeps a copy of the launcher under `%LOCALAPPDATA%\ForestPatrol\Windows`. Each new game version downloads in full. Checking again on the same version fetches only a small manifest. Updates happen before a game starts. Opening an old preview or the portable game executable skips this process.

The launcher verifies the signed version, byte count and SHA-256 digest using the public key embedded at build time. It unpacks a fresh directory, validates the game files and atomically switches the active installation. Failed downloads leave the installed game playable. The previous installation is retained. Use `--offline` to launch the current installation without a network check, or `--previous` for one launch of the previous build. An older game may be unable to play online. The launcher itself requires a manual download if it changes. Neither EXE has an Authenticode publisher signature.

## Publish a release

The Windows development machine builds the licensed Unreal game and signs its manifest. Back up the publishing Windows profile and its protected key in `%LOCALAPPDATA%\ForestPatrol\Publishing` separately from source control. The key is protected with current-user DPAPI. Never upload it to CI or a release. The optional **InitKey** command is only for a new distribution with a different trust root. Shipped launchers require the existing signing identity.

1. Increase the three-part version in `Config/DefaultGame.ini`. Run the [build and gameplay checks](../README.md), including hosted co-op and Ambush. Use the same archive folder for all commands.
2. From the repository root run the following PowerShell commands. **Test** verifies the full signed ZIP when the update manifest is present.

```powershell
$folder = (Resolve-Path Unreal/Builds/Phase4).Path
$version = '0.9.10'
./Unreal/Build.ps1 Zip -Archive $folder
./Unreal/Launcher/Release.ps1 Build -Archive $folder
./Unreal/Launcher/Release.ps1 Sign -Version $version -Archive $folder
./Unreal/Launcher/Release.ps1 Test -Archive $folder
```

3. Push the tested commit to main. Wait for the DigitalOcean workflow to deploy the matching server. Verify the public game in fresh private rooms using `./Unreal/Tests/Hosted.ps1 -Archive $folder -Live` for co-op. Add `-AmbushPlayers 2` or `-AmbushPlayers 6` for Ambush.
4. Upload the game and signed manifest to a draft. Set the target to the full main commit ID and use the same version as the project. Prepare the public notes in a file.

```powershell
$commit = git rev-parse HEAD
gh release create "windows-v$version" "$folder/ForestPatrol-Windows.zip" "$folder/ForestPatrol.update" --draft --target $commit --title "Forest Patrol for Windows $version" --notes-file notes.md
gh workflow run windows-release.yml --ref main -f "version=$version"
```

5. **Publish Windows playtest** compiles the public launcher, tests the draft with the public key, checks the live revision, then publishes the release. Check the real download in a separate test directory. Reuse that directory on subsequent releases to exercise an upgrade.

```powershell
./Unreal/Launcher/Release.ps1 CheckPublished -Version $version -Archive ./scratch/published-check
```

For a correction use a higher version. Replacing the archive for the same version is rejected. Keep the latest public GitHub Release dedicated to the Windows launcher channel.
