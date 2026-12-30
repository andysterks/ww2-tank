# Ardennes · Forest Patrol

This Windows 64-bit Unreal Engine 5.9 game has two modes. Play **Ambush** on either side with computer teammates or against friends. In **Forest Patrol**, clear seven enemy positions solo or share a Sherman online or over LAN.

The [Microsoft Store packaging guide](Store/README.md) covers the separate Windows Store build and its update path.

## Play

[Get the launcher](https://github.com/andysterks/ww2-tank/releases/latest/download/ForestPatrol-Launcher.exe), review the [playtest terms](Playtest.txt) and select **Install and play**. Open the launcher every time you play. It checks for a newer signed game package on GitHub, installs a new version when available and keeps a previous build. Updates download the full Windows ZIP. A failed check offers the installed copy. Launching a portable ZIP directly skips updates. Unreal Editor is only needed for development. The launcher and game executables do not have a Windows publisher certificate.

* **Ambush** pits one Sherman against infantry. Pick **Ambush vs computer** to play solo or **Create Ambush** for a private first-person match.
* **Forest Patrol → Play solo** starts on the road facing a Panzer IV. Press **3** for the gun sight. Adjust the second shot for the enemy’s movement. There are seven positions on a loop with a logging road across the middle. Expect a Panzer IV, a Luchs, a Panther, a Tiger, two Panzerschreck teams and an 88 mm PaK 43. Follow the road past disabled vehicles. The brass diamond gives a rough direction to the next engagement or an active mark. The map shows known contacts and wrecks.

The default window is 1600 × 900. **Alt + Enter** switches fullscreen. The renderer uses FXAA and extra samples at lower resolutions. Motion blur is disabled.

## Ambush

**Ambush → Ambush vs computer** puts you in a 3 vs 3 offline match. Choose a defender or a Sherman station. Two computer teammates fill the other jobs. Press **Enter** to skip the briefing. Defenders still have 15 seconds to deploy before the three-minute race. **F5** and **F6** keep your starting role when you retry or get a fresh layout.

| Defender | Equipment and controls |
| --- | --- |
| **1** Anti-tank | One launcher and three rockets. Anyone on your team can recover it with **X**. The remaining ammunition stays with it. |
| **5** Engineer | Three mines. Equip with **3**, crouch and hold left click. Recover a nearby mine with **X**. |
| **6** Scout | MP 40 and binoculars. Press **B** to use the binoculars and click to share a sighting for six seconds. During the race hold **G** for 1.15 seconds to call the squad's single Stuka strike at the original target. Release early to cancel. |

The bomb hits 22 seconds after you start holding **G**. Both teams see the countdown once you confirm. The siren sounds for the last 5.5 seconds. The bomb leaves a crater that slows the Sherman. A direct hit cannot destroy a fresh tank. A close blast scorches the armor and bends the mudguard on the side it hits. A direct hit that destroys the Sherman tears open the hull and turret. Watch the tracks settle into the crater. A hit under one track tips the hull toward that side. A disabled computer crew listens for footsteps, looks for threats and holds back after a repair casualty. The last survivor of a disabled tank tries to finish on foot.

The crew's hull gauge shows remaining HP, the left and right tracks, engine power and turret traverse. It appears at the lower right in the driver and closed cupola views, and the lower left in the other crew views. Defenders cannot see the gauge. The computer crew can react to the side of a hit even after losing the spotter. It checks sight lines through the forest before firing, prioritizes visible anti-tank weapons, and reacts to an audible Stuka without knowing where the bomb will land.

Passing bullets and shells can suppress exposed crew and infantry. Repeated fire blurs peripheral vision and increases aim sway. Solid cover shields you. Computer soldiers also react to near misses.

**Watch the squad.** Otto and Emil look for a position behind a trunk or rock where they can crouch, then lean around the edge to see the road. Under fire they pull back behind cover. The scout can duck out of sight to finish a radio call before running to the next position.

**Carry the launcher.** With a full tube and two spare rounds, you move 10% slower on foot, sprint 15% slower and use 25% more stamina when sprinting. Switching to the rifle keeps the weight. Each round fired lightens your load. Let your breathing settle after a sprint, crouch and briefly hold **Shift** while aiming to steady the sight. Long holds tire your arms. The sight moves with the aim of the shot.

A rocket kicks up leaf litter and a drifting cloud of white smoke. The cloud is thickest in the first three seconds and fades within twelve. A crew that sees it may fire a short burst at the old position. Find fresh cover and press **R** for a six-second reload. Online Ambush players should use matching builds. Earlier clients can still play together in their own rooms.

Choose Engineer to give Otto the Panzerschreck. After firing, he sprints to cover and checks that the hull and turret have lost their line of sight before reloading. Heavy suppression can interrupt him. He looks for a new firing angle while respecting your orders. An AI driver uses the bow .30 when a target is visible in the forward arc. The AI gunner can fire the coaxial .30 while the cannon reloads.

**Ride in the Sherman.** Drive with **WASD** and brake with **Space**. As gunner, aim with **WASD**, hold **Shift** for precision, use **G** to align with a crew mark and click to fire. As commander, **F** requests a shot at your mark. Use **O** to open the hatch and **E** for the roof gun. Both gunner and commander can press **F1** to stop the computer driver and press it again to move.

**Use the woods.** Overlapping leaves can hide you even when there’s a narrow gap between trunks. Get low, stay still and watch for openings. The crew can turn toward a sound without getting a clear shot. When the Sherman passes, your teammates can hear it and head for another ambush. If you die, they can leave an old hold order behind and use the shortcut, mines or a free gun.

**Defend on foot** alongside Otto and Emil against a Sherman that spots exposed infantry, fires back and turns its front armor toward threats. Press **N** to check the route and squad positions. Aim and press **F1** to send a teammate to cover an area. **F2** calls a fallback and **F3** restores the squad's plan.

**On foot** you move at 2.35 m/s standing, 1.46 m/s crouching and 0.64 m/s prone before equipment and aiming penalties. Sprinting with a rifle tops out at 4.25 m/s. Acceleration takes a few steps and jumping carries your momentum. The road has an extra foot of usable space along either edge. The bend is open all the way through and infantry can take the marked forest shortcut.

**In Ambush** two fixed Pak 38s draw from 15 sites, including pairs on the same stretch. The computer crew watches for the guns themselves and stops for a clear shot even at an empty position. The driver varies the route within the road and reacts to a broken track without access to hidden mine positions.

**Play with friends** by choosing **Ambush → Create Ambush**. Press **C** to copy the code. Everyone else chooses **Join crew** and pastes it with **Ctrl + V**. In the online lobby choose **1–3** for the Sherman, **4** for anti-tank, **5** for engineer or **6** for scout. With at least one player per side, select **Start Ambush**. Both sides get 30 seconds to study their own map. Defenders see their spawn points and two randomly placed, fixed Pak 38s. The crew sees the route, with the opposing positions hidden. Defenders then have 15 seconds to take cover, set mines or man a gun. Only then does the three-minute race begin. Press **N** to see the route and your current position.

Each Ambush player has one bandage. If you start bleeding, get to cover within 30 seconds. Hold **5** while still for three seconds to treat yourself or a nearby ally. A downed teammate needs five seconds of help within a 15-second window. Fatal hits end your life. The camera follows your fall until you press **V** to watch a living teammate.

Both sides play in first person with one life each. Every surviving crew member must reach the checkpoint, riding or on foot. Press **Y** once to get out when the tank is stopped or barely moving, even on the roof .50. The driver emerges through the front hatch. Use **O** near the open hatch to close it, or board to close it behind you. The driver and gunner carry pistols and the commander carries a Thompson. If the Sherman blows up, crew still aboard die. Survivors outside can keep going. Use **2**, **3** and **4** to board from beside the tank or change stations. Clearing a fallen crew member takes 5.4 seconds, including the change. Climbing into a vacant seat takes 1.8 seconds. Survivors have 30 seconds to walk around with **WASD** or press **M** for results. This last walk is local and the score stays locked. [Read the full infantry controls and match rules](Design/Ambush.md).

## Final replay

Ambush and Forest Patrol automatically replay the last few seconds at **0.75×** speed. The camera can start beside a shooter, turn to the impact, or follow the last survivor or Sherman across the checkpoint. If a direct Stuka hit ends the round by destroying the tank, the camera swings toward the torn side and holds as the dust clears. **Space** skips the replay. **M** jumps to results. Use **P** or the **Replay** button on the results screen to see the same finish again. In Ambush, the thirty-second local walkaround timer pauses during playback.

When a tank is destroyed, watch the turret hatch kick open. The first flare dies back, then burning ammunition sends a tall jet through the hatch. It peaks about 2.7 seconds after the hit. A torn Sherman also vents fire through the damaged armor. Dark smoke and a smaller engine fire linger after the ammunition burns out. The camera stays with a fresh tank kill for about three seconds before replay, or about six seconds if the turret comes off.

A much louder blast marks a turret breaking free. Watch both the falling turret and the swinging barrel. Either can kill exposed players on either team, including a driver repairing tracks or a commander in an open hatch. A close miss is safe. The steel stops doing damage once it settles. If a turret kills the last survivor, the replay follows it from the knockout to the impact. If it lands on you during the local victory walk, your walk ends and the original result stands.

In a hosted room, everyone needs Windows 0.9.11 or later for lethal turret impacts. A room with an older participant keeps the old rules for the rest of that session. LAN players need matching LAN versions.

Each PC keeps a short history of the match in memory. A replay never changes the score or sends actions to the server. Starting another round or leaving the session clears it. There is no replay file to download.

## Form a co-op crew

The Windows 0.8.0 and 0.9.x releases share a map. The server keeps the original 0.7.1 road available for older groups. Groups on different roads cannot join each other. Online co-op rooms always use the seven-position patrol.

1. Start the launcher on each Windows PC. The first player selects **Forest Patrol → Create online crew**.
2. Choose **Copy room code** or press **C**. Send the eight characters privately. Anyone who knows the code can take an open seat.
3. Each teammate chooses **Join crew**, pastes with **Ctrl + V** and presses **Enter**.
4. Click a seat or press **1**, **2** or **3**. Request a swap by selecting an occupied seat. The other player accepts with **Y** or by selecting the requesting player's seat. **N** declines or cancels.
5. The host picks the crew view. **Station views** gives each player their own optics and lets the commander open the hatch. **Overhead** puts everyone above the shared tank with independent orbits. Click **Start mission**.

The default order is driver, gunner, commander. When the commander is absent the gunner can mark. Only the host can restart or return the crew to the lobby. If the online host leaves, another player takes over. The server expires unattended rooms after ten minutes and closes an empty room immediately. The game uses a secure WebSocket on tanks.sterkowitz.com. No port forwarding is required.

For a **LAN** session, use **Forest Patrol → Host LAN game** and **Copy invite**. **A** cycles local addresses. Teammates on the same network paste the entire invite under **Join crew**. The host computer runs the game on UDP port 7777 and must remain connected.

## Controls

| Input | Action |
| --- | --- |
| W / S | In driving views, drive or reverse. An opposite command brakes before changing gear. |
| A / D | In driving views, steer. A stationary turn creeps around one track. |
| Space / Shift | Brake / slow driving and fine aim |
| 1 / 2 / 3 / 4 | Solo combat views — overhead, driver, gunner, commander |
| V | Cycle available views. Co-op follows the host's camera choice and seat permissions. |
| WASD in the gunner's sight | A and D traverse, W raises the gun, S lowers it. A dedicated overhead gunner can also use WASD. |
| Arrow keys | Traverse and elevate the main gun in overhead or gunner view |
| Mouse | Scan from the cupola or aim the mounted .50. Hold Shift for fine corrections. |
| E with hatch fully open | Mount or dismount the roof gun. Hold left click or F for a burst. |
| Hold right mouse overhead | Orbit and tilt the camera |
| Wheel | Adjust overhead distance or magnification |
| Driver's mouse | Aim the bow .30 within its ball mount. Hold Shift for fine adjustments and press C to center it. The brackets follow the expected hit before shot spread. At the edge of travel the sight shows a limit. The periscope stays fixed. |
| Right mouse | Hold to fire the driver's bow .30 or the gunner's coaxial .30. As commander, toggle binoculars above the hatch. |
| Left Ctrl / middle mouse overhead | Bow / coaxial .30 |
| O | Open or shut the commander's hatch from the commander's station |
| Z | Toggle binoculars above the hatch or cycle the gunner's magnification |
| Left click or F | Fire from overhead or the gunner's seat. Mark from the commander's optics. |
| B | Switch AP and HE |
| J / X | Mark the sighted position / clear the mark |
| G | Lay the gun on the current mark |
| Y | Exit to repair a broken track in solo or regular co-op. Press 2 to board. In Ambush any crew member can get out. |
| T | Hold outside beside the broken track, or repair the engine or turret while stopped inside |
| R | Reload on foot in Ambush. Never restarts a mission. |
| C | Center view and gun |
| N | Toggle the field map. The battle continues. |
| M / Tab | Mute audio / hide instruments |
| Esc | Open the mission menu. Choose Restart in solo or Crew lobby as host. |
| Esc or H | Controls and menu. Pauses solo play. Crew battles continue. |

The gun reloads in 4.8 seconds. Switching to a different round takes at least 2.4 seconds. Tap to make small corrections. Holding the key accelerates from 1.35 to 11.5 degrees per second at 1×. Zooming and holding Shift reduce the rate. The turret dial shows the actual direction relative to the hull. In overhead view, check the impact ring before firing. In the gun sight, use the etched markings. A mark lasts 12 seconds and stays at the position that was sighted, so check for movement before firing.

### Vision and exposure

**2** puts the driver behind a narrow periscope. The two gauges show mph and engine speed in hundreds of rpm. The view stays fixed to the hull. Steer to change your view. **4** lets the commander look around through six fixed vision blocks. A pillar can block a mark. **Tab** hides the instruments and leaves the glass in place.

From the commander's station, press **O** to open the hatch. Once outside, right-click or press **Z** for 4× binoculars and use the wheel to adjust magnification. Press **F** to mark and **O** to take cover. Allow time to duck. Leaving the station starts closing the hatch if you control it. In overhead co-op the commander can still use **O** and **E** for the roof gun. Select **Station views** to see the cupola and use binoculars.

The .50 takes 2.4 seconds to mount and 1.65 seconds to dismount. The commander is exposed during both actions. **O** orders the commander back under armor, including time to leave the gun. There are 100 rounds per belt and two spares. The front post and visible tracers show where to aim. Short arrow taps make small corrections, a longer hold accelerates and Shift gives fine control with the mouse or arrows. The mounted gun has its own sensitivity.

An exposed commander can be killed by a shell, a nearby turret impact, a tank machine gun or an infantry rifle. The crew loses spotting and its current mark until the next mission or restart. In regular co-op a player with no other controls can press **V** to watch the driver or gunner. The rest of the crew can keep fighting.

### Fire and damage

Watch the short tracer from the real muzzle to the impact. Sparks and a scrape indicate a deflection. A penetrating round leaves a blackened hole and venting smoke on the struck part. Turret marks move with the turret. The Sherman takes damage the same way and the crew hears a separate steel impact inside the hull.

The model distinguishes hull and turret facings, plate slope, incoming direction and tread width. AP penetration and damage decrease with distance from the muzzle, with a separate curve for each gun. HE explosions and shaped-charge rockets keep their effect at range. A low shot between the tracks hits the hull. A track hit can immobilise a tank with little hull damage. Side and rear penetrations hit German vehicles harder. A penetrating rear hull hit can damage an engine and a turret hit can interrupt return fire. These are simplified zones with tuned hit points and module effects.

AP needs to strike an infantryman directly. HE fragmentation reaches around shrubs and thin fencing, while solid cover can shield a target. Foliage stops a shell even when the overhead camera hides branches. A direct hit knocks an individual down. Nearby blasts can throw men, limbs, helmets and equipment. Fallen infantry and gun crews stay on the ground until a reset. The remains are visual and do not stop a shot.

A broken track stops the tank in every Windows mode. Wait five seconds after the hit. Press **Y** to get out and hold **T** beside the damaged track for 5 uninterrupted seconds. Regular solo and co-op place the driver beside the damaged track. In Ambush any crew member can do the work. Releasing the tool, moving away or taking a hit interrupts repairs. Press **2** to board as driver. Engine damage limits power and a traverse fault slows the turret. The driver can fix these from inside while stopped by holding **T** for 14 seconds per module. Repairs never restore hull points.

## Local admin build

Run these commands from the Unreal directory. The Development build opens with an **ADMIN BUILD** label and a **Training** menu. Choose First Contact for a single Panzer, Practice range for stationary targets, Ambush practice for a non-firing opponent or Repair practice for a disabled Sherman. [Drill controls](Design/Ambush.md#local-admin-drills) include F7 to cycle roles.

```powershell
.\Build.ps1 Package -Admin
.\Build.ps1 AmbushCheck -Admin
.\Builds\Admin\Windows\ForestPatrol.exe
```

The admin build has no special online permissions. Its training missions stay local. The editor also includes these missions. The public Shipping game has no training menu or interactive training switch. Its unattended offscreen tests still run controlled scenarios. The zip and update signing steps reject Development builds.

## Build and check

Install the Windows version of Unreal Engine 5.9, Visual Studio 2022 Build Tools with MSVC 14.44 for x64 and Windows SDK 10.0.22621.0 or a compatible newer SDK. Set `UE_59_ROOT` to the engine installation folder for a nonstandard location. Run these in PowerShell from this folder.

```powershell
python -m pip install -r Tools/requirements.txt
.\Build.ps1 Test
.\Build.ps1 Editor
.\Build.ps1 Assets
.\Build.ps1 Play
.\Build.ps1 Check
.\Build.ps1 ReplayCheck
.\Build.ps1 Package
.\Build.ps1 Verify
.\Build.ps1 Verify -UHD
.\Build.ps1 BattleCheck
.\Build.ps1 BattleCheck -UHD
.\Build.ps1 CrewCheck
.\Build.ps1 HostedCheck
.\Build.ps1 AmbushCheck
.\Build.ps1 RoleCheck
.\Build.ps1 AmbushPreview
.\Build.ps1 SquadCheck
.\Build.ps1 FigureCheck
.\Build.ps1 StationPreview
.\Build.ps1 Zip
```

* **Test** compiles the simulation and mesh tests with MSVC. The tests cover a complete patrol, impact locations, armor, repairs, rifle and shell exposure, HE cover, AP precision, falls against solid scenery, late joins, vehicle geometry, crew authority, input expiry and network state decoding.
* Run `.\Tests\Run.cmd Balance 1 120 full` for deterministic six-bot Ambush matches on seeds 1 through 120. Use `all` to add three separate tests per layout with an idle engineer, scout or commander. The harness skips map study and keeps the 15-second deployment. Reuse `.\Intermediate\RoadTest\Balance.exe` with the same arguments to get just the CSV. Times are in hundredths of a second. A negative shot time means the team never fired that round. Only result 1 is a Sherman team win. The CSV includes mine strikes, the first broken track tick, wreck distance from the start in metres, both gun positions along the road, guns destroyed, guns destroyed before anyone manned them and time spent braking or pivoting to engage a gun.
* **Editor** builds the Unreal module. **Play** runs the game in a separate editor game window. The world is created at runtime, so the map is empty in the editor viewport before Play.
* **Check** tests the original driving range with controller events in the rendered editor build.
* **Package** creates a Shipping build in `Builds\Phase4\Windows`. Use `-Archive` for a different parent directory and pass the same directory to package checks and **Zip**.
* **ReplayCheck** runs the editor through a rocket hit, a Sherman crossing, a Stuka strike, a survivor finishing on foot, a rifle shot, a final Patrol shot, flying turrets, a last survivor caught under a turret and a post-match impact. It verifies replay selection, playback timing, the live and replayed cook-off, hatch state after a skip, walkaround and results controls, and round resets. Look under `Saved\ReplayCheck` for each report and captured frames. Add `-ReplayFilm` to capture every frame at 30 fps and a separate WAV of the game sound.
* **Turret loss** uses a 1 in 10 roll on a tank destroyed by a penetration or a fatal direct deck strike. The recorded armor marks determine the roll, so a replay keeps its original outcome. Flight runs at 120 Hz against the terrain and crater profile. The server and local simulation test the moving steel against exposed crew and infantry twice per 100 Hz tick. Each client uses the same geometry and clock for playback. For the editor replay checks, add `-ThrowTurret` or `-KeepTurret` to a qualifying shot (such as `-ReplayCase=5`). These fixtures vary a prior scratch on the armor. Add `-FlightVariant=1` for another qualifying history.
* **Verify** checks the packaged range, including driving frame times. **BattleCheck** checks menus, camera controls, hatch risk, infantry casualties, tracer flight, armor damage, victory and defeat. Reports and screenshots are under `Saved\PackageCheck` and `Saved\BattleCheck`. The UHD runs use separate directories with a `4K` suffix.
* **CrewCheck** runs separate packaged game processes on the same PC using loopback only. It checks a declined code, two-person overhead play, three independent stations, shared tank and infantry damage, hatch state, first position cleared, reset and disconnect recovery. It does not validate a particular router or internet connection. Reports and screenshots are under `Saved\CrewCheck`. Run `.\Tests\Crew.ps1 -Archive .\Builds\Phase4 -Group Trio` to check that group alone.
* **HostedCheck** starts the standalone server and three packaged game processes. From the repository root run **npm ci**, **npm run build** and **npm run test:hosted** before this check. The build verifies and caches wasi-sdk 35 for x64 Linux or Windows. Set WASI_SDK_PATH for a local SDK. The public smoke test uses the real service and a fresh private code via **.\Tests\Hosted.ps1 -Archive .\Builds\Phase4 -Live**.
* **AmbushCheck** tests the two public modes and blocked training entry points, then opens private two- and six-client Ambush matches against the standalone server. It checks infantry controls, ordnance, seat changes, shared damage, host migration and lobby recovery. To run a private online check use `./Tests/Hosted.ps1 -Archive ./Builds/Phase4 -Live -AmbushPlayers 2` or replace `2` with `6`.
* **RoleCheck** tests the offline scout and engineer using real inputs, including the MP 40, suppression, spotting, calling off a transmission, the strike, the crater and mine recovery.
* **AmbushPreview** records a 20-second editor demonstration of the infantry controls, seat transition and .50 tracers with game audio. This optional step needs the Python packages listed above.
* **SquadCheck** runs the packaged offline game on both sides. It checks the briefing, infantry orders, AI fire, post-round movement, all three playable Sherman stations, driver commands, marked shots, spectator views and climbing between stations.
* **FigureCheck** stages Otto and the commander in an offline Ambush. It checks the cooked skeletons, changes of posture, the transition from binoculars to the .50, firing, rifle and rocket hits at the hatch, a fall on a crater wall and the placement and cleanup of blood spatter. Compare the stills under `Saved/AmbushFigures/Saved/Screenshots` after changing a rig or pose.
* For editor captures, start `UnrealEditor-Cmd.exe` with the project and `-game -PatrolAmbushCheck=Figures -RenderOffscreen -d3d11 -unattended -nosound -windowed -ResX=1440 -ResY=810 -ForceRes -UseFixedTimeStep -FPS=60`. Add one of `-RocketSequence` for the launcher withdrawal, `-CasualtySequence` for first aid and hatches, or `-InterceptSequence` for the forest shortcut. Use `-FPS=30` for the last one. The editor saves 30 fps PNG sequences under the chosen user directory's `Saved/Screenshots/WindowsEditor`. The intercept test removes the human defender 15.5 seconds into the race and checks that a survivor reaches the return road in time to mine it.
* **StationPreview** captures an 11-second video of a driver climbing to the gunner's seat, moving to the commander's station and leaving the Sherman. It uses the same Python packages as **AmbushPreview**.
* **Zip** creates a portable Windows archive with the quick start and playtest terms. See the [launcher guide](Launcher/README.md) for publishing.
* **Preview** optionally records 29 seconds of scripted gameplay in the renderer, including the game audio mix. Supply a Python environment with `imageio-ffmpeg` using `.\Build.ps1 Preview -Python path\to\python.exe`. The raw frames use about 2–3 GB under `Saved\PatrolFootage2`.

The repository includes the artwork generators and original sound clips. The five steel impact cues and the fire crackle in `Tools/Audio` were created with Sound and edited for in-game layering. **Assets** creates the textures, materials and sounds in `Content/Patrol`. Pass `-Python path\to\python.exe` for an alternate Python environment. A first **Package** or **Play** also runs the generators if needed. The game contains its assets and works offline in solo mode.

For tank fires, `Tools/BakeFire.py` builds the 3D noise lookup texture and the material that uses `Tools/Fire.ush`. The shader integrates fire and smoke up to the nearest opaque surface so trees, hatches and armor can obscure the plume.

## Implementation

The [character meshes and textures](Design/Characters/README.md) are imported from GLB and PNG with the bundled editor Python. The game drives their joints directly from the existing simulation. Stance, aim, weapon selection, recoil, repairs and falls all use local or replicated match state. The alternate camera in FigureCheck is available only in the offline test.

The simulation uses metres, radians and a fixed 10 ms step. `Simulation/Field` defines the terrain and scenery collision. `Sherman` handles suspension, tracks, turret and live rounds. `Battle` and `EnemyAI` implement the encounters. These are gameplay approximations. The Sherman has a road patrol cap of 6 m/s and a damped hull over twelve wheel probes. Armor values describe simplified zones. Damage, movement and reloads are tuned for play.

`Crew` assigns seats and combines their controls on the server. `Snapshot` encodes a bounded state for each client. `PatrolNetwork` and `PatrolSession` use Unreal listen-server travel, controller RPCs, reliable mission and scenery changes, and interpolated motion for LAN play. Online crews use PatrolHosted and a versioned binary protocol. The same C++ simulation runs inside an isolated WebAssembly worker in the Node server. Every client sends control input. The server advances the shared scene, resolves fire and broadcasts authoritative snapshots and events. Clients build the same seeded forest locally. `Art`, `PatrolScene`, `PatrolOpposition`, `PatrolAudio` and the HUD handle presentation.

The [U.S. Army M4A3 manual](https://www.theshermantank.com/wp-content/uploads/2015/12/TM9-752-TANK-MEDIUM-M4A3-44.pdf#page=63) informed the driver's periscope design. Its forward view is fixed in this game. The commander uses a [late Sherman all-around cupola](https://www.theshermantank.com/tag/all-around-cupola/) with [six vision blocks](https://ciar.org/ttk/mbt/afv_weapons_profile_pack/afv_weapons_profile_29__m4_medium_sherman.pdf#page=11). The aperture sizes, camera heights, magnification and exposure timing are approximations for play. The [community tank guide](https://docs.google.com/document/d/e/2PACX-1vTRPcgmWKL4FP4cU8pPE4Z9yzcPFTjtpY7zCn56OAlNkzKA8DWcVM5IQJdSgeCdDKs8-vqbS8PSxDAz/pub) informed the distinction between a mobility hit and a penetrating hit. The simulation has its own armor and damage calculations.
