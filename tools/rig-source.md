# Court Pro asset sources

The original near-court athlete uses adapted sections of MakeHuman's generic anatomical base and three blended shape targets. The kit, equipment, skeleton, weights and motion curves are generated in this project. No scanned athlete or recorded performance is used.

[Upstream data](https://github.com/makehumancommunity/makehuman/tree/a8bc2d54ff0ac92e78ff71431b1023eda42bf482/makehuman/data) from the MakeHuman community is distributed under [CC0 for bundled assets](https://github.com/makehumancommunity/makehuman/blob/a8bc2d54ff0ac92e78ff71431b1023eda42bf482/LICENSE.md#c-the-license-for-the-bundled-assets). Only data is used. The MakeHuman application code is excluded.

To reproduce the skin, place these files from the pinned data directory together in a local folder.

- `3dobjs/base.obj`
- `targets/macrodetails/caucasian-male-young.target`
- `targets/macrodetails/african-male-young.target`
- `targets/macrodetails/universal-male-young-maxmuscle-averageweight.target` saved as `muscle.target`

From the project root run

```sh
node tools/bake-pro.js /path/to/folder
node tools/run.js --export
node tests/rig.js
```

The checked-in Unity resources are ready for use without Node or upstream files. Professional.bytes contains the palette, 17 bind origins, vertex positions, material rows, joint pairs, blend weights, shading and triangle indices. JointClips.bytes contains 18 triples per sample, starting with rest, then 226 animation samples. The first 17 triples give joint positions in metres, followed by torso angles in radians. Sample order is shared with MotionLibrary. The far player uses the same joint rig with a lightweight skin in red.
