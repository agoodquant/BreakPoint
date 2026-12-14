# Court One · Blender to Unity

Open `Art/Court-One.blend` in Blender 4.5 LTS. The model has a packed 2048 × 2048 diffuse map, a preview pose, studio lights and a camera. F12 renders the studio portrait. The studio lights are independent of the HDRP stadium lighting.

The near player uses the current 17-joint pose library. The fingers are modelled in a fixed grip. The scalp, kit and accessories follow the existing bones. The game adds a blink shape around the authored eye coordinates. Update BuildBlink if you move the sockets. The far player uses the same joint rig with a lightweight skin in red.

## Edit and export

Save a copy before changing the authoring file. Keep the armature names, rest pose and scene units. Edit the meshes in rest position. Weight each vertex to one or two joints. The exporter evaluates subdivision, takes the two strongest influences, normalizes them, splits UV seams and preserves smooth normals. It reads Principled base color and roughness, plus packed textures labelled diffuse or NRM. The first UV layer is used. The custom runtime mesh format is specific to this game.

From the repository root, with Blender on PATH, run

```powershell
blender -b Art/Court-One.blend --python-exit-code 1 -P tools/blender/export.py
```

This refreshes `Unity/Assets/StreamingAssets/CourtOne/player.bpa`. Start play in Unity or build Windows as described in the README. For an existing Court One Windows build, replace the same file under `BreakPoint_Data/StreamingAssets/CourtOne` while the game is closed. Check the player log for COURT_ONE. The old Professional.bytes renderer remains available if the file is absent.

## Recreate the original project

Only use these steps to **regenerate** the source project. This overwrites the editable file. The required MakeHuman inputs are listed in [rig-source.md](../rig-source.md). Extract the [CC0 natural male skins pack](https://static.makehumancommunity.org/assets/assetpacks/skins02.html) into the same input folder, preserving the path `skins/toigo_light_skin_male_bronze/young_lightskinned_male_diffuse_Bronze.png`. Credit goes to MargaretToigo for that material. The final build uses a single diffuse skin map. No external texture files are needed to open the packed Blender project.

```powershell
$inputDir = (Resolve-Path ./inputs).Path
node tools/bake-pro.js $inputDir --blender
blender -b --factory-startup --python-exit-code 1 -P tools/blender/build.py -- $inputDir $PWD.Path
blender -b Art/Court-One.blend --python-exit-code 1 -P tools/blender/export.py
```
