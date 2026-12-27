# Ardennes · Forest Patrol

## Windows playtest

[Windows download and setup](https://tanks.sterkowitz.com/download) · [Direct launcher download](https://github.com/andysterks/ww2-tank/releases/latest/download/ForestPatrol-Launcher.exe) · [Playtest terms](Unreal/Playtest.txt) · [Controls and build instructions](Unreal/README.md)

Open **ForestPatrol-Launcher.exe** on a 64-bit Windows PC. Use this launcher each time you play to get game updates. For online co-op, select **Create online crew**, copy the private code with **C** and have your teammates enter it under **Join crew**. Two or three people share a Sherman. Choose individual stations or overhead cameras before starting. Players need the same Windows version. The browser edition uses separate rooms.

**Ambush** pits 1–3 Sherman crew against 1–3 infantry. Choose **Create Ambush** and share a private code the same way. Everyone plays in first person and has one life to reach or defend the checkpoint in three minutes. Choose **Solo mission → Ambush vs computer** to defend with Otto and Emil or crew the Sherman as driver, gunner or commander. Two computer teammates fill the other positions. **Ambush practice** offers quieter infantry and tank drills. See [Ambush controls and rules](Unreal/Design/Ambush.md).

## Browser game

[Play Forest Patrol](https://tanks.sterkowitz.com/) · [Crew a Sherman](https://tanks.sterkowitz.com/#crew) · [Form a platoon](https://tanks.sterkowitz.com/#coop)

### Play together in the browser

Open **Co-op**, choose **Crew Mode** or **Platoon**, enter a call sign and create a room. Share its invite link, QR code or six-character code with friends. Phones, tablets and computers can play together on different networks. The host chooses the season and enemy tactics. Move or fire to start the action.

### Crew Mode

Two or three people operate one M4A3 Sherman. The host selects **First person** or **Overhead** under **Team view** before starting the patrol. Each player has a separate camera in the selected perspective. The crew shares the hull, turret, reload, damage and one life against eight enemy positions. Try **Relaxed** while learning to coordinate. For voice, use your usual group call.

| Station | First person | Overhead |
| --- | --- | --- |
| Driver | W/S or push the stick up/down to drive. A/D or push sideways to steer. Drag or use Q/E to glance through the port. | Use the regular driving controls, including tap-to-drive. |
| Gunner | Drag or use arrows to traverse and elevate. Hold Shift for fine adjustments. Click, press Space or tap **Fire** to shoot through the sight. | Aim and click, tap a target or hold Space for aim assist. |
| Commander | Scan independently by dragging or using arrows. Click, tap **Mark** or press F to mark the center of the binoculars. | Orbit and click or tap an enemy or a point on the ground. |

- **First person** uses a driver's port, a 1×/2×/4× sight and a 1×/3×/6× commander view. Use **Z**, the wheel, right click or the magnification button. **C** recenters the view or returns the gun to the front. The map shows reported positions and crew marks. The crew must find live contacts through the optics.
- **Gold marks** stay at the reported location for 12 seconds. Press **X** to clear one. The gunner can spot if the commander is absent. **G** or **To mark** turns the gun toward the mark. Check for movement and cover before firing. Turning the hull carries the gun with it. In first person a shot leaves along the actual bore even during traverse. Use **1** for AP against armor and **2** for HE against infantry.
- **Switch seats** by tapping the station name or pressing **V**. An open station is available immediately. The other player must agree to a swap. **3**, **4** and **5** select a free driver, gunner or commander seat. **Start practice** lets one person try all three in an online room.
- The crew menu stops your controls while teammates continue playing. The host can end the current patrol with **Return crew to lobby** to change views or invite someone. This restarts the mission.

### Platoon

Each of two to four players chooses a Stuart, Sherman or Jumbo and drives it from overhead. The host taps **Start patrol** once everyone is ready.

Each tank has its own controls, ammunition, sightline and repairs. Your platoon shares spotted targets and the mission score. The colored nameplates and map arrows identify friendly tanks. Friendly fire is off. Each additional player brings two more enemies. If you lose your tank, watch a surviving teammate until reinforcements arrive on the southern road in 12 seconds. Losing the entire platoon at once ends the mission.

### Rejoining

Opening the map or a team menu stops your controls while the battle continues. Use **Leave patrol** to return to solo. The host can bring everyone back to the lobby after a win or defeat. A dropped connection during a match reserves the seat for 45 seconds. Reopen the same tab or reload it to rejoin. Host duties pass to a connected teammate. New players can join between battles.

Rooms are private by invitation. Share the link only with your crew. Battles live in server memory and end on a deployment or server restart. Rooms expire after 15 minutes of inactivity or an hour per mission.

## Play offline

After cloning the repository, run `npm ci` and `npm run build` with Node.js 24. Open the generated `dist/index.html` in a desktop browser with WebGL 2. The built file contains the game, fonts, terrain, and sound effects. It works offline and can be copied on its own. The root `index.html` is the development entry point.

The patrol opens with a wide, angled view of an M4A3 Sherman. Press **V** or tap the tank name to choose another tank. The first enemy waits until you drive, turn the hull, or fire. Clear all eight enemy positions to win. Look for a side road near the first crossroads if you want to flank the heavier tanks.

## Play on a phone

For online play, use the hosted link above or scan a lobby invite with the phone camera. To try a local **solo** build, connect your phone and PC to the same trusted home network. On Windows, double-click **Play on phone.cmd** in this project and scan the QR code with the phone camera. Choose Chrome. On other systems run `node tools/phone.mjs` from the project directory. The launcher requires Node and the installed project dependencies.

The launcher serves only the built game on a private network address with a new link each time. It stops after 15 minutes or when you close the window. A loaded game continues locally. To reload later, run the launcher again. If the phone cannot connect, check that both devices are on the same network and that guest network isolation or a firewall isn't blocking local connections.

## Patrol settings

Open **Pause** to change settings in solo play. In co-op the host sets the season and enemies in the lobby. Each player can change graphics in their own menu. Solo settings persist when your browser permits local storage on the current site. A fresh phone launcher link can use a different port, which gives the game fresh browser storage.

- **Tactical** is the default. Tanks look for clear firing lanes, maneuver between shots and remember your last visible position. **Relaxed** gives you more reaction time and slower enemy reloads.
- Choose **Autumn** for green and amber woods, fog, sunbeams and muddy roads. **Winter** adds snow, colder light and slower off-road travel.
- **Smooth** starts on touch devices. **Detailed** increases resolution limits, shadow quality, foliage detail and atmospheric effects.

## Solo and platoon controls

| Action | Keyboard and mouse | Touch |
| --- | --- | --- |
| Drive and turn | W/S and A/D or arrows | Tap a destination or push the stick in the desired screen direction |
| Stop | Release drive keys | Release the stick, press Stop or tap your tank |
| Aim and fire | Move mouse, left click, hold to repeat | Tap an enemy, including during reload to queue a shot. Hold on terrain for half a second and release to shoot there |
| Aim assist and fire | Hold Space | Hold the crosshair button |
| Switch ammunition | 1 for AP, 2 for HE | Tap a shell |
| Orbit and tilt | Right drag, Q/E also orbit | Drag on the battlefield |
| Zoom | Wheel or +/− | Pinch |
| Reset view | C | |
| Tactical map | M | Tap the minimap |
| Garage | V | Tap the tank name |
| Help, sound, pause | H, B, Esc | Top right buttons |

Choosing a different tank in solo play restarts the mission. Solo and platoon play use the angled overhead camera. The touch layout supports both orientations. Landscape gives a wider view of the roads. For phone testing, serve the file over HTTP or HTTPS from a trusted host. This project produces a web build, with no native iOS or Android package.

### Driving a tank

Accelerate before entering a straight road and ease off before turns. Braking one track scrubs speed. Turning at speed takes more space, reverse uses a lower gear, and the tank brakes to a stop before changing direction. Mud, steep ground and snow reduce grip. Keyboard, stick and automatic steering share this movement model.

| Tank | Dry patrol speed | Reverse |
| --- | ---: | ---: |
| M5A1 Stuart | 28 km/h | 9 km/h |
| M4A3 Sherman | 22 km/h | 6 km/h |
| M4A3E2 Jumbo | 17 km/h | 5 km/h |

These are game speeds for the compact forest map. The Sherman takes about four seconds to reach patrol speed and needs roughly five meters to stop from there on level, firm ground. The game assists slow pivots in tight spaces. The shared Sherman's powered turret takes 15 seconds for a full rotation under normal conditions, based on the [M4A3(75)W specification](https://www.theshermantank.com/wp-content/uploads/M4A3-75w-spec-sheet.pdf).

## How the battle works

- In overhead view red markers identify spotted contacts. The dashed circle shows your maximum spotting range, normally 36 m. Hills, thick foliage, smoke and staying still can hide units. Firing briefly gives away a position. Hollow diamonds mark the last sighting for seven seconds. Gold diamonds show reported patrol areas, so a moving tank can be somewhere else.
- Overhead countdowns above enemies and at the edges of the screen warn of incoming fire. Tanks can flank, retreat after damage, look for a new firing lane and abandon disabled vehicles. A Tiger can join the fighting from the northern village. It counts toward the original eight.
- Trees and bushes stop shells even if the camera hides the canopy. Crush bushes, drive through small trees at speed, or blast a path. Larger tanks can topple thicker trees. Hills, snow, mud, craters and the ford slow you down. The bridge keeps the tracks dry.
- AP works best against armor. Aim high for the turret or low for the hull. AP can glance off a sloped plate, leave a scar or ignite stowed rounds. In overhead view HE bursts on contact or at your aim point. In first person aim for a surface, such as the ground at a rocket team's feet. HE can damage clustered infantry, break walls, knock down trees and collapse farmhouses. Wrecks and surviving walls still block movement and shots.
- An 88 mm anti-tank gun can destroy a Stuart with one hit. Try taking the western road after the bridge and waiting for the gun to reload before moving into the next clearing.
- Tracks and craters remain until a restart. Engine sound, track clatter, turret motors, reloads, ricochets, gun echoes, distant artillery and crew calls start after interaction. Press **B** or tap the speaker to mute.

### Rocket teams

Watch the tree line after a rocket flies. Two-soldier teams move while reloading, duck behind cover and come out at a different angle. They can shelter behind trees, bushes, stone walls, wrecks, farmhouses, ruins and in craters. Green, regular and veteran teams differ in accuracy, reaction time and how long they stay pinned. In Tactical, nearby teams share last sightings and take turns engaging the same tank. Each team still needs its own line of sight to fire.

- **HE** can knock out a team behind cover even if you cannot see the soldiers. Aim at a wall or bush near their last position. A close blast can take both soldiers out. A near miss can interrupt an incoming rocket, force the team to duck and briefly reveal them. Watch for **Suppressed**. On touch, a queued HE shot lands at the last sighting if the team disappears during your reload.
- **AP** must hit a soldier directly. Aim at the figure with the pointer or tap the figure itself. AP can pass through the gap and hit something farther downrange. A single AP hit takes out one soldier and the survivor can still fire. The team counts as one hostile once both are out.

### Field repairs

Stop for **20 seconds** without firing or taking damage. Your crew then restores **1 HP per second** up to **75%** hull strength. Driving, turning the hull, firing or taking damage restarts the wait. You can still turn the turret. Enemy hull damage is permanent.

The wrench shows repair progress. A thrown track stops the tank for 7 seconds. A jammed gun takes 9 seconds to clear, a damaged turret ring takes 10, optics take 12 and the engine takes 15. These repairs continue automatically, including during combat. Crews put out fires in 3.5 seconds.

### Reloads

| US tank | Seconds | German unit | Seconds in Tactical |
| --- | ---: | --- | ---: |
| M5A1 Stuart | 2.6 | Panzer II Luchs | 2.65 |
| M4A3 Sherman | 3.8 | Panzer IV H | 4.0 |
| Sherman Jumbo | 4.1 | Panther G | 4.3 |
| | | Tiger I | 5.2 |
| | | PaK 43 | 5.6 |
| | | Panzerschreck team | 5.4 |

The aiming warning overlaps the enemy's reload. A lost target, obstructed shot or damaged gun can delay the next round. Ammunition is unlimited.

## Armor and historical references

These are representative upper hull and turret plates, rounded to whole millimeters, in front / side / rear order. The Jumbo fills the heavy gameplay role. It was an up-armored Sherman assault tank.

| Tank | Upper hull | Turret | Source |
| --- | --- | --- | --- |
| M5A1 Stuart | 29 / 29 / 25 | 44 / 32 / 32 | [Stuart data sheets, late M5A1](https://www.stardestroyer.net/Armour/EBooks/StuartDataSheets.pdf#page=19) |
| M4A3 Sherman | 64 / 38 / 38 | 76 / 51 / 51 | [M4A3(75)W specification](https://www.theshermantank.com/wp-content/uploads/M4A3-75w-spec-sheet.pdf) |
| M4A3E2 Jumbo | 102 / 76 / 38 | 152 / 152 / 152 | [M4A3E2(75)W specification](https://www.theshermantank.com/wp-content/uploads/M4A3e2-Jumbo-spec-sheet.pdf) |

The German lineup includes the [Panzer II Luchs](https://stephentaylorhistorian.com/wp-content/uploads/2020/02/catalogofenemyordnancemateriel.pdf#page=16), [Panzer IV H](https://www.historyofwar.org/articles/weapons_panzer_IV_ausf_H.html), [Panther G](https://www.historyofwar.org/articles/weapons_panther_ausf_G.html), and [Tiger I](https://porschecarshistory.com/wp-content/old/biblio/45/Germany%27s%20Tiger%20Tanks%20D.W.%20to%20Tiger%20I%2C%20Design%2C%20Production%20%26%20Modifications%2C%20Thomas%20L.%20Jentz%2C%20Hilary%20L.%20Doyle.pdf#page=95). Support units are two [Panzerschreck](https://www.si.edu/object/nasm_A19740654000) teams and two [8.8 cm PaK 43](https://www.defensemedianetwork.com/stories/german-88mm-artillery-pak-43/) guns.

The map is a fictional 1944 patrol in the Belgian Ardennes. The simulation chooses the facing on the hull or turret, then adjusts nominal armor for plate slope and shot angle. It uses simplified footprints, compressed distances, tunable penetration, health, and forgiving glancing damage. Component effects depend on the hit zone and a damage roll. Reloads, blast ranges, vision, repair times and crew behavior are tuned for play. Armor math omits detailed mantlets and lower plate variations.

## Development

Built with TypeScript, Three.js and Vite. Use Node.js 24 and npm.

```sh
npm ci
npm test
npm run build
npm run test:browser
npm run test:infantry
npm run test:coop
npm run test:crew
npm start
```

`npm start` serves the built game and the WebSocket endpoint at [127.0.0.1:3200](http://127.0.0.1:3200/). Open two separate browser tabs to test co-op. For live client changes, run `npm run dev` in a second terminal. Vite proxies the WebSocket to the running server. Rebuild and restart the server after simulation or server changes.

The browser checks use a local Chrome installation through Playwright Core. Set `BROWSER_CHANNEL=msedge` for Edge. Pass `-- --capture` to save screenshots in `scratch/`. Run `npm run build` after edits to refresh the standalone file. The build embeds third-party license notices.

- [server/rooms.ts](server/rooms.ts) runs each battle using client controls and sends updates to all crew members. [src/replica.ts](src/replica.ts) smooths movement in each browser. [The deployment guide](deploy/README.md) covers GitHub Actions and release checks.
- [src/crew.ts](src/crew.ts) handles sight lines, shell impacts and marks. [src/optics.ts](src/optics.ts) and [src/instruments.ts](src/instruments.ts) handle the first-person cameras and station displays. [tests/crew-browser.mjs](tests/crew-browser.mjs) connects three separate browsers and exercises both perspectives.
- [src/data.ts](src/data.ts) holds vehicle values, roads, and spawn positions. [src/sim.ts](src/sim.ts) handles movement, armor and projectiles. [src/infantry.ts](src/infantry.ts) handles squad decisions and individual hits. [src/repairs.ts](src/repairs.ts) defines repair times and limits. [src/tactics.ts](src/tactics.ts) scores tank maneuvers and [src/visibility.ts](src/visibility.ts) checks spotting.
- [src/world.ts](src/world.ts) places collision objects deterministically. [src/forest.ts](src/forest.ts) and [src/vehicles.ts](src/vehicles.ts) construct original geometry. [src/render.ts](src/render.ts) handles the camera and instancing. Terrain, atmosphere and moving parts are in [ground.ts](src/ground.ts), [weather.ts](src/weather.ts), [fleet.ts](src/fleet.ts) and [motion.ts](src/motion.ts).
- [tests/patrol.mjs](tests/patrol.mjs) drives each tank around the roads with touch routing, aiming, and firing inputs. [tests/upgrades.test.mjs](tests/upgrades.test.mjs) also covers cadence, terrain, visibility, damage, movement and winter battles. [tests/browser.mjs](tests/browser.mjs) exercises the packaged game offline.
- Terrain and audio assets are already built. The optional Python tools use NumPy and Pillow to bake the terrain and NumPy to trim, downmix, and crossfade the original Sound plugin effects and speech. [tools/bank.py](tools/bank.py) rebuilds the 21-clip bank and cue offsets from the recordings and [tools/sound.py](tools/sound.py) builds the original cannon and impact clips. Run them from the repository root. Keep the terrain road functions in sync with the simulation when changing the map.
