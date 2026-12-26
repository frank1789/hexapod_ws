# Converting the description of the robot

`hexapod_convert` is the command-line tool for everything that moves the description of the
robot from one format to another: URDF for ROS, USD for the simulators and for Maya and
Houdini, FBX for the rig. Today it derives the masses of the URDF, checks them, and writes the
URDF as USD. Reading USD back, and FBX in both directions, are
[planned](#what-comes-next) and not written.

It has no ROS in it and needs no robot.

## Deriving mass and inertia from the meshes

```sh
ros2 run hexapod_convert hexapod_convert inertia \
  src/hexapod_description/urdf/Hexapod.urdf \
  --rules src/hexapod_convert/config/hexy_mass.json            # prints, writes nothing

ros2 run hexapod_convert hexapod_convert inertia \
  src/hexapod_description/urdf/Hexapod.urdf \
  --rules src/hexapod_convert/config/hexy_mass.json \
  --output src/hexapod_description/urdf/Hexapod.urdf           # rewrites the model
```

Without `--output` it prints the table below and writes nothing. With it, only the
`<inertial>` elements change: every other byte of the file, comments and odd indentation
included, stays as it was, so `git diff` shows the masses and nothing else.

Meshes are found through their `package://` URI. A sourced workspace is enough; without one
the tool walks up from the URDF to the `package.xml` that names the package, and
`--package <name>=<directory>` overrides both.

### Where each number comes from

| Part of the mass | How it is derived |
| --- | --- |
| Structure | every mesh of the link is a solid of the density in the rules, placed where its `<visual>` places it |
| Motors | every `revolute`, `continuous` or `prismatic` joint adds one servo to its child link, at the joint |
| Remainder | what a weighed total leaves over goes to one link, spread like that link's own structure |
| Links without a mesh | left exactly as they are |

The volume, centre of mass and inertia of a mesh are exact integrals over its triangles, not
a bounding box. The servo is a cube of the same volume as its case, because which way the
case lies in each link is recorded nowhere.

### The rules file

`config/hexy_mass.json` holds every assumption, so that a change of material or a weighing is
a one-line edit followed by another run:

| Key | Meaning |
| --- | --- |
| `structure.material`, `structure.density_kg_m3` | what the meshes are made of |
| `structure.open_edges_allowed` | how many unmatched edges a mesh may have; 0 unless stated |
| `actuators.mass_kg`, `actuators.size_m` | one servo: its weight and the box of its case |
| `actuators.joint_types` | the joint types that have a servo behind them |
| `total.mass_kg`, `total.measured` | the weight of the whole robot, and whether a scale said so |
| `total.remainder_link` | the link that carries battery, boards and wiring |

`actuators` and `total` are optional. A value that is missing, mistyped or not positive stops
the tool with the name of the key.

### What it gives for this robot

Run on 25 December 2026, with aluminium at 2700 kg/m³ and one 55 g HXT12K per joint:

| Link | Structure | Motor | Total |
| --- | ---: | ---: | ---: |
| each coxa | 90.5 g | 55 g | 145.5 g |
| each femur | 8.3 g | 55 g | 63.3 g |
| each tibia, foot included | 45.2 g | 55 g | 100.2 g |
| body | 167.0 g | none | 167.0 g |
| **whole model** | 1031 g | 990 g | **2.028 kg** |

**The total does not add up yet.** Structure and servos alone weigh 2.03 kg, more than the
1.9 kg estimated for the whole robot, and that is before battery, Raspberry Pi, camera and
driver boards. One of three things is wrong: the estimate, the material, or the meshes being
solid where the real parts are folded sheet. The tool says so each time it runs and adds
nothing to the body. Weighing the robot, and one bracket, settles which.

### Limits

- **Overlapping meshes count twice.** Two parts modelled through each other have their
  common volume weighed in both.
- **A mesh must be closed.** An open surface encloses no volume, and the tool refuses it. The
  two coxa meshes each have two holes of a few millimetres, 27 unmatched edges: the rules
  allow exactly that many, and every run reports it. Closing them in the modeller removes
  the allowance.
- **The servo weight and size are published figures**, not measured on this robot.
- **Nothing else in the URDF is corrected.** The seven `floating` joints, the feet that hang
  from `root_jnt`, and the effort and velocity limits are as they were.

## Checking a model

```sh
ros2 run hexapod_convert hexapod_convert check src/hexapod_description/urdf/Hexapod.urdf
```

Lists every link whose mass or inertia no real body can have, and exits with 2 if there is
one. Before the masses were derived, twelve of the twenty-six links failed: their largest
principal moment exceeded the sum of the other two. A test in `hexapod_description` now
fails if that comes back.

## Writing the model as USD

```sh
ros2 run hexapod_convert hexapod_convert usd \
  src/hexapod_description/urdf/Hexapod.urdf --output Hexapod.usda

ros2 run hexapod_convert hexapod_convert usd \
  src/hexapod_description/urdf/Hexapod.urdf --output Hexapod_stand.usda --base fixed
```

The result is one text file that needs no other: metres, kilograms, z up, the meshes inside
it. It is written without any USD library, so the tool builds on the robot.

| URDF | USD |
| --- | --- |
| `<robot>` | an `Xform`, the default prim, holding `Meshes`, `Geometry` and `Physics` |
| `<link>` | an `Xform` under `Geometry`, nested in its parent link, with `PhysicsRigidBodyAPI` |
| `<inertial>` | `PhysicsMassAPI`: mass, centre of mass, principal moments and their axes |
| `<visual>` | a `Mesh`, `Cube`, `Cylinder` or `Sphere`, with the colour of its material |
| `<collision>` | the same with `PhysicsCollisionAPI`, marked as a guide so that renderers skip it; a mesh collides as its convex hull |
| a mesh file | written once under `Meshes`, and referred to by every shape that uses it |
| `revolute`, `continuous` joint | `PhysicsRevoluteJoint`, limits in degrees |
| `prismatic` joint | `PhysicsPrismaticJoint` |
| `fixed` joint | `PhysicsFixedJoint` |
| `floating` joint | no joint: the child is free |
| `<limit effort>` | the largest force of a `PhysicsDriveAPI`, and `urdf:limit:effort` as written |
| `<limit velocity>` | `urdf:limit:velocity` as written; UsdPhysics has nowhere to put it |

Three things it decides, and says so when it runs:

- **The base.** `--base floating`, the default, puts `PhysicsArticulationRootAPI` on the body
  and ties it to nothing: a robot that walks. `--base fixed` holds the body to the world with
  a fixed joint, for a robot on a stand.
- **An axis that points backwards stays backwards.** UsdPhysics names an axis X, Y or Z and
  nothing else. For `0 0 -1` the frame of the joint is turned half way round; the limits and
  the sign of the angle are those of the URDF. Swapping the limits instead would invert every
  command sent to the joint.
- **A link that only marks a place is no body.** A link without any shape that hangs by
  `floating` joints alone is written as a plain transform. In this model those are
  `root_jnt` and the six feet, which Phobos exported as free links of one gram: as bodies
  they would fall out of the robot at the first step of a simulation.

It refuses, with the name of what is wrong: links that are not one tree, a joint type with no
counterpart (`planar`), a hinge without limits, a mass no real body can have, a mesh it cannot
read.

Not carried over: normals and texture coordinates, so a renderer shades the meshes flat;
joint damping and friction; mimic joints; transmissions and sensors. No stiffness is written
on the drives, because the URDF has none: a simulator needs gains before a joint holds a
pose.

### Checking the result with OpenUSD

`scripts/verify_usd.py` opens the layer with OpenUSD itself and compares every pose, mass,
joint frame, axis and limit with what it works out from the URDF on its own. OpenUSD is not
in the images, so it runs from a virtual environment:

```sh
python3 -m venv /tmp/usd && /tmp/usd/bin/pip install usd-core numpy
/tmp/usd/bin/python src/hexapod_convert/scripts/verify_usd.py \
  src/hexapod_description/urdf/Hexapod.urdf Hexapod.usda
```

## What comes next

The three formats meet in one model inside the tool, held in URDF conventions (metres,
radians, z up), with one reader and one writer per format. The research behind these choices
is in `docs/research/scratch/notes/H1-fbx-implementazione.md`, `H2-usd-implementazione.md`
and `H3-urdf-mappatura-mesh.md`.

| Step | Decided | Why |
| --- | --- | --- |
| USD to URDF | own reader of USD text, no USD library | OpenUSD is a build of hours on a Pi 4; binary and layered files are refused with the `usdcat` command that flattens them |
| FBX in | `ufbx`, fetched at a pinned commit | MIT, one C file, not in vcpkg |
| FBX out | own binary 7400 writer | the FBX SDK is proprietary, and no free writer keeps user properties |
| Maya rig to URDF | a rules file naming the joints to keep | see below |

**One version is pinned outside the baseline.** `assimp` needs `kubazip`, and the 0.3.14 that
the baseline names can no longer be installed: the archive GitHub serves for that tag has
another SHA-512 than the one the port records, so vcpkg refuses it. It was downloaded twice
on 26 December 2026 with the same result. `vcpkg.json` therefore overrides `kubazip` to
0.3.16, whose archive matches its hash; the check itself is left alone. `assimp` 6.0.4 built
against it in the robot image.

**A Maya export is a rig, not a robot.** The scene exported on 25 December 2026 holds 70
joints, three chains a leg, 25 skinned meshes and the control curves; none of its joints has
a limit, a mass or a collision. The kinematic tree is the `_FS_jnt` chain, and every mesh is
bound to one joint of it, so it can be read as rigid links, but only with a file that says
which joints are the robot and where the physical data come from. That file is not written.

Whether Maya opens an FBX written by this tool, and reads its user properties back intact,
is unverified until the writer exists.
