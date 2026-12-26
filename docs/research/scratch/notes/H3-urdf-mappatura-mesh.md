# H3 — URDF, the mapping between URDF / USD / FBX, and mesh handling

Consulted on **2026-12-25**. Written in English on request of the assignment (the other notes are
Italian). Markers: **[V]** read on the primary source that day (URL in the source table), **[R]**
reported by a third party or recalled, not re-read, **[S]** my estimate or design proposal.
"Source read" means the file at the tag named, fetched from GitHub; urdfdom and urdfdom_headers were
shallow-cloned into the session scratchpad and read there (urdfdom `5c261d6`, 6.0.2;
urdfdom_headers `d80638a`, 3.0.1).

Nothing was installed, built or benchmarked. The formulas in section 4 were checked numerically
with a throwaway numpy script (1000 random cases each, error ≤ 5e-15); no product code exists yet.

## 0. What this robot's files actually contain

`src/hexapod_description/urdf/Hexapod.urdf` (715 lines, exported by Phobos 1.0.1 — the only comment
in the file, placed *before* `<robot>`), all [V] by parsing the file:

| Fact | Consequence for the converter |
|---|---|
| `<robot name="Hexapod">`, no `version` attribute | URDF 1.0 semantics apply |
| 26 links, 25 joints: 18 `revolute`, 7 `floating` | `floating` must be a first-class joint type, not an error |
| Root is `root_jnt` (no visual, no collision). Its children: `body_jnt` and six `*_foot_jnt`, all `floating` | The six feet are free bodies hanging from the root, not from the tibiae. A faithful converter keeps them; a "clean for simulation" pass is a separate, explicit option |
| **Links and joints share names** (`L_back_coxa_jnt` is both a link and a joint) | Legal in URDF (separate maps in urdfdom). Fatal in USD if both go in one namespace: put links and joints in separate scopes |
| Names with dots: collision `L_back_tibia.000`, mesh `L_tibia_shape.001.dae` | Not valid USD identifiers. Needs a deterministic mangling and the original name kept |
| Axes: only `±X` and `±Z` (`1 0 0` ×6, `-1 0 0` ×6, `0 0 1` ×3, `0 0 -1` ×3) | Negative axes must not be silently flipped to a positive token |
| 30 of 95 `<origin>` have pitch = ±1.5708 (gimbal lock to 4e-6) | rpy text cannot survive a quaternion round trip. Compare rotations, never rpy triples |
| Every `<limit>`: `effort="1.274" velocity="3e-05"`; the 7 floating joints carry a `<limit>` without `lower`/`upper` | Preserve as read. Not the converter's job to repair placeholders |
| 26 `<inertial>`; **12 tensors (all femora and tibiae) violate the triangle inequality** (e.g. tibia eigenvalues 2e-5, 3e-5, 1e-4); none is non-positive-definite | USD/PhysX and MuJoCo may reject or "balance" them. The converter must warn and pass through, not fix |
| Sum of masses 2.607 kg (placeholders per `00-contesto.md`) | Do not treat as data |
| 25 visuals (all DAE mesh, `scale="1.0 1.0 1.0"`), 19 collisions (13 box, 6 DAE mesh); `L_*_tibia_jnt` links have 2 visuals | Multiple visuals per link with names are in use |
| 5 global materials, all `rgba 0.64 0.64 0.64 1`, referenced by name from visuals | Global-material indirection is in use |
| No `transmission`, `gazebo`, `ros2_control`, `mimic`, `dynamics`, `calibration`, `safety_controller` | These paths have no fixture in the repository: tests need synthetic ones |
| Mesh URIs: `package://hexapod_description/meshes/dae/<file>.dae`, 14 files | Resolution must work without a sourced ROS (section 2) |

`meshes/dae/*.dae` (14 files, 75 KB–1.8 MB), all [V] by grep: COLLADA 1.4.1 from Blender 2.79;
`<up_axis>Z_UP`, `<unit name="meter" meter="1"/>`; one `<node>` with an identity `<matrix>`; one
`<geometry>` with **one `<triangles>`** primitive (1 468 to 26 239 triangles), inputs `VERTEX`
(→ `POSITION`) and `NORMAL`; no UV set, no texture; one `<effect>` with a diffuse colour. This is the
easiest possible COLLADA subset.

## 1. URDF as the parser must treat it

**Provisional conclusion.** Implement the reader against the *behaviour of urdfdom*, which is the
de-facto specification (the prose spec on the ROS wiki is frozen and less precise). Target **URDF
1.0 for output by default**, because ROS 2 Jazzy ships urdfdom 4.0.2 [V rosdistro] while 1.1 and 1.2
exist only from urdfdom 5.1.0 and 6.0.0 [V changelog]. Be stricter than urdfdom where it is silent
(two parents, zero axis), keep its defaults exactly, and report errors with file and line.

### 1.1 Element by element

Sources: urdfdom `urdf_parser/src/{model,link,joint,pose}.cpp` and urdfdom_headers
`urdf_model/{pose,model}.hpp` at the commits above [V]; ROS wiki `urdf/XML/joint` (UMD mirror,
stamped 2026-12-19) [V] for units and wording.

