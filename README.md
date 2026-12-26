# Ardennes · Forest Patrol

[Play Forest Patrol](https://tanks.sterkowitz.com/) · [Open private co-op](https://tanks.sterkowitz.com/#coop)

## Play together

1. Open **Co-op** on the battlefield. Choose a call sign if you want one and tap **Create room**.
2. Share the invite link, show a friend the QR code or give them the six-character room code. Friends can use a phone, tablet or computer on a different network.
3. Each player chooses a Stuart, Sherman or Jumbo. The host chooses the season and enemy tactics. Tap **Start patrol** once two to four players have joined. Move or fire to start the action.

Each tank has its own controls, ammunition, sightline and repairs. Your platoon shares spotted targets and the mission score. The colored nameplates and map arrows identify friendly tanks. Friendly fire is off. Each additional player brings two more enemies. If you lose your tank, watch a surviving teammate until reinforcements arrive on the southern road in 12 seconds. Losing the entire platoon at once ends the mission.

Opening the map or platoon menu stops your controls while the battle continues. Use **Leave patrol** to return to solo. The host can bring everyone back to the lobby after a win or defeat. A dropped connection reserves the seat for 45 seconds. Reopen the same tab or reload it to rejoin. Host duties pass to a connected teammate. New players can join between battles.

Rooms are private by invitation. Share the link only with your crew. Battles live in server memory and end on a deployment or server restart. Rooms expire after 15 minutes of inactivity or an hour per mission.

## Play offline

After cloning the repository, run `npm ci` and `npm run build` with Node.js 24. Open the generated `dist/index.html` in a desktop browser with WebGL 2. The built file contains the game, fonts, terrain, and sound effects. It works offline and can be copied on its own. The root `index.html` is the development entry point.

The patrol opens with a wide, angled view of an M4A3 Sherman. Press **V** or tap the tank name to choose another tank. The first enemy waits until you drive, turn the hull, or fire. Clear all eight enemy positions to win. Look for a side road near the first crossroads if you want to flank the heavier tanks.

## Play on a phone

For online play, use the hosted link above or scan a lobby invite with the phone camera. To try a local **solo** build, connect your phone and PC to the same trusted home network. On Windows, double-click **Play on phone.cmd** in this project and scan the QR code with the phone camera. Choose Chrome. On other systems run `node tools/phone.mjs` from the project directory. The launcher requires Node and the installed project dependencies.

The launcher serves only the built game on a private network address with a new link each time. It stops after 15 minutes or when you close the window. A loaded game continues locally. To reload later, run the launcher again. If the phone cannot connect, check that both devices are on the same network and that guest network isolation or a firewall isn't blocking local connections.

## Patrol settings

Open **Pause** to change any of these during play. Settings persist when your browser permits local storage on the current site. A fresh phone launcher link can use a different port, which gives the game fresh browser storage.

- **Tactical** is the default. Tanks look for clear firing lanes, maneuver between shots and remember your last visible position. **Relaxed** gives you more reaction time and slower enemy reloads.
- Choose **Autumn** for green and amber woods, fog, sunbeams and muddy roads. **Winter** adds snow, colder light and slower off-road travel.
- **Smooth** starts on touch devices. **Detailed** increases resolution limits, shadow quality, foliage detail and atmospheric effects.

## Controls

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

Choosing a tank restarts the mission. The camera has no first-person mode. The touch layout supports both orientations. Landscape gives a wider view of the roads. For phone testing, serve the file over HTTP or HTTPS from a trusted host. This project produces a web build, with no native iOS or Android package.

## How the battle works

- Red markers identify spotted contacts. The dashed circle shows your maximum spotting range, normally 36 m. Hills, thick foliage, smoke and staying still can hide units. Firing briefly gives away a position. Hollow diamonds mark the last sighting for seven seconds. Gold diamonds show reported patrol areas, so a moving tank can be somewhere else.
- The countdown above an enemy warns that it is about to fire. Directional countdowns warn of threats beyond the screen. Tanks can flank, retreat after damage, look for a new firing lane and abandon disabled vehicles. A Tiger can join the fighting from the northern village. It counts toward the original eight.
- Trees and bushes stop shells even if the camera hides the canopy. Crush bushes, drive through small trees at speed, or blast a path. Larger tanks can topple thicker trees. Hills, snow, mud, craters and the ford slow you down. The bridge keeps the tracks dry.
- AP works best against armor. Aim high for the turret or low for the hull. AP can glance off a sloped plate, leave a scar or ignite stowed rounds. HE bursts on contact or at your aim point and can damage clustered infantry, break walls, knock down trees and collapse farmhouses. Wrecks and surviving walls still block movement and shots.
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
npm start
```

`npm start` serves the built game and the WebSocket endpoint at [127.0.0.1:3200](http://127.0.0.1:3200/). Open two separate browser tabs to test co-op. For live client changes, run `npm run dev` in a second terminal. Vite proxies the WebSocket to the running server. Rebuild and restart the server after simulation or server changes.

The browser checks use a local Chrome installation through Playwright Core. Set `BROWSER_CHANNEL=msedge` for Edge. Pass `-- --capture` to save screenshots in `scratch/`. Run `npm run build` after edits to refresh the standalone file. The build embeds third-party license notices.

- [server/rooms.ts](server/rooms.ts) runs each battle using client controls and sends updates to all crew members. [src/replica.ts](src/replica.ts) smooths movement in each browser. [The deployment guide](deploy/README.md) covers GitHub Actions and release checks.

- [src/data.ts](src/data.ts) holds vehicle values, roads, and spawn positions. [src/sim.ts](src/sim.ts) handles movement, armor and projectiles. [src/infantry.ts](src/infantry.ts) handles squad decisions and individual hits. [src/repairs.ts](src/repairs.ts) defines repair times and limits. [src/tactics.ts](src/tactics.ts) scores tank maneuvers and [src/visibility.ts](src/visibility.ts) checks spotting.
- [src/world.ts](src/world.ts) places collision objects deterministically. [src/forest.ts](src/forest.ts) and [src/vehicles.ts](src/vehicles.ts) construct original geometry. [src/render.ts](src/render.ts) handles the camera and instancing. Terrain, atmosphere and moving parts are in [ground.ts](src/ground.ts), [weather.ts](src/weather.ts), [fleet.ts](src/fleet.ts) and [motion.ts](src/motion.ts).
- [tests/patrol.mjs](tests/patrol.mjs) drives each tank around the roads with touch routing, aiming, and firing inputs. [tests/upgrades.test.mjs](tests/upgrades.test.mjs) also covers cadence, terrain, visibility, damage, movement and winter battles. [tests/browser.mjs](tests/browser.mjs) exercises the packaged game offline.
- Terrain and audio assets are already built. The optional Python tools use NumPy and Pillow to bake the terrain and NumPy to trim, downmix, and crossfade the original Sound plugin effects and speech. [tools/bank.py](tools/bank.py) rebuilds the 21-clip bank and cue offsets from the recordings and [tools/sound.py](tools/sound.py) builds the original cannon and impact clips. Run them from the repository root. Keep the terrain road functions in sync with the simulation when changing the map.
