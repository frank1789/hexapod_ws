# From a Gaussian splat to a collision mesh

`hexapod_voxel` turns a map made of Gaussian splats into the mesh that collisions and paths
need. It is a program of its own, beside the viewer, without ROS, Godot or a GPU:

```sh
hexapod_voxelise room.ply room.glb --seed 1.0,2.0,0.3
```

```mermaid
flowchart LR
  P[".ply"] --> D["density"] --> T["threshold"] --> C["clean-up"] --> E["exterior<br/>(off)"]
  E --> V["carve"] --> M["mesh"] --> G[".glb<br/>seen, invented"]
```

**Do not plan the robot's way on it yet.** It has seen splats made up by a program and
[the depth of the camera from one viewpoint](splat-from-camera.md), never a trained one, and nothing reads
its mesh yet. See [Limits](#limits).

A splat of `tools/splat` has y down, so it needs `--up -y`; the camera is at `0,0,0`.

## Running it

Everything is in metres. Points are given in the frame of the splat. In the workspace it is
`ros2 run hexapod_voxel hexapod_voxelise`; it uses nothing of ROS, so plain CMake builds it too:

```sh
cmake -S src/hexapod_voxel -B build-voxel -DCMAKE_BUILD_TYPE=Release
cmake --build build-voxel --config Release
```

Without `clang-tidy` the analysis is left out; without GoogleTest or nlohmann-json, which only the
tests use, the tests are.

It prints what came out of each step and how long it took. It exits with 0 once the mesh is
written, 1 if a step fails and 2 if the arguments are wrong. The output is written only at the
end, so a run that fails before that leaves an older file as it was.

| Option | Default | Where the default comes from |
|---|---|---|
| `--seed x,y,z` | none, required | a point in the free space, for one the middle of the robot |
| `--voxel` | 0.02 | [the research](../docs/research/09f-voxel-streaming.md), §4: at 5 cm one voxel of noise is a step the robot cannot climb |
| `--capsule-radius` | 0.24 | the same: a front foot at rest plus half a step |
| `--capsule-height` | 0.25 | the same: the body with the camera, an estimate |
| `--up` | `z` | ours: `z`, as in ROS. `y` and `-y` are for splats from other tools |
| `--box x,y,z,x,y,z` | all of the splat | the lowest and the highest corner |
| `--cutoff` | 3 | splat-transform: 3 standard deviations |
| `--min-opacity` | 0 | splat-transform leaves none out. 0.02 is what the research tried, for speed |
| `--opacity-threshold` | 0.1 | splat-transform |
| `--max-island` | 1 | splat-transform: single voxels only |
| `--max-hole` | 1 | splat-transform: single voxels only |
| `--exterior-thickness` | 0, off | splat-transform, where it is 1.6 m when on. The research finds that a robot does not need it |
| `--max-voxels` | 268435456 | the sums of the grid then take 1 GiB, the size splat-transform refuses |

"splat-transform" is [PlayCanvas' tool](https://github.com/playcanvas/splat-transform), version
3.13.1, whose code the research read. It was not run, so **the results of the two have not been
compared**.

**Give a `--box`.** A few very large Gaussians reach far past the walls, and without a box the grid
covers all of them.

## The steps

1. **Read.** A binary little-endian `.ply` with one element, `vertex`, and the float properties
   `x y z`, `scale_0..2` (logarithms), `rot_0..3` (w first) and `opacity` (logit). Others, such as the
   colours, are skipped. A missing property, a number that is not finite, a scale or a rotation of
   zero, or a count that does not match the data end the run with a message that names it.
2. **Density.** Each voxel adds up `opacity · exp(-d² / 2)` of the Gaussians near it. `d` counts
   standard deviations, along the axes of the Gaussian, to the point of the voxel nearest to its
   centre. Because of that point surfaces come out up to one voxel thicker. Beyond the cut-off a
   Gaussian adds nothing; splat-transform goes on to the corners of a box around it, which
   is slower and adds at most 1.1% of an opacity each time. The sums are whole numbers, 65536 for 1,
   so the order of the Gaussians does not matter. The borders of the voxels are whole multiples of the
   voxel size from the origin of the splat.
3. **Threshold.** A voxel is solid if `1 - exp(-sum)` reaches the threshold.
4. **Clean-up.** Groups of solid voxels up to `--max-island` go, then closed air up to `--max-hole`
   is filled. Voxels belong together when they share a face. A hole *through* a wall is not closed
   air and stays; the carve closes it.
5. **Exterior**, if asked for. The walls are thickened, the air is flooded from beyond the grid, and
   what was flooded grows back to the real walls and becomes solid. Gaps up to twice the
   thickness do not leak. If the outside reaches the seed the run ends with an error, where
   splat-transform leaves the step out and goes on.
6. **Carve.** From the seed the capsule goes wherever it fits. What it covers on the way is free,
   **everything else is solid**, also beyond the grid. The seed is the centre of the capsule. If it is
   outside of the grid, in something solid or too close to it, the run ends with an error.
   The "capsule" is the box around one, as in splat-transform: its corner is 1.41 radii from
   the centre, so it errs towards not fitting. Its size is rounded up to whole voxels on each side of the
   middle one: 25 by 25 by 15 voxels with the defaults, 50 by 50 by 30 cm.
7. **Mesh.** The faces between free and solid, merged into rectangles of two triangles each.

## The file

Binary glTF 2.0 with two nodes, each with one mesh of the same name, positions and indices only:

- **`seen`**: here the free space ends at something the splat shows.
- **`invented`**: here it ends because the capsule does not fit, or at the edge of the grid. There may
  be air behind it.

Both are needed for collisions. **An invented face is not a floor**, so it is to be kept out of the
navigation mesh. A part without faces is left out of the file.

glTF is in metres with y up. The program turns the splat about x and never mirrors it:

| `--up` | a point (x, y, z) of the splat becomes |
|---|---|
| `z` | (x, z, -y) |
| `y` | (x, y, z) |
| `-y` | (x, -y, -z) |

Triangles are counter-clockwise when seen from the free space, so the normals point out of the
solid, towards the robot. A corner of one rectangle may lie in the middle of an edge of another
(T-junctions).

## What it costs

Measured once each on 29 December 2026 on the LattePanda (Celeron N5105), one thread at the lowest
priority beside the camera services and other work. The scene was **made up**: a room of 6 by 5 by
2.5 m with furniture and 1 million Gaussians. These are not the times of the workstation or of a real room.

| Seconds | 5 cm | 2 cm | 2 cm, `--box` around the room |
|---|---|---|---|
| Voxels | 4.4 million | 67.7 million | 10.9 million |
| Read | 0.5 | 0.2 | 0.4 |
| Density | 1.2 | 2.9 | 2.7 |
| Threshold and clean-up | 0.1 | 2.8 | 0.4 |
| Carve | 0.2 | 4.5 | 0.6 |
| Mesh | 0.2 | 4.9 | 1.0 |
| **Total** | **2.3** | **15.5** | **5.1** |
| Memory at its peak | 72 MB | 381 MB | 100 MB |
| Triangles, seen and invented | 8,650 and 9,408 | 27,898 and 34,602 | the same |

## Limits

- **Only the full pass exists.** The splat is to grow while the robot moves; the incremental version
  will be tested against this one.
- **A rough floor comes out mostly invented.** The capsule rests on the highest voxel under it, so one bump of
  2 cm lifts the free space half a metre around it, and the faces there are invented. In the room above, whose
  floor came out 4 to 14 cm high, 90% of the floor at 2 cm was invented and 48% at 5 cm. Left out of the
  navigation mesh as planned, hardly any floor would remain. To be settled before a navigation mesh is made.
- **A place never seen but within reach is free.** A splat does not say what nobody looked at.
- **No trained splat was tried**, only made-up ones and, on 1 January 2027,
  [one from the depth camera](splat-from-camera.md#what-was-tried), where nobody checked the mesh. splat-transform was not run beside it.
- **Windows was not built.** The library uses the standard library alone, but no MSVC has compiled it.
- Nobody has loaded the `.glb` into Godot. The tests take it apart by the rules of the format.

## The tests

`colcon test --packages-select hexapod_voxel`. They make their scenes up themselves: a closed room, two
rooms with a doorway one voxel too narrow or just wide enough, a pillar, a speck, a pin-hole. The density,
the thickening, the carve and the mesh are also compared with slow, plain versions on random input.
