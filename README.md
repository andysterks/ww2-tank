# Ardennes · Forest Patrol

## Windows playtest

[Windows download and setup](https://tanks.sterkowitz.com/download) · [Direct launcher download](https://github.com/andysterks/ww2-tank/releases/latest/download/ForestPatrol-Launcher.exe) · [Playtest terms](Unreal/Playtest.txt) · [Controls and build instructions](Unreal/README.md)

Forest Patrol is a Windows PC game set in the Belgian Ardennes in December 1944. Open **ForestPatrol-Launcher.exe**, select **Install and play**, then use the desktop shortcut for updates. The launcher and game executables have no Windows publisher signature. If Smart App Control blocks the installer, leave protection on.

| Mode | Solo | With friends |
| --- | --- | --- |
| **Ambush** | Select **Ambush vs computer**. Crew a Sherman or defend the road on foot with two computer teammates. | Select **Create Ambush**. Two to six people play in first person, with one life each and three minutes to reach or defend the checkpoint. |
| **Forest Patrol** | Select **Play solo**. Drive, spot and fire as you clear seven enemy positions. | Select **Create online crew** or **Host LAN game**. Up to three people share the Sherman in station or overhead views. |

Press **C** in an online lobby to copy the private code. Friends choose **Join crew** on the home screen, paste with **Ctrl + V** and press **Enter**. Use the same Windows release for everyone.

Both modes replay the final moments at 75% speed. Press **Space** to skip, **M** for results, or **P** to watch again from the results screen.

[Ambush tactics and controls](Unreal/Design/Ambush.md) · [Quick start](Unreal/QuickStart.txt) · [Privacy](https://tanks.sterkowitz.com/privacy) · [Report a problem](https://github.com/andysterks/ww2-tank/issues)

## Development

The [Unreal project](Unreal/README.md) uses UE 5.9 and C++. Build the public game with `Unreal\Build.ps1 Package`. For local testing, `Unreal\Build.ps1 Package -Admin` produces a separate Development executable with a Training menu. Training is unavailable in public rooms and updater builds.

The [desktop service](deploy/README.md) serves the Windows download page and runs private matches using the same C++ simulation. Run these commands from the repository root with Node 24 on Windows or Linux.

```sh
npm ci
npm test
npm run build
npm run test:hosted
npm run test:release
npm start
```

The local page is at [127.0.0.1:3200](http://127.0.0.1:3200). For production, the GitHub Actions workflows deploy the desktop service and [publish signed Windows updates](Unreal/Launcher/README.md). The previous browser project is archived in [windows-v0.8.0](https://github.com/andysterks/ww2-tank/tree/windows-v0.8.0).
