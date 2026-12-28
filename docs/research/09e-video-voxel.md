# The owner's reference for voxelisation (28 Dec 2026)

Owner (translated): "the voxels are computed as in this video: https://youtu.be/vFnYON7xRqM —
analyse it carefully; it will have to be a very efficient computation on the STREAMING of
the Gaussian splat." Earlier the same day: "the voxelisation is needed to obtain a mesh
with which to compute collisions and pathfinding."

Video: "Making Gaussian Splats Solid – How 3DGS Collision Works?", Olli Huttunen,
uploaded 8 Oct 2026, 20:58. Analysed from the automatic English captions
(`09e-video-transcript-en.txt`, time marks per minute) and the description; the pictures were
NOT seen. Tools named: PlayCanvas Splat-Transform (CLI; https://github.com/playcanvas/),
Splat Studio UI by Keegan Gifford (https://github.com/CodeByKeegan/splat-studio),
SuperSplat (studio "collision" section, Walk Mode), XGRIDS LCC, Arrival.Space.

## The algorithm as the video describes it (10:08–13:11), indoor

1. A 3D grid is laid over the whole scene; the voxel size sets the fineness.
2. The GPU sweeps the grid: each voxel adds up the density of the Gaussians around it.
3. If an opacity threshold is exceeded the voxel is solid, otherwise air. Each voxel
   decides alone; nothing knows inside from outside yet.
4. Clean-up: lonely voxels floating in the air are removed, tiny holes filled.
5. Exterior fill: a flood from outside turns everything beyond the walls solid; the walls
   are temporarily thickened so the flood cannot leak in through small gaps.
6. Carving: from a seed point placed in free space inside the room, a CAPSULE expands
   through the open space from the inside out. It goes only where it fits. Everything the
   capsule cannot reach becomes solid: insides of walls and furniture, gaps too narrow.
7. The boundary between free and solid is the collision shell. Voxel faces are merged
   into larger rectangles: a simple collision mesh. Example: a room of almost 3 million
   Gaussians → about 10,000 triangles, under 200 kB, saved as GLB.

Outdoor (13:30–14:40): spherical crop of the area; "floor fill" instead of exterior fill —
walk up every column of voxels from below to the first surface, everything beneath is
solid ground, empty columns at the edge become invisible walls; carving as indoors with
the seed a little above the ground. Advice: voxelise only the area that will be used.

SuperSplat (15:13–17:30): the same job on PlayCanvas' server gives a JSON + BIN pair, a
sparse voxel octree used by the viewer's Walk Mode (a ring that slides on surfaces,
click to walk there; key V shows the voxels).

Other routes named (17:30–19:17): collision from LiDAR/depth gathered while scanning
(XGRIDS LCC), split in spatial chunks so it is not all in memory; a collision mesh made
from a lower-resolution version of the splat (Arrival.Space). Principle stated: the
visual model and the physical model are two separate layers. Extra use: the invisible
mesh as shadow catcher and as the surface for pointing / picking a navigation target.

## What this means for the robot (this research's reading, to be checked)

- The capsule of step 6 can be sized as the hexapod's body: the carved space is then the
  space the robot fits in, and the seed can be the robot's own position.
- Steps 5–6 answer part of the objection "a splat has no 'unknown'": whatever the capsule
  cannot reach from the seed is solid, and the outside is solid. What they do not answer:
  a never-observed region that IS reachable from the seed stays free.
- Steps 2–3 are local and additive (per voxel, per Gaussian): they can follow a stream of
  splat chunks. Steps 4–6 are flood fills over the whole grid: the open design question
  for "very efficient on the streaming".
