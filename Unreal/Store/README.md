# Windows Store build

This pipeline packages the same Unreal game as the standalone release. The Store launches the x64 shipping executable directly and handles updates. The GitHub launcher, bootstrap executable, developer tools and build manifests stay out of the Store package.

## Prepare a PC package

Use Windows, the [Microsoft GDK packaging tools](https://learn.microsoft.com/en-us/gaming/gdk/docs/features/common/packaging/deployment/makepkg) and the tested release folder containing `ForestPatrol-Windows.zip` and `ForestPatrol.update`. Run the examples in PowerShell from the repository root.

1. Copy the values from **Partner Center → Game setup** into a local `PackageIdentity.json` file outside source control. Use a JSON object with string keys `Name`, `Publisher`, `DisplayName`, `PublisherDisplayName`, `StoreId`, `TitleId` and `MSAAppId`. Use the package identity name for `Name`, the full publisher CN for `Publisher` and the eight hexadecimal digits for `TitleId`.
2. Point `$MakePkg` at the Microsoft-signed `makepkg.exe`, `$Archive` at the release folder and `$IdentityFile` at the local JSON.
3. Keep the game's existing local encryption key safe across releases. By default the script uses `%LOCALAPPDATA%\ForestPatrol\Publishing\Store.lekb`. Only a new product without a key needs `& $MakePkg genkey /ekb $KeyFile`. Keep the private LEKB and backups outside the repository and submission directory.

```powershell
$inputs = @{ Archive = $Archive; MakePkg = $MakePkg; IdentityFile = $IdentityFile }
& .\Unreal\Store\Package.ps1 -Task Validate @inputs
& .\Unreal\Store\Package.ps1 -Task Pack @inputs
```

Each run gets a unique folder under `Unreal\Builds\Store`. Review the release verification, validator report, package hash and staged executable. Check the Start icons, splash and `Listing` art against the current launcher. Confirm a clean install, offline gameplay and an online room on a Windows test PC before distribution.

The package declares the Visual C++ runtime through Microsoft's [VC14 dependency](https://learn.microsoft.com/en-us/gaming/gdk/docs/reference/system/microsoftgameconfig/elements/microsoftgameconfig-element-knowndependency). Both commands check the submission validator XML because packaging can succeed with certification failures. A zero failure count does not guarantee that Smart App Control will trust an unsigned game executable.

## Upload to the draft

Set `$Submission` to the exact `Submission` directory printed by the successful Pack run. Check the Store ID, version, branch and contents first. The directory holds the MSIXVC, the generated EKB and the validator log. Keep the original LEKB private.

```powershell
& $MakePkg upload /pd $Submission /branch main
```

Use the account that owns the product. Confirm successful processing in Partner Center before moving on. A processed upload is still a draft. Review the [Store submission steps](https://learn.microsoft.com/en-us/windows/apps/publish/whats-new-game-publishing), including properties, content rating, listing, price and certification. Verify the installed Store version separately from the standalone update tests. A signed update manifest only verifies the standalone game download and provides no Windows publisher certificate.
