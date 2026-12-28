# Character art

The two authored GLB files are the editable mesh sources for the infantryman and Sherman crewman. Otto and the commander are the reference characters. The other members of each side use their respective uniform and face in this build. Equipment, posture and the job in progress distinguish their roles.

## Working on the figures

Run `./Build.ps1 Assets` from the Unreal directory to recreate the local Unreal assets. Normal builds import the characters if any file is absent or a source has changed. The generated assets are under `Content/Patrol/Characters`. Keep those packages out of source control because Unreal also stores machine-specific import data.

The GLB files contain the bind pose, texture coordinates, linear vertex colours, material slots and skeleton. The four PNGs supply face colour, cloth weave and leather grain. The metal surfaces also use the tank's patina map. `Tools/BakeCharacters.py` sets the materials and builds four levels of detail. Keep the material slot names beginning with `FP_` when editing the files.

Both skeletons use a single parent named `Base`. The animation code writes parent-relative transforms for all other bones. Coordinates in the pose solver are metres with X forward, Y right and Z up. `PatrolFigures.cpp` converts to Unreal centimetres. The crewman has separate finger joints and a neck joint. Otto's launcher is a separate weighted part on the `Weapon` bone. The other weapons use the game's existing equipment models.

The presentation has no collision, gameplay logic or network messages. Run `Build.ps1 Test` for the portable joint, sight and grip checks. After packaging, run `Build.ps1 FigureCheck` for close views and `Build.ps1 SquadCheck` for play and spectator views.

## Sources

Both faces are fictional. The face and eye bases use the [MakeHuman community asset data](https://github.com/makehumancommunity/makehuman/tree/a8bc2d54ff0ac92e78ff71431b1023eda42bf482/makehuman/data). Head textures were adapted from [Skins 02](https://static.makehumancommunity.org/assets/assetpacks/skins02.html) by toigo (Otto) and jartur69 (commander). These inputs were released under [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/). Only the adapted head maps are included. The uniforms, equipment, rigs and animation were made for Forest Patrol.