| Element / attribute | Required | Default if missing | Notes |
|---|---|---|---|
| `robot@name` | yes | — | urdfdom: no name → null model [V] |
| `robot@version` | no | `1.0` | Format `x.y` only; 6.0.2 accepts 1.0–1.2, anything else is an error [V]. What 4.0.2 (Jazzy) accepts was **not re-read** [R: 1.0 only] |
| `link@name` | yes | — | unique among links [V] |
| `link/inertial` | no | none (massless frame) | if present, `mass@value` and `inertia` with **all six** `ixx ixy ixz iyy iyz izz` are required [V] |
| `inertial/origin` | no | identity | pose of the inertial frame in the link frame; its origin is the centre of mass; the tensor is expressed in this frame, about the COM |
| `link/visual` × n, `link/collision` × n | no | — | all kept in `visual_array` / `collision_array`; the first is also `link->visual` [V]. Optional `@name` |
| `visual/origin`, `collision/origin` | no | identity | geometry frame in link frame |
| `geometry` | yes inside visual/collision | — | exactly the first child element is read [V] |
| `box@size` | yes | — | three full extents, m. 6.0 rejects non-positive/non-finite [V] |
| `cylinder@radius,@length` | yes | — | axis along local Z, centred [R wiki] |
| `sphere@radius` | yes | — | |
| `capsule@radius,@length` | — | — | URDF ≥ 1.1 only; with 1.0 urdfdom warns and ignores [V] |
| `mesh@filename` | yes | — | URI, section 2 |
| `mesh@scale` | no | `1 1 1` | per-axis; negative values are not rejected by the mesh branch [S, not seen in the checks] |
| `visual/material@name` | yes if `<material>` present | — | name-only = reference to a global material; inline `color`/`texture` defines it and registers it globally [V `assignMaterial`]; an undefined reference is only a warning [V] |
| `robot/material` (global) | — | — | must be fully defined (`color@rgba` or `texture@filename`); duplicate name → error [V] |
| `joint@name`, `@type` | yes | — | `revolute`, `continuous`, `prismatic`, `fixed`, `floating`, `planar`; anything else → error [V] |
| `joint/parent@link`, `child@link` | yes | — | a missing one fails later in `initTree` [V] |
| `joint/origin` | no | identity | transform parent link frame → joint frame. **The joint frame is the child link frame** at joint value 0 |
| `origin@xyz` | no | `0 0 0` | metres |
| `origin@rpy` | no | `0 0 0` | radians, fixed-axis roll(X)–pitch(Y)–yaw(Z): **R = Rz(yaw)·Ry(pitch)·Rx(roll)** [V: `setFromRPY` reproduces exactly this product, checked numerically] |
| `origin@quat_xyzw` | no | — | URDF ≥ 1.1; with both `rpy` and `quat_xyzw` → error; ignored with a warning in 1.0 [V] |
| `joint/axis@xyz` | no | `1 0 0` | in the joint (= child) frame. Read for every type except `fixed` and `floating`. **urdfdom neither normalises nor rejects a zero vector** [V]; the wiki says it "should be normalized" [V] |
| `joint/limit` | **required for `revolute` and `prismatic`** [V] | none | optional elsewhere (this robot puts one on floating joints) |
| `limit@lower,@upper` | no | 1.0: `0`; 1.2: `∓inf`, but then mandatory for revolute/prismatic and `upper ≥ lower` enforced [V] | rad or m |
| `limit@effort,@velocity` | **yes in 1.0/1.1** [V]; optional in 1.2 (default `inf`, negative rejected) [V] | — | N·m or N; rad/s or m/s |
| `limit@acceleration,@deceleration,@jerk` | no | `inf` (`deceleration` defaults to `acceleration`) | 1.2 only; ignored with a warning below 1.2 [V] |
| `joint/dynamics@damping,@friction` | at least one of the two [V] | `0` each | N·m·s/rad or N·s/m; N·m or N [V wiki] |
| `joint/mimic@joint` | yes | — | `value = multiplier·other + offset` [V wiki] |
| `mimic@multiplier`, `@offset` | no | `1`, `0` [V] | |
| `joint/calibration@rising,@falling` | no | unset (nullable) [V] | |
| `joint/safety_controller@k_velocity` | yes [V] | — | |
| `safety_controller@soft_lower_limit,@soft_upper_limit,@k_position` | no | `0` [V] (source comment in 6.0 says defaults were revisited in #249; not traced) | |
| `transmission`, `gazebo`, `ros2_control`, `sensor`, anything else under `robot` | — | — | **Never read by `parseURDF`**: it iterates only `material`, `link`, `joint` children [V]. Consumers parse the raw XML themselves (`ros2_control` reads `robot_description` again [R]) |

Units: SI throughout — m, kg, rad, s, N, N·m; kg·m² for inertia [V wiki for the joint part].

### 1.2 What urdfdom does on errors, and `check_urdf`

- Any error → logs through console_bridge and returns a **null model**; no exception leaves
  `parseURDF`, and no line number is reported [V]. A converter should do better: fail with
  `file:line: message` (both XML libraries below expose a position).
- Tree rules [V `initTree`/`initRoot`]: every joint names an existing parent and child; exactly one
  link without a parent ("Two root links found" / "No root link found"). Link, joint and material
  names are unique *within their own kind* only.
- **Not checked by urdfdom**: a link that is the child of two joints (the second silently
  overwrites `parent_joint`) [V, no check in `initTree`]; a zero axis; an inertia that is not
  physically realisable. MuJoCo does reject "URDF body has multiple parents" [V `xml_urdf.cc`].
  The converter should detect all three (first: error; second: error for moving joints; third:
  warning).
- `check_urdf` is ~60 lines: read file or stdin, `parseURDF`, print the tree [V]. It is exactly
  "does urdfdom accept it", nothing more.
- urdfdom ships `xsd/urdf.xsd` [V, file exists; content not reviewed]. `xmllint --schema` on our
  output is a cheap extra check [S].

### 1.3 Preserving what the model does not understand

Round-trip rule [S, design]: the URDF reader walks **every** child of `<robot>`, `<link>` and
`<joint>`. Anything it does not model is serialised back to a string (pugixml `node.print()`,
tinyxml2 `Accept(XMLPrinter)`) and stored as an `Extra{anchor, index, xml}` where `anchor` is
`robot`, `link:<name>` or `joint:<name>` and `index` is the position among siblings. The writer
re-emits them in place. Comments (including the Phobos line before `<robot>`) are the same
mechanism at document level. Byte-identical output is *not* a goal — whitespace and attribute
quoting will change — semantic identity is (section 6).

For USD and FBX the same strings travel in a custom attribute / user property (section 4.3), so
URDF → USD → URDF can return `ros2_control` blocks intact.

Numbers: urdfdom's own exporter prints with default `ostream` precision, i.e. **6 significant
digits** [V `values2str`], which is lossy. Write with `std::to_chars` (shortest round-trip form)
and read with `std::from_chars`, both locale-independent.

### 1.4 State of URDF evolution, December 2026

| Item | State |
|---|---|
| URDF 1.1 — `quat_xyzw` on `origin`, `capsule` geometry | in urdfdom **5.1.0, 2026-02-06** [V changelog] |
| URDF 1.2 — `acceleration`/`deceleration`/`jerk` limits, relaxed `limit` rules | in urdfdom **6.0.0, 2026-04-20** (shipped by mistake in 5.1.1, reverted in 5.1.2) [V changelog] |
| Latest tags | urdfdom 6.0.2 (2026-10-22), urdfdom_headers 3.0.1 [V] |
| ROS 2 Jazzy | urdfdom 4.0.2, urdfdom_headers 1.1.3 (release repository), `urdf` 2.10.1 [V rosdistro `jazzy/distribution.yaml`] |
| Ubuntu 24.04 | `liburdfdom` 4.0.0-0ubuntu1 [V Launchpad] |
| Closed kinematic loops | open issue urdfdom_headers #108 "Add constraints to describe closed loops" (updated 2026-08) [V]: not in the format |
| "URDF 2" / "URDF+" as an accepted standard | **Not found.** One web search and the REP repository listing returned nothing; that is absence of evidence, not proof. No REP for the URDF format itself appears in `ros-infrastructure/rep` [V listing] |

So the `version` attribute is real and now meaningful, but a Jazzy system cannot read 1.1/1.2
features. Emit `version` only when a feature needs it, and offer `--urdf-version {1.0,1.1,1.2}`
with 1.0 as default: capsules degrade to cylinders (with a loss warning) and quaternions are
written as rpy.

## 2. `package://` and `file://` URIs

**Provisional conclusion.** Resolve with a fixed, documented search order that does not need ROS
sourced, fail loudly when nothing matches, and never rewrite a URI that was not changed.

How ROS does it [V `resource_retriever/src/retriever.cpp`, Jazzy branch]: strip `package://`, take
the text up to the first `/` as the package, call
`ament_index_cpp::get_package_share_directory(package)`, and prepend `file://`. Everything else
(`file://`, `http://`) goes to libcurl; spaces become `%20`. The ament index reads
`AMENT_PREFIX_PATH`, throws if it is unset, and looks for the marker file
`<prefix>/share/ament_index/resource_index/packages/<name>` [V `get_search_paths.cpp`,
`get_resource.cpp`; the `packages` resource type is [R]]; the share directory is then
`<prefix>/share/<name>`.

Proposed resolver, in this order [S]:

1. `--package-path <name>=<dir>` given on the command line (repeatable). Wins over everything.
2. `AMENT_PREFIX_PATH`, colon-separated: first prefix where the marker file exists, or where
   `<prefix>/share/<name>/package.xml` exists.
3. Walk **upwards from the URDF file** looking for a `package.xml` whose `<name>` equals the
   package. For this robot `urdf/Hexapod.urdf` → `../package.xml` → `hexapod_description`: the
   source tree resolves with no environment at all.
4. `--workspace <dir>` (default: nearest ancestor containing `src/`): scan `src/**/package.xml`,
   skipping directories containing `COLCON_IGNORE`/`AMENT_IGNORE` and `build/ install/ log/`.
5. Otherwise: error naming the package and every location tried.

Other schemes: `file:///abs/path` and `file://relative` (seen in the wild, non-standard); a bare
path is taken relative to the URDF file; `model://` (Gazebo) only through an explicit map;
`http(s)://` refused — the tool must not fetch from the network.

Writing back [S]: each mesh keeps `source_uri` (the original string) next to `resolved_path`. If
the file is unchanged, write `source_uri` verbatim. For a mesh the tool created, find the package
that contains the output path (step 3 logic) and write `package://<pkg>/<relative>`; if none,
write `file://` + absolute path and warn that the result is not relocatable. Note that step 2 and
step 3 can resolve the same URI to *different files* (install space versus source space): log
which one was used.

## 3. C++ libraries for reading and writing URDF

**Provisional conclusion.** Do **not** build the converter on urdfdom. Parse the XML directly
into the neutral model with **pugixml** (already pulled in by assimp in vcpkg), and use the ROS
`urdf`/urdfdom of the installed distro only inside tests, as an independent second reader.

| Candidate | Latest / maintenance | Licence | vcpkg at the pinned baseline (`aae277a`, 2026-08-11) | Ubuntu 24.04 | Verdict |
|---|---|---|---|---|---|
| urdfdom + urdfdom_headers | 6.0.2 (2026-10-22) / 3.0.1; active [V] | BSD-3-Clause [V header, port] | `urdfdom` **3.1.1**, depends on **`tinyxml` (v1)** and `console-bridge`; `urdfdom-headers` 1.1.1. Same on master except headers 1.1.3 [V] | 4.0.0 [V] | **Rejected as the core.** See below |
| tinyxml2 | 11.0.0 (2025-03-15) [V] | Zlib [V] | 11.0.0 [V] | 10.0.0+dfsg-2 [V Launchpad] | Good; one caveat below |
| pugixml | 1.16 (2026-06-16) [V] | MIT [V] | 1.16, feature `compact` [V] | 1.14 [V] | **Recommended** |
| ROS `urdf` (C++ wrapper with plugins) | Jazzy 2.10.1 [V] | BSD [R] | not applicable (ROS package) | — | Test-only second reader |
| `urdf_parser_py` | 1.2.1, push 2026-12-18 [V] | BSD-3 [V] | — | — | Alternative test reader in pytest |

Why not urdfdom as the core [V unless marked]:

- **It cannot write.** `exportURDF` was public in 4.0.2 and 5.0.0 (`urdf_parser.h` lines 155–158)
  and is **gone from the header at 5.0.4, 5.1.0 and 6.0.2**; only an internal
  `exportURDFInternal` remains. PR #256 "add public exportURDF API" has been open since 2026-04.
  Issue #210: the exporter loses visual and collision `name`. It also prints 6 significant digits.
- **It drops everything it does not model**: `transmission`, `gazebo`, `ros2_control`, comments.
  A round trip through `ModelInterface` cannot be lossless by construction.
- **Version skew three ways**: vcpkg has 3.1.1 on TinyXML 1, Jazzy has 4.0.2, upstream 6.0.2 with
  a different accepted grammar. Linking the vcpkg one would give the tool an older grammar than
  the robot's own ROS.
- It normalises nothing and reports no positions; the converter needs both.

tinyxml2 versus pugixml for round trips [V from the headers at the tags named]:

- Both keep comments and unknown elements in the DOM. pugixml needs it asked for:
  `parse_default` excludes comments, declaration and doctype; use `parse_full` (or
  `parse_default | parse_comments | parse_declaration`). tinyxml2 keeps `XMLComment`,
  `XMLDeclaration`, `XMLUnknown` nodes by default and defaults to `PRESERVE_WHITESPACE`.
- Both preserve attribute order; neither preserves original indentation or quote style on output.
- Error positions: tinyxml2 has `GetLineNum()` on nodes and attributes; pugixml gives a byte
  offset (`offset_debug()`), from which the line is one pass over the buffer.
- **Symbol-clash caveat [S].** ROS's urdfdom links the system `libtinyxml2.so.10`
  (`tinyxml2_vendor` is only a `find_package(TinyXML2)` wrapper [V]). A converter library built
  on vcpkg's tinyxml2 11 and linked into the same test executable as ROS `urdf` puts two
  different `tinyxml2::` ABIs in one process. pugixml avoids the question, and assimp's vcpkg port
  depends on it anyway [V], so it costs no extra dependency. If tinyxml2 is preferred for its line
  numbers, keep the urdfdom comparison in a separate process (`check_urdf`, or pytest).

## 4. Neutral intermediate model and loss table

**Provisional conclusion.** One in-memory model in **URDF conventions** (right-handed, Z-up,
metres, kilograms, radians, quaternions internally, joint frame = child link frame). Each reader
converts *into* that convention at its edge and each writer converts *out*; no format-specific
state leaks into the model except through the `extras` bag. The model is a tree plus free bodies;
closed loops are out of scope because URDF cannot express them.

### 4.1 Data structure (illustrative, not product code)

```cpp
struct Transform { Eigen::Vector3d p; Eigen::Quaterniond q; };       // q normalised
struct Extra     { std::string anchor; std::size_t index; std::string format; std::string payload; };

struct MeshAsset {                       // shared by every use of the same file
  std::string source_uri;                // exactly as read: "package://…/L_coxa_shape.dae"
  std::filesystem::path resolved;        // empty if synthesised
  std::optional<MeshData> data;          // lazy: positions, indices, normals, uv sets, submesh ranges
};
struct Geometry { std::variant<Box, Cylinder, Sphere, Capsule, MeshRef /*asset id + scale*/> shape; };
struct Material { std::string name; std::optional<Rgba> colour; std::optional<std::string> texture_uri; };
struct Visual    { std::string name; Transform origin; Geometry geometry; std::optional<MaterialId> material; };
struct Collision { std::string name; Transform origin; Geometry geometry; };
struct Inertial  { Transform origin; double mass; Eigen::Matrix3d inertia; }; // about COM, in origin frame

struct Link  { std::string name; std::string original_name; std::optional<Inertial> inertial;
               std::vector<Visual> visuals; std::vector<Collision> collisions; };

enum class JointType { Fixed, Revolute, Continuous, Prismatic, Floating, Planar };
struct Limits   { std::optional<double> lower, upper, effort, velocity, acceleration, deceleration, jerk; };
struct Joint { std::string name; JointType type; LinkId parent, child;
               Transform origin;                 // parent link frame -> joint (= child) frame
               Eigen::Vector3d axis{1,0,0};      // unit, in joint frame; meaningless for Fixed/Floating
               std::optional<Limits> limits; std::optional<Dynamics> dynamics;
               std::optional<Mimic> mimic; std::optional<Calibration> calibration;
               std::optional<SafetyController> safety; };

struct Robot { std::string name; std::string urdf_version;   // "" = absent
               std::vector<Link> links; std::vector<Joint> joints;      // file order preserved
               std::vector<Material> materials; std::vector<MeshAsset> meshes;
               std::vector<Extra> extras;        // unknown XML, comments, foreign properties
               std::vector<Diagnostic> losses; };// filled by writers: what could not be expressed
```

Points that matter [S]: `std::optional` everywhere a format distinguishes "absent" from "zero"
(URDF 1.0 `lower` absent = 0, USD `lowerLimit` absent = −inf); **file order kept** so output diffs
stay readable; `original_name` because USD forces renaming; `losses` so every writer reports
exactly what it dropped — the CLI prints them and `--strict` turns them into a non-zero exit, in
keeping with the repository's "no silent failures" rule.

### 4.2 Frame and unit conventions

| | URDF | USD (UsdPhysics) | FBX |
|---|---|---|---|
| Handedness | right | right | right (as normally written) |
| Up axis | Z (REP-103, [R]) | stage metadata `upAxis`, `Y` or `Z` | `GlobalSettings` `UpAxis`/`FrontAxis`/`CoordAxis`; Y-up is the usual default [R] |
| Length | m | `metersPerUnit` (stage) [V] | `UnitScaleFactor`, centimetres per unit; 1.0 = cm, the usual value [V ufbx source reads it; default [R]] |
| Mass | kg | `kilogramsPerUnit` (stage) [V] | none |
| Angles | rad | **degrees** for limits and drive targets [V schema] | degrees, Euler |
| Rotation storage | rpy, fixed axes, R = Rz·Ry·Rx | quaternion, `GfQuat` real-first (w, x, y, z) | Euler triple with a `RotationOrder`; default XYZ **means Z·Y·X** [V `ufbx.h` comment line 339] |
| Joint frame | child link frame; `origin` from parent | two frames: `localPos0/localRot0` relative to `body0`, `localPos1/localRot1` relative to `body1` [V schema doc strings] | a node *is* a transform: `T·Roff·Rp·Rpre·R·Rpost⁻¹·Rp⁻¹·Soff·Sp·S·Sp⁻¹` [V comment in `ufbx.c` at `ufbxi_get_transform`; Autodesk's page could not be read] |
| Joint axis | free vector in joint frame | token `X`/`Y`/`Z` of the joint frame [V] | whichever Euler channel is animated |
| Missing `body` | — | empty `body0`/`body1` = world [V] | — |

USD stage for robots [S]: write `upAxis = "Z"`, `metersPerUnit = 1`, `kilogramsPerUnit = 1`, so
that no number changes except radians → degrees. Readers must still honour other values.

### 4.3 Exact formulas

Notation: quaternions as (x, y, z, w) unless stated; `⊗` is the Hamilton product; `R(q)` the
matrix. All checked numerically on 2026-12-25 unless marked.

**(a) rpy ↔ quaternion ↔ matrix.** With φ = roll/2, θ = pitch/2, ψ = yaw/2 [V urdfdom_headers]:

```
x = sinφ cosθ cosψ − cosφ sinθ sinψ        y = cosφ sinθ cosψ + sinφ cosθ sinψ
z = cosφ cosθ sinψ − sinφ sinθ cosψ        w = cosφ cosθ cosψ + sinφ sinθ sinψ
```

which is `R = Rz(yaw)·Ry(pitch)·Rx(roll)`. Back, from the matrix:

```
s = −R[2][0]
|s| < 1 − ε :  pitch = asin(s);  roll = atan2(R[2][1], R[2][2]);  yaw = atan2(R[1][0], R[0][0])
otherwise   :  pitch = copysign(π/2, s);  roll = 0;  yaw = atan2(−R[0][1], R[1][1])
```

The singular branch loses the split between roll and yaw (only their sum or difference is
defined). 30 origins of this robot sit there. Mitigation: keep the original rpy text in the model
and re-emit it when the rotation is unchanged to within 1e-12.

**(b) URDF rpy ↔ FBX Euler XYZ.** FBX rotation order XYZ composes as `Rz·Ry·Rx` [V], identical to
URDF. Therefore `Lcl Rotation = (roll, pitch, yaw) · 180/π`, component for component, when
`RotationOrder` is XYZ (0). `PreRotation` and `PostRotation` are always XYZ order [V
`ufbxi_get_transform`]. Any other `RotationOrder` on input: build the matrix in that order, then
apply (a).

Proposed rig mapping [S]: `Lcl Translation = origin.xyz` (× unit factor),
**`PreRotation = origin.rpy` in degrees** (this is Maya's joint orient), and `Lcl Rotation` holds
only the joint variable, zero at rest. Then `R_local = Rpre · R(θ)`, the same factorisation as
URDF's `origin · Rot(axis, θ)`. For this robot every axis is ±X or ±Z, so the joint is a single
Euler channel; a negative axis becomes a negated channel value plus a user property recording the
sign. An arbitrary axis needs either an extra rotation folded into `PreRotation` with its inverse
in `PostRotation` (same trick as (c)) or a helper node.

Axis and unit change Z-up m → Y-up cm, if the target needs it baked: with `C = Rx(−90°)`,
`(x, y, z) → (x, z, −y)`; every rotation `R → C·R·Cᵀ`; lengths × 100. Because all node transforms
are parent-relative, the cheaper and reversible alternative is to change **only the root** (or
only `GlobalSettings`: `UpAxis = 2`, `UnitScaleFactor = 100`) and leave every local transform
alone. Which of the two Maya and Blender import cleanly belongs to the FBX note; here only the
algebra is fixed.

**(c) Arbitrary URDF axis → USD joint frames.** Let `a` be the normalised axis (joint = child
frame), `q_o` the quaternion of `origin.rpy`, `t` = `origin.xyz`. Shortest arc taking `+X` to `a`:

```
d = a.x
d > −1 + ε :  q_a = normalise( (0, −a.z, a.y, 1 + d) )        // (x, y, z, w) = (X × a, 1 + X·a)
otherwise  :  q_a = (0, 0, 1, 0)                              // a = −X: 180° about Z
```

Then, with `body0` = parent link and `body1` = child link:

```
physics:axis      = "X"
physics:localPos0 = t / metersPerUnit         physics:localRot0 = q_o ⊗ q_a
physics:localPos1 = (0, 0, 0)                 physics:localRot1 = q_a
physics:lowerLimit = lower · 180/π            physics:upperLimit = upper · 180/π     (revolute)
physics:lowerLimit = lower / metersPerUnit    …                                       (prismatic)
```

Proof of sign: relative rotation of frame 1 with respect to frame 0 is
`(q_o ⊗ q_a)⁻¹ ⊗ (q_o ⊗ Rot(a, θ)) ⊗ q_a = q_a⁻¹ ⊗ Rot(a, θ) ⊗ q_a = Rot(X, θ)`: a positive URDF
angle is a positive rotation about the USD joint X. That UsdPhysics engines measure the angle as
"frame 1 relative to frame 0" is **[S]**: the schema text does not say it; check in one simulator
before trusting signs.

Shortcut worth taking: when `a` is exactly `+X`, `+Y` or `+Z`, write the token and `q_a` =
identity, which gives files a person can read. For `−X`, `−Y`, `−Z` use the formula (a 180° frame
flip); do **not** write the positive token with swapped limits unless the tool also negates every
downstream use of the joint value — too easy to get half right.

Reverse (USD → URDF), `e` the unit vector of the axis token:

```
origin = (localPos0, localRot0) ∘ (localPos1, localRot1)⁻¹       // child frame in parent frame
axis   = R(localRot1) · e
```

If the prims' own transforms at rest disagree with `origin` computed this way (a USD joint may be
authored away from its zero), the joint frames are the truth for the kinematics and the mismatch is
reported as a non-zero rest offset.

USD stores `quatf` and `float3` (single precision) for all of these [V schema]: a round trip is
exact to about 1e-7, not 1e-15.

Continuous → `PhysicsRevoluteJoint` with limits left at ±inf. Fixed → `PhysicsFixedJoint`.
Floating → no joint prim (a free rigid body); `PhysicsArticulationRootAPI` goes on the root body
for a floating base, on the world joint or an ancestor for a fixed base [V]. Planar → generic
`PhysicsJoint` with `PhysicsLimitAPI` locking three DOFs [S; no native type].

**(d) Inertia: URDF full tensor ↔ USD `diagonalInertia` + `principalAxes`.** URDF gives `I_o`
(symmetric, about the COM, in the inertial frame with rotation `R_o` and position `c` relative to
the link). USD wants the COM and the principal frame relative to the prim [V schema:
"Orientation of the inertia tensor's principal axes in the prim's local space"].

```
I_link = R_o · I_o · R_oᵀ                      // tensor in link axes, still about the COM
I_link = V · diag(d1, d2, d3) · Vᵀ             // symmetric eigen-decomposition, V orthonormal
if det(V) < 0:  negate one column of V         // eigenvectors are sign-free; a quaternion needs det = +1
physics:centerOfMass    = c / metersPerUnit
physics:principalAxes   = quat(V)              // columns of V = principal axes in link coordinates
physics:diagonalInertia = (d1, d2, d3) / (kilogramsPerUnit · metersPerUnit²)   // same order as V's columns
physics:mass            = m / kilogramsPerUnit
```

The handedness step is not optional: `Eigen::SelfAdjointEigenSolver` (and numpy's `eigh`) return
`det(V) = −1` about half the time — it did on this robot's femur tensor — and converting such a
matrix to a quaternion yields a wrong rotation without any error.

Reverse: `I_link = R(principalAxes) · diag(d) · R(principalAxes)ᵀ`; write
`<inertial><origin xyz="c" rpy="0 0 0"/>` and the six components of `I_link`. (Equivalently keep
`rpy` = the principal rotation and a diagonal tensor; the first form is closer to what Phobos
wrote here.)

Traps: (1) USD sentinels — `mass = 0`, `diagonalInertia = (0,0,0)` and `principalAxes =
(0,0,0,0)` mean "not authored, compute from colliders", `centerOfMass = (−inf,…)` likewise [V];
a URDF link without `<inertial>` must *not* get a MassAPI, and a real zero mass cannot be said.
(2) Repeated eigenvalues make `V` non-unique: compare tensors in tests, never quaternions.
(3) Realisability: principal moments must satisfy `d1 + d2 ≥ d3` for the largest `d3`; 12 links
here do not. Warn, pass through, and offer `--fix-inertia` separately if ever wanted.

### 4.4 Loss table

Legend: **N** native, **C** needs a convention (custom attribute / user property; survives only
through this tool), **L** lost or approximated. "Extras" = the string bag of 4.1.

Conventions proposed [S]: in USD, custom attributes in a `urdf:` namespace on the link or joint
prim (`urdf:name`, `urdf:effort`, `urdf:velocity`, `urdf:mimic:joint`, `urdf:extras` as a string
array…). In FBX, user properties on the node (`Properties70` entries flagged user-defined; exact
flag syntax is for the FBX note, [R]). Whether to adopt the Newton/`urdf-usd-converter` attribute
names instead of `urdf:` is an open choice for the USD note; the table does not depend on it.

| Datum | URDF → USD | USD → URDF | URDF → FBX | FBX → URDF | USD → FBX | FBX → USD |
|---|---|---|---|---|---|---|
| Link tree, names | N; names mangled to identifiers, original in **C** | N; **L** for anything not a tree (loops, joints to world on several bodies) | N (node hierarchy) | N; needs a rule for which nodes are links | N | N |
| Link/joint same name | N if separate scopes | N | N (one node carries both) | **C** (joint name property) else joint named after link | — | — |
| Joint origin | N (formula c), float32 | N | N (`Lcl Translation` + `PreRotation`) | N | N | N |
| Joint type | revolute/prismatic/fixed N; continuous N (no limits); floating N (no joint); planar **C**+D6 | N for those; spherical/distance/D6 **L** (no URDF type) | **C** (property); FBX has no joint types | **C**, else guessed from limits: **L** | **C** | **C** |
| Joint axis | N via frame rotation; original vector **C** if exact text matters | N | N for axis-aligned; arbitrary axis via Pre/PostRotation; sign **C** | **C**, else inferred from animated channel: **L** | as URDF → FBX | **C** |
| Position limits | N (deg) | N | N-ish: FBX rotation/translation limit properties [R, not verified]; safer as **C** | **C** | **C** | **C** |
| Effort, velocity | **C**; partially N as `DriveAPI maxForce` — but that asserts an actuator model: prefer **C** | **C**; from `maxForce` only by policy | **C** | **C** | **C** | **C** |
| Accel/decel/jerk (1.2) | **C** | **C** | **C** | **C** | **C** | **C** |
| Dynamics damping/friction | **C** (UsdPhysics core has no passive joint damping; DriveAPI damping is a controller gain, different meaning [V units]) | **C** | **C** | **C** | **C** | **C** |
| Mimic | **C** (no core schema; PhysX/Newton extensions exist [R]) | **C** | **C** (or an FBX constraint, not portable) | **C** | **C** | **C** |
| Calibration, safety_controller | **C** | **C** | **C** | **C** | **C** | **C** |
| Mass, COM, inertia | N (formula d), float32, sentinels | N | **C** — FBX has no mass properties | **C** | **C** | **C** |
| Visual geometry: mesh | N (`UsdGeomMesh` inline or reference) — needs a mesh reader | N if a mesh writer exists, else reference kept only when the source URI is in **C** | N (`Geometry` node) — needs reader | N — needs writer | N | N |
| Visual geometry: box/cylinder/sphere/capsule | N (`Cube`, `Cylinder`, `Sphere`, `Capsule` with `axis = "Z"`; box via `size` + scale) | N; `Cone`, scaled non-uniform sphere **L** | **L** to a tessellated mesh, primitive kept in **C** | **C** else mesh | **L**+**C** | **C** |
| Visual vs collision role | N (`purpose` / `CollisionAPI`; collision prims `purpose = "guide"`) | N | **C** (naming or property) | **C** | **C** | **C** |
| Several visuals/collisions with names | N | N | N (child nodes) | N by convention | N | N |
| Mesh scale | N (xformOp:scale on the geometry prim, never on the body) | N | N (`Lcl Scaling` on the geometry node or baked) | N | N | N |
| Material colour | N (`displayColor` or `UsdPreviewSurface.diffuseColor`), name **C** | N | N (Lambert/Phong `DiffuseColor`) | N | N | N |
| Texture | N (`UsdUVTexture`) | N | N | N | N | N |
| Units, up axis | N (stage metadata) | N (convert) | N (`GlobalSettings`) or baked | N (convert) | N | N |
| `transmission`, `gazebo`, `ros2_control`, comments | **C** (strings) | **C** | **C** | **C** | **C** | **C** |
| Animation, skinning, blend shapes, cameras, lights | — | **L** (URDF has none) | — | **L** | N where both have it | N |
| Composition arcs, variants, instancing, purposes other than default/guide | — | **L** (flattened) | — | — | **L** (flattened) | — |
| Float precision | float32 for physics attributes | — | double | — | — | — |

Reading the table: URDF ↔ USD is nearly lossless natively for kinematics and mass; **FBX carries
the skeleton, geometry and materials and nothing of the physics** — every dynamic property goes
through user properties, so FBX → URDF from a file this tool did not write yields a kinematic
skeleton with guessed joint types. That asymmetry should be stated in the tool's `--help`.

## 5. Mesh handling

**Provisional conclusion.** Add **assimp through vcpkg** (one line in `vcpkg.json`) as the mesh
reader, behind a small interface owned by the converter, and configure it exactly as RViz does.
Keep meshes *by reference* whenever the target format allows it, so that URDF ↔ URDF and
URDF → USD-with-references never open a mesh at all. Do not write a COLLADA reader by hand, and do
not add `libassimp-dev` to either Dockerfile.

### 5.1 Candidates

| Candidate | Latest / maintenance | Licence | vcpkg (baseline → master) | Ubuntu 24.04 | Role | Verdict |
|---|---|---|---|---|---|---|
| **assimp** | v6.0.6 (2026-11-09), push 2026-12-22 [V] | BSD-3-Clause (modified; `LICENSE` read) [V]; port declares `BSD-3-Clause` at baseline, `BSD-2-Clause AND BSD-3-Clause AND ISC AND MIT` on master because of bundled code [V] | **6.0.4** port-version 3 → 6.0.6. Deps: `pugixml`, `rapidjson`, `minizip`, `zlib`, `stb`, `utfcpp`, `polyclipping`, `jhasse-poly2tri`, `kubazip`. Only feature: `draco` [V] | 5.3.1+ds-2build1 [V] | read DAE/OBJ/STL/glTF/FBX; write OBJ/STL/glTF/FBX/DAE | **Recommended** |
| Hand-written COLLADA reader | — | ours | uses pugixml | — | read DAE | Rejected: see 5.3 |
| tinyobjloader | v2.0.1, push 2026-12-21 [V] | MIT | 2.0.0rc13 → 2.0.1 [V] | 2.0.0~rc10 [V] | read OBJ only | Not needed: the meshes are DAE; assimp covers OBJ |
| meshoptimizer | v1.3 (2026-09-25) [V] | MIT | 1.2 → 1.3 [V] | 0.20 [V] | index/simplify | Not needed now. Candidate later for collision decimation (the coxa has 26 239 triangles) |
| tinygltf | — | MIT AND BSL-1.0 AND Zlib | 3.0.0 [V] | — | glTF | Not needed |
| ufbx | v0.25.0 (2026-12-13) [V] | MIT or public domain [V] | **absent** at baseline and master [V] | — | read FBX (and OBJ) only, never writes [V README] | Test-side independent reader (section 6) |
| OpenFBX | — | MIT | 2024-12-28 [V] | — | read FBX | Not evaluated |
| tinyusdz | v1.0.0 (2026-11-09), active [V] | Apache-2.0 [R PyPI metadata; GitHub reports NOASSERTION] | **absent** [V] | — | read/write USD without OpenUSD | For the USD note |
| OpenUSD via vcpkg (`usd`) | 26.11.1 upstream | — | 26.5 → 26.11.1; deps `tbb`, `zlib`; `supports: !x86 & !(arm & windows) & !android` so arm64 Linux is allowed [V] | — | USD | For the USD note; build cost on a Pi unmeasured |

### 5.2 assimp facts that decide the implementation

Formats in v6.0.6 [V `code/Common/Exporter.cpp`, `code/CMakeLists.txt`, root `CMakeLists.txt`]:

- **Import**: COLLADA, OBJ, STL, PLY, FBX, glTF 1/2, 3MF, BLEND, IFC, X3D and ~35 more, all on by
  default. **USD import exists but is off by default** (`ASSIMP_BUILD_USD_IMPORTER`, "Experimental
  … need to opt-in"); when enabled it `git clone`s tinyusdz at a pinned commit during the build.
  The vcpkg port does not enable it and exposes no feature for it. M3D and VRML are also off.
- **Export**: `collada`, `obj`, `objnomtl`, `stl`, `stlb`, `ply`, `plyb`, `gltf2`, `glb2`, `gltf`,
  `glb`, **`fbx` (binary) and `fbxa` (ASCII)**, `3ds`, `x`, `stp`, `x3d`, `3mf`, `pbrt`,
  `assbin`, `assxml`, `assjson`. **No USD export.**

COLLADA quirks [V `ColladaLoader.cpp`, `config.h.in`]:

- By default the loader **converts to Y-up**: for `Z_UP` it multiplies the *root node transform*
  by a fixed matrix (and another for `X_UP`). It does not touch vertices.
- By default it applies the `<unit meter="…">` factor, again as a scale on the root node
  transform. (`AI_CONFIG_GLOBAL_SCALE_FACTOR_KEY` is a separate, opt-in post-process.)
- Both are switchable: `AI_CONFIG_IMPORT_COLLADA_IGNORE_UP_DIRECTION` and
  `AI_CONFIG_IMPORT_COLLADA_IGNORE_UNIT_SIZE`, Bool, default false.
  `AI_CONFIG_IMPORT_COLLADA_USE_COLLADA_NAMES` picks `name` over `id` for node and mesh names.
- **RViz sets `IGNORE_UP_DIRECTION = true`** and reads with `SortByPType | GenNormals |
  Triangulate | GenUVCoords | FlipUVs` [V `rviz_rendering/.../assimp_loader.cpp`, Jazzy].
  `geometric_shapes` (MoveIt) also loads through assimp, with `Triangulate |
  JoinIdenticalVertices | SortByPType | RemoveComponent` [V `mesh_operations.cpp`].

What follows for the converter [S]:

1. Set `IGNORE_UP_DIRECTION = true`: the URDF meaning of a mesh is "what RViz draws", and RViz
   takes the coordinates as written. For this robot's `Z_UP` files it is also simply correct;
   without the flag every mesh would arrive rotated by 90°.
2. Leave unit scaling on (the files say `meter="1"`, so it is a no-op here) and **apply node
   transforms**: walk the node tree accumulating `mTransformation`, or use
   `aiProcess_PreTransformVertices`. Reading `mMeshes[]` directly and ignoring nodes drops the
   unit scale and any node matrix — the classic mistake.
3. Post-process with `Triangulate | JoinIdenticalVertices | SortByPType`; do **not** use
   `FlipUVs`, `MakeLeftHanded` or `FlipWindingOrder` (those are for Direct3D/OGRE).
4. One `Assimp::Importer` behind an interface such as `MeshReader::read(path) -> MeshData`; no
   assimp type in the model's headers. That keeps a later swap (or a test double) cheap and keeps
   clang-tidy away from assimp's headers.
5. assimp's FBX exporter could write FBX geometry, but whether it can carry `PreRotation`, user
   properties and unit settings the way section 4 needs was **not verified**; decide in the FBX
   note. Even if FBX is written by other code, assimp remains the reader.

Costs and counter-indications:

- Build time and size on a Pi 4 are unmeasured; assimp is a large library and the port offers no
  feature to trim importers [V features list]. It is built once per image by the existing vcpkg
  step, not per `colcon build`.
- assimp has a long record of memory-safety bugs found by fuzzing malformed files [R]. Treat mesh
  input as trusted project data; do not expose the converter to untrusted uploads.
- A ROS desktop image very likely already contains **system assimp 5.3.1** as a transitive
  dependency of RViz (`rviz_assimp_vendor` exists in the Jazzy branch [V directory listing; its
  CMake not read]). That is the same situation `CLAUDE.md` documents for `libfmt-dev`: it is not a
  reason to use it, and the vcpkg copy wins through the toolchain. After adding the dependency,
  confirm with `grep assimp_DIR build/<pkg>/CMakeCache.txt`. **Not verified in the container** —
  the running containers were off limits for this research.
- Two assimp versions in one process would clash; the converter is a standalone executable that
  does not link RViz, so this does not arise.

### 5.3 Why not a hand-written COLLADA reader

For these 14 files it would be about 200 lines: read `float_array` for positions and normals,
read one `<triangles>` `<p>` list with stride 2 (offsets `VERTEX` 0, `NORMAL` 1), read one diffuse
colour [S, from the structure verified in section 0]. General COLLADA is another matter:
`polylist`/`polygons`/`tristrips`, several primitives and materials per geometry, arbitrary input
offsets and shared indices, node hierarchies with `matrix`/`translate`/`rotate`/`scale` stacks,
`instance_node`, `up_axis`, `unit`, and exporter-specific deviations. The repository's rule is
"vcpkg first", assimp is in vcpkg, and a reader that only works for Blender 2.79 output would fail
the first time a mesh is re-exported from another tool. It remains a fallback worth exactly one
afternoon if assimp turns out to be unbuildable on the Pi.

### 5.4 Mesh policy per conversion

| Conversion | Default | Needs a mesh reader? |
|---|---|---|
| URDF → URDF (normalise, re-package) | keep `source_uri` | no |
| URDF → USD | inline `UsdGeomMesh` under the visual/collision prim: `points`, `faceVertexCounts` (all 3), `faceVertexIndices`, `normals` with `faceVarying` or `vertex` interpolation, `subdivisionScheme = "none"`, `orientation = "rightHanded"`; identical meshes written once and referenced (this robot reuses `foot_shape.dae` six times and each coxa/femur/tibia three times) | yes |
| URDF → USD, `--mesh=reference` | keep the URI in `urdf:meshUri`; emit no geometry | no |
| URDF → FBX | `Geometry` per distinct mesh, shared by `Model` nodes | yes |
| USD/FBX → URDF | if the prim/node carries the original URI and the file still exists, write the URI; otherwise export the mesh to `meshes/<name>.obj` (visual) or `.stl` (collision) through assimp and write a `package://` URI | only in the second case |
| `--convert-meshes=obj\|stl` | DAE → OBJ/STL beside the output, URIs rewritten | yes |

The last row matters outside this tool: **MuJoCo loads only `.msh`, `.obj` and `.stl`** [V
`XMLreference.rst`], so this URDF cannot be opened there until its 31 mesh references are
converted.

## 6. Testing without Maya, Houdini, Isaac or a robot

**Provisional conclusion.** Everything needed fits in a gtest suite run by `colcon test` on a
laptop: property tests on the model, golden files compared semantically, and three independent
readers — the ROS `urdf` library for URDF, `ufbx` for FBX, and (optional, Python) `usd-core` for
USD. The suite stays hermetic: no network, no `/dev/i2c-*`, no installed application.

### 6.1 Layers

| Layer | What it proves | How |
|---|---|---|
| Unit — maths | formulas (a)–(d) of 4.3 | random rotations and tensors; fixed cases at gimbal lock, `a = −X`, repeated eigenvalues, `det V = −1`; tolerance 1e-12 in double |
| Unit — URDF reader | every default and every error of table 1.1 | one tiny inline XML per row; assert the message and the line |
| Unit — resolver | search order of section 2 | temporary directories with fake `package.xml` and a fake ament index; `AMENT_PREFIX_PATH` set and unset |
| Differential — URDF | our reader agrees with urdfdom | parse the same file with ROS `urdf::Model` and compare links, joints, origins, limits field by field. Separate executable or process if tinyxml2 is used (section 3) |
| Round trip — identity | `read(write(m)) == m` for URDF | semantic equality: names, tree, transforms within 1e-12, extras byte-equal. Idempotence: `write(read(write(m))) == write(m)` byte for byte |
| Round trip — through X | URDF → USD → URDF, URDF → FBX → URDF | equality up to tolerance (1e-6 for USD's float32, 1e-9 for FBX doubles) **and** an exact list of expected `losses` |
| Kinematic equivalence | conversions preserve the mechanism, not just the numbers | forward kinematics of every link for ~100 random joint vectors, before and after; compare world transforms. This is the test that catches a wrong axis sign, which field-by-field equality does not |
| Golden files | output did not change by accident | committed `.urdf`/`.usda`/ASCII `.fbx` for 3–4 small fixtures; compare after parsing, not as text; a script regenerates them deliberately |
| Independent readers | the file is valid for someone else | see 6.2 |
| The real robot file | the whole path on real data | `Hexapod.urdf` in, all three formats out and back; assert 26 links, 25 joints, 18 revolute + 7 floating, 5 materials, 14 distinct meshes, the 12 inertia warnings |

Fixtures have to be written for what this robot lacks: `continuous`, `prismatic`, `fixed`,
`planar`, an oblique axis such as `0.6 0 0.8`, non-unit axis, `mimic`, `dynamics`, `calibration`,
`safety_controller`, `gazebo`/`ros2_control`/`transmission` blocks, an inline material, a
texture, a non-unit mesh scale, a cylinder and a sphere, a comment in every position.

### 6.2 Independent readers on headless Linux arm64

| Reader | Format | Availability | Fit for `colcon test` |
|---|---|---|---|
| ROS `urdf` / urdfdom 4.0.2 | URDF | part of every ROS Jazzy install [V rosdistro] | yes, as `<test_depend>urdf</test_depend>` |
| `check_urdf` | URDF | built from urdfdom's `check_urdf.cpp` [V]; which binary package installs it on Jazzy was not checked (`liburdfdom-tools` on Ubuntu [R]) | yes if present, else skip **with a notice** |
| `xmllint --schema urdf.xsd` | URDF | XSD in urdfdom [V]; schema quality not reviewed | optional |
| existing `test_urdf.py` | URDF + meshes | already in `hexapod_description` | keep; run it on converter output too |
| **ufbx** v0.25.0 | FBX binary and ASCII, from version 3000 | two files (`ufbx.c` 1.2 MB, `ufbx.h`), MIT or public domain, **not in vcpkg** [V] → `FetchContent` pinned to the tag is the repository's sanctioned route | yes: test-only target; C, so compile it as C and keep it out of clang-tidy |
| `ufbx` Python binding 0.0.5 | FBX | aarch64 manylinux wheels for cp310–cp313 [V PyPI] | optional pytest |
| **`usd-core` 26.11** | USD | aarch64 `manylinux_2_27/2_28` wheels for **cp311, cp312, cp313, cp314**; `requires_python >=3.11,<3.15` [V PyPI]. Ubuntu 24.04 has Python 3.12; the Pi host has 3.11.2 [V] | optional pytest: `Usd.Stage.Open`, `UsdPhysics` API reads, `usdchecker`-style compliance; skip with a notice when `pxr` is missing. Licence is `LicenseRef-TOST-1.0` [V]: keep it a developer tool, do not ship it |
| tinyusdz 1.0.0 / Python 0.9.4 | USD | abi3 aarch64 wheel for cp311+ [V PyPI]; C++ not in vcpkg [V] | alternative second USD reader; for the USD note |
| MuJoCo 4.2.0 | URDF, MJCF, USD | PyPI lists only `mujoco-4.2.0-py3-none-any.whl` and an sdist for 4.2.0 [V]; where the native library comes from on aarch64 was **not verified** | not for the default suite: it also needs OBJ/STL meshes, and its URDF reader does no schema check ("mis-typed attribute names are silently ignored") [V] |
| `urdf-usd-converter` 0.4.0 | URDF → USD | pure-Python wheel, `<3.14,>=3.10` [V]; alpha per note 06 [R] | useful as an *oracle to compare against by hand*, not as a test dependency |

Rule for optional validators, matching the repository's hooks: a missing tool prints a visible
`SKIPPED: <tool> not found` and the test is reported as skipped, never as passed.

### 6.3 What is not testable here

- Whether Maya, Houdini or Blender import the FBX with the intended joint orients and units.
- Whether Isaac Sim / PhysX / Newton accept the USD and agree on the joint sign convention.
- Rendering equivalence of materials.

These need the applications. The suite should say so in its README rather than imply coverage.

## Counter-indications and limits, in one place

- The model is a tree plus free bodies. USD files with loops or FBX files with constraints lose
  them.
- FBX carries no physics: FBX → URDF is only complete for files written by this tool.
- USD physics attributes are single precision.
- 30 origins at gimbal lock: rpy text is not reproducible after any conversion through
  quaternions, only the rotation is.
- 12 non-realisable inertia tensors and placeholder limits travel unchanged into every output; a
  simulator may reject the result even though the conversion is correct.
- assimp is a heavy dependency with an unmeasured build time on the Pi and no way to trim it
  through vcpkg features.
- Jazzy's urdfdom predates URDF 1.1/1.2; output must stay at 1.0 unless asked.

## Dependencies on data the owner has not provided

None of the conclusions above depends on mass, battery, the choice of LattePanda, GPU or network.
Two depend on choices rather than data: which DCC must open the FBX (decides baked Y-up/cm versus
`GlobalSettings`), and which simulator must open the USD (decides attribute names for the
non-native joint properties and settles the joint sign convention).

## Unknowns, and how to settle each

| Unknown | How to verify |
|---|---|
| Sign convention of a `PhysicsRevoluteJoint` angle (frame 1 relative to frame 0?) | load a two-link USD in one simulator (MuJoCo USD on the x86 host, or Isaac/Newton), drive +10°, compare with the URDF in RViz |
| What urdfdom 4.0.2 does with `version="1.1"` | read `urdf_parser/src/model.cpp` at tag 4.0.2 (two minutes) |
| Is system assimp present in the dev image, and does vcpkg's win | `dpkg -l libassimp-dev`; after the first build `grep assimp_DIR build/*/CMakeCache.txt` |
| assimp build time and installed size on the Pi 4 and in the arm64 image | time the vcpkg step once (see benchmarks) |
| Does assimp's FBX exporter write user properties, `PreRotation`, unit settings | read `code/AssetLib/FBX/FBXExporter.cpp`; export a two-node scene with `aiMetadata` and read it back with ufbx |
| Exact FBX property names and flags for limits and user properties | FBX note; verify against a file exported from Maya with ufbx |
| The FBX transform formula against Autodesk's own page | the help site did not render for the fetch tool; open it in a browser |
| Mesh `scale` with negative components (mirroring): accepted by urdfdom? winding? | read `parseMesh` in `link.cpp`; decide to reject or to flip winding |
| Package that ships `check_urdf` on Jazzy | `ros2 pkg executables urdfdom` / `dpkg -S check_urdf` in the container |
| MuJoCo 4.2.0 on aarch64 | `pip download mujoco==4.2.0 --no-deps` on the Pi and inspect; read the 4.2 changelog on packaging |
| Any URDF successor proposal | search ROS Discourse for "URDF" in the last 12 months; the single search made here found none |
| Whether `soft_*_limit` defaults changed in urdfdom 6 (#249) | read the PR |

## Proposed micro-benchmarks (not run)

```sh
# 1. Cost of the assimp dependency, in the dev container, cold binary cache
time "$VCPKG_ROOT/vcpkg" install assimp --x-install-root=/tmp/vcpkg_probe
du -sh /tmp/vcpkg_probe

# 2. Mesh read time for the largest file (1.8 MB, 26 239 triangles), once the tool exists
hyperfine --warmup 2 'hexapod_convert --mesh-stats src/hexapod_description/meshes/dae/L_coxa_shape.dae'

# 3. Whole-robot conversion, each direction
hyperfine --warmup 1 \
  'hexapod_convert src/hexapod_description/urdf/Hexapod.urdf -o /tmp/h.usda' \
  'hexapod_convert src/hexapod_description/urdf/Hexapod.urdf -o /tmp/h.fbx'

# 4. Baseline: what urdfdom thinks of the file today
check_urdf src/hexapod_description/urdf/Hexapod.urdf
```

`hexapod_convert` and its flags are placeholders for whatever the tool is finally called.

## Constraints for the other areas

- **Dependencies to add to `vcpkg.json`**: `pugixml` (1.16 at the pinned baseline) and `assimp`
  (6.0.4 at the pinned baseline; 6.0.6 needs a baseline bump). `eigen3` is already there. `ufbx`
  is not in vcpkg: `FetchContent`, pinned to `v0.25.0`, test-only unless the FBX note makes it the
  reader. Nothing new from apt.
- **Do not link the vcpkg `urdfdom`** (3.1.1, TinyXML 1). The ROS `urdf` package is a test-only
  dependency through `package.xml`.
- **USD writer**: stage `upAxis = "Z"`, `metersPerUnit = 1`, `kilogramsPerUnit = 1`; links and
  joints in separate scopes; names mangled with the original kept; no scale on body prims.
- **FBX writer**: rotation order XYZ, `PreRotation` = joint origin, `Lcl Rotation` = joint
  variable; unit and up-axis strategy to be chosen by the FBX note.
- **URDF output** stays at version 1.0 by default for Jazzy.
- Python validators (`usd-core`) need Python 3.11–3.14; both the container (3.12) and the Pi host
  (3.11) qualify.

## Sources

All consulted 2026-12-25.

| URL | What was taken | Level |
|---|---|---|
| https://github.com/ros/urdfdom (clone at `5c261d6`, tag 6.0.2): `urdf_parser/src/model.cpp`, `joint.cpp`, `link.cpp`, `pose.cpp`, `check_urdf.cpp`, `include/urdf_parser/urdf_parser.hpp`, `README.md`, `CHANGELOG.rst`, `xsd/` | parser behaviour, defaults, errors, version handling 1.0–1.2, release dates, no public export, 6-digit printing | V |
| https://github.com/ros/urdfdom/blob/4.0.2/urdf_parser/include/urdf_parser/urdf_parser.h (also tags 5.0.0, 5.0.4, 5.1.0) | `exportURDF` public in 4.0.2/5.0.0, absent from 5.0.4 on | V |
| https://github.com/ros/urdfdom/issues/199, /210, /256, /189 (titles and states via the GitHub search API) | export API status, missing names in export | V (titles only) |
| https://github.com/ros/urdfdom_headers (clone at `d80638a`, tag 3.0.1): `urdf_model/pose.hpp`, `model.hpp` | rpy ↔ quaternion formulas, `initTree`/`initRoot` checks | V |
| https://github.com/ros/urdfdom_headers/issues/108, /104, /103 | open proposals: closed loops, mimic relations, version discovery | V (titles only) |
| https://mirror.umd.edu/roswiki/urdf(2f)XML(2f)joint.html | prose spec of `<joint>`: units, wording on axis normalisation, mimic formula | V (mirror of the ROS wiki) |
| https://github.com/ros/rosdistro/blob/master/jazzy/distribution.yaml | Jazzy versions: urdfdom 4.0.2, urdfdom_headers 1.1.3, urdf 2.10.1, rviz 14.1.25, resource_retriever 3.4.4, geometric_shapes 2.3.4 | V |
| https://api.launchpad.net/1.0/ubuntu/+archive/primary (`getPublishedSources`, series noble) | Ubuntu 24.04: assimp 5.3.1+ds-2build1, tinyxml2 10.0.0+dfsg-2, urdfdom 4.0.0-0ubuntu1, pugixml 1.14, tinyobjloader 2.0.0~rc10, meshoptimizer 0.20 | V |
| https://github.com/microsoft/vcpkg `ports/<name>/vcpkg.json` at `aae277acf4e7de287ddb5e208b5316614de6aad7` and at `master`, for assimp, tinyxml2, pugixml, urdfdom, urdfdom-headers, tinyobjloader, meshoptimizer, usd, console-bridge, tinygltf, openfbx; ufbx and tinyusdz absent | versions, dependencies, features, `supports` | V |
| https://github.com/microsoft/vcpkg/blob/master/ports/assimp/portfile.cmake | configure options of the port; USD importer not enabled | V |
| https://github.com/assimp/assimp at `v6.0.6`: `LICENSE`, `CMakeLists.txt`, `code/CMakeLists.txt`, `code/Common/Exporter.cpp`, `include/assimp/config.h.in`, `code/AssetLib/Collada/ColladaLoader.cpp` | licence, importer and exporter lists, USD importer opt-in via tinyusdz, COLLADA up-axis and unit handling, config keys | V |
| https://github.com/ros2/rviz/blob/jazzy/rviz_rendering/src/rviz_rendering/mesh_loader_helpers/assimp_loader.cpp | RViz sets `IGNORE_UP_DIRECTION`, post-process flags | V |
| https://github.com/moveit/geometric_shapes/blob/ros2/src/mesh_operations.cpp and `package.xml` | loads meshes through assimp | V |
| https://github.com/ros/resource_retriever/blob/jazzy/resource_retriever/src/retriever.cpp | `package://` → ament share directory → `file://` → libcurl | V |
| https://github.com/ament/ament_index (`jazzy`): `ament_index_cpp/src/get_search_paths.cpp`, `get_resource.cpp`, `get_package_share_directory.cpp` | `AMENT_PREFIX_PATH`, `share/ament_index/resource_index/` layout | V |
| https://github.com/ros2/tinyxml2_vendor/blob/jazzy/CMakeLists.txt | the vendor package only finds the system tinyxml2 | V |
| https://github.com/leethomason/tinyxml2 (`tinyxml2.h` at 11.0.0) | comment/unknown/declaration nodes, whitespace modes, `GetLineNum` | V |
| https://github.com/zeux/pugixml (`src/pugixml.hpp` at v1.16) | `parse_default` excludes comments; `parse_full` | V |
| https://github.com/PixarAnimationStudios/OpenUSD/blob/v26.11.1/pxr/usd/usdPhysics/schema.usda | exact attribute types, defaults, sentinels and units for MassAPI, joints, limits, drives, mesh collision | V |
| https://openusd.org/release/api/usd_physics_page_front.html | joint frames, world attachment, articulation root rules, units, mass precedence | V (summarised by the fetch tool) |
| https://raw.githubusercontent.com/ufbx/ufbx/v0.25.0/ufbx.h and `ufbx.c`; `README.md`, `LICENSE` | rotation order XYZ = Z·Y·X, FBX transform chain, `UnitScaleFactor`, read-only, licence, version | V |
| https://ufbx.github.io/elements/nodes/ | space conversion options, typical centimetre unit | V (summarised) |
| https://help.autodesk.com/view/FBX/2020/ENU/?guid=FBX_Developer_Help_nodes_and_scene_graph_fbx_nodes_computing_transformation_matrix_html | **could not be read** (page renders by script) | — |
| https://github.com/google-deepmind/mujoco at `4.2.0`: `doc/modeling.rst` (URDF extensions), `src/xml/xml_urdf.cc`, `doc/XMLreference.rst` | URDF loader scope, joint types, multiple-parent error, mesh formats msh/obj/stl, no schema check | V |
| https://pypi.org/pypi/usd-core/json, /mujoco/json, /ufbx/json, /tinyusdz/json, /usd-exchange/json, /urdf-usd-converter/json | wheel availability per Python and architecture, licences | V |
| GitHub API `repos/<owner>/<repo>` and `/releases/latest` for urdfdom, urdfdom_headers, tinyxml2, pugixml, assimp, tinyobjloader, meshoptimizer, ufbx, tinyusdz, mujoco, OpenUSD, urdf_parser_py | last push, latest tag, licence id, archived state | V |
| https://github.com/ros-infrastructure/rep (directory listing) | no REP on the URDF format found | V (listing only) |
| `src/hexapod_description/urdf/Hexapod.urdf`, `meshes/dae/*.dae`, `vcpkg.json`, `vcpkg-configuration.json` in this repository | section 0, the pinned baseline | V |
