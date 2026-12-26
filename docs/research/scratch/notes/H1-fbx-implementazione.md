# H1 — FBX: what an implementer needs (reader, writer, transforms, custom properties)

Consulted on **25 December 2026**. Scope: the FBX leg of a C++20 command-line converter between
URDF, USD and FBX for an 18-joint hexapod. This note does not repeat
`docs/research/06-formati-conversione.md`; it corrects two of its statements (see "Corrections").

Marks: **[V]** read on the primary source (code, official documentation, or a file produced by the
Autodesk plug-in); **[R]** reported by a third party, not confirmed; **[S]** my estimate or
inference. Nothing was installed, compiled or executed apart from one 20-line arithmetic check of
the footer algorithm (section 1.5).

How the evidence was gathered: source files were read from GitHub at the head of the default
branch on the day of consultation — Blender `main` (`scripts/addons_core/io_scene_fbx/`,
`source/blender/io/fbx/`), ufbx `main` (header version 0.25.0), ufbx_write `main` (header version
0.6.0), assimp `master` (after v6.0.6). Two ASCII FBX files exported by Maya 2025 (FBX plug-in
2020.3.6), kept in the ufbx test data, were read as ground truth for what Maya writes.

## Corrections to what was already written

| Earlier statement | What the sources say |
| --- | --- |
| "ufbx: read only, nothing writes FBX without the SDK" | A companion writer exists: **`bqqbarbhg/ufbx_write`**, same author, MIT or public domain, work in progress, last push 21/12/2026 [V]. See section 5. |
| "FBX carries no limits, masses or collisions: nothing to convert" | True for the standard schema, but FBX carries **user-defined properties** on any node, Maya exports and re-imports them, and ufbx and Blender read them [V]. That is a workable side channel for URDF joint data (section 3.6). It is our convention, not a standard: no other tool will understand it. |
| "Blender does not import ASCII FBX" | Only the legacy Python importer refuses it. The default importer since 4.5 is C++ on ufbx and reads ASCII [V] (section 2). |

---

## 1. Binary layout, versions 7400 and 7500

Everything is **little-endian**, no alignment, no padding inside records. [V: Blender blog spec;
Blender `encode_bin.py`/`parse_fbx.py`]

### 1.1 File header — 27 bytes

| Offset | Size | Content |
| --- | --- | --- |
| 0 | 21 | `Kaydara FBX Binary` + two spaces (0x20 0x20) + 0x00 |
| 21 | 2 | 0x1A 0x00 |
| 23 | 4 | `uint32` version: 7400, 7500, 7700 … |

Blender writes exactly `b'Kaydara FBX Binary\x20\x20\x00\x1a\x00'` then `pack('<I', version)` [V].
ufbx only compares the first 23 bytes minus the last (`"Kaydara FBX Binary  \x00\x1a"`) [V];
assimp only the first 18 characters [V].

The 2013 blog says a "full node record with empty name" follows the header. **No writer does that**:
Blender, assimp and ufbx_write emit the top-level nodes directly, then one null record [V]. Follow
the writers.

### 1.2 Node record

| Field | < 7500 | ≥ 7500 | Meaning |
| --- | --- | --- | --- |
| `EndOffset` | `uint32` | `uint64` | **Absolute** file offset of the first byte after this record (after its children and its sentinel) |
| `NumProperties` | `uint32` | `uint64` | Number of values in the property tuple |
| `PropertyListLen` | `uint32` | `uint64` | Byte length of all property records (type byte included) |
| `NameLen` | `uint8` | `uint8` | Length of the name, < 256 |
| `Name` | `NameLen` bytes | same | ASCII, not terminated |
| properties | `PropertyListLen` bytes | same | See 1.3 |
| nested records | variable | variable | Present if bytes remain before `EndOffset` |
| null record | 13 zero bytes | 25 zero bytes | Terminates a nested list |

[V: Blender `_ELEM_META_FORMAT = '<3I'` / `'<3Q'`, sentinel `= META_SIZE + 1`; assimp
`is64bits = version >= 7500`; ufbx_write `null_size = version >= 7500 ? 25 : 13`.] All three
fields widen together at 7500; the name length stays one byte.

**Null-record (sentinel) rules**, as Blender writes them [V, `_calc_offsets_children`]:

1. A node with at least one nested node: children, then one null record.
2. A node with **no properties and no children** that is not the last child of its parent: one
   null record (this is how `References: {}` is distinguished from a bare key).
3. `AnimationStack` and `AnimationLayer`: always a null record, even with no children ("awful
   exceptions" in Blender's words).
4. A node with properties and no children (`P`, `C`, `Version`, …): no null record.
5. After the last top-level node: one null record, then the footer.

ufbx_write is simpler: every node it opens as a scope gets a null record on close [V]. Readers
accept both: a reader checks whether bytes remain before `EndOffset`, and Blender's legacy reader
additionally requires that the last 13/25 bytes of a non-empty scope are all zero [V]. The writer
must compute every `EndOffset` before writing (two passes, or back-patching).

### 1.3 Property records

One type byte, then the payload.

| Code | Payload | Notes |
| --- | --- | --- |
| `Y` | `int16` | |
| `C` | 1 byte, bool in the LSB | ASCII `T`/`Y`/`N` flags such as `Shading` |
| `I` | `int32` | Also carries `bool` and `enum` values inside `P` records |
| `F` | `float32` | |
| `D` | `float64` | |
| `L` | `int64` | Object ids, KTime |
| `S` | `uint32` length + bytes | Not terminated; **may contain 0x00** (used by object names) |
| `R` | `uint32` length + bytes | Raw blob |
| `f` `d` `l` `i` `b` | array header + data | `float32`, `float64`, `int64`, `int32`, 1-byte bool |
| `c` | array header + data | Byte array; in Blender's reader table, not in the 2013 spec [V] |
| `Z`, `B` | 1 byte | In Blender's reader table only; not needed by a writer [V] |

Array header:

| Field | Type | Meaning |
| --- | --- | --- |
| `ArrayLength` | `uint32` | Number of **elements**, not bytes |
| `Encoding` | `uint32` | 0 = raw, 1 = zlib stream (RFC 1950, i.e. deflate with zlib header) |
| `CompressedLength` | `uint32` | Byte length of what follows (raw byte size when `Encoding` is 0) |

These three stay `uint32` in 7500 [V: Blender packs `'<3I'` in both cases]. Blender leaves arrays
of at most 128 bytes raw and compresses the rest with `zlib.compress(data, 1)` [V]. **Compression
is optional**: `Encoding = 0` is valid for any size, ufbx_write has `disable_compression` [V]. A
first writer can skip zlib entirely; the cost is file size only.

### 1.4 Object names and ids in binary

- Name-and-class strings are stored as `Name` + 0x00 0x01 + `Class`, e.g.
  `"L_front_coxa\x00\x01Model"`. In ASCII the same value prints reversed, `"Model::L_front_coxa"`.
  [V: Blender `FBX_NAME_CLASS_SEP = b"\x00\x01"`, `fbx_name_class(name, cls)`; assimp
  `FBX::SEPARATOR`.]
- Object ids are arbitrary unique non-zero `int64` (`L`). Id **0 is the scene root**; a top-level
  model is connected to 0 [V: Maya file `C: "OO",<model>,0`]. Maya uses pointer-like values,
  Blender hashes a key, assimp counts: nothing reads meaning into the value [V/S].

### 1.5 Footer

After the top-level null record:

| # | Size | Content |
| --- | --- | --- |
| 1 | 16 | Footer id, derived from `CreationTime` (below) |
| 2 | 1–16 | Zero padding up to the next multiple of 16; a full 16 when already aligned |
| 3 | 4 | Zero ("some unknown value in < 7000 files") |
| 4 | 4 | `uint32` version, repeated |
| 5 | 120 | Zero |
| 6 | 16 | Fixed: `f8 5a 8c 6a de f5 d9 7e ec e9 0c e3 75 8f 29 0b` |

This is the order of ufbx_write and assimp [V]. **Blender writes items 3 and 2 swapped** (4 zero
bytes, then padding) [V], so the amount of padding differs between the two families and neither is
rejected in practice [R]. The Rust crate `fbxcel` parses "padding, unknown field, version, zeroes"
and reports `BrokenFbxFooter` otherwise [R, from a search result, source not opened] — the order of
the table above. Use the table.

**The footer id and `FileId` are a keyed XOR of the `CreationTime` string**, not a checksum of the
content. ufbx_write implements it, crediting `hamish-milne/FbxWriter` [V]:

```c
// creation_time = "YYYY-MM-DD HH:MM:SS:mmm"
static const char order[]      = "\x11\x12\x05\x06\x0b\x0c\x08\x09\x14\x15\x00\x01\x02\x03\x0e\x0f";
static const char fileid_key[] = "\x18\xb3\x1a\xea\x86\x24\xfc\xc3\x8e\xc9\x80\x23\x97\x25\xc2\xff";
static const char footer_key[] = "\xfa\xbc\x9b\x09\xd0\xc9\xe4\x67\xb1\x76\xca\x82\x1d\xff\x19\x78";
// FileId:  m[i] = t[order[i]];  m[i] ^= m[i-1] (i = 1..15);  m[i] ^= fileid_key[i]
// Footer:  m[i] = t[order[i]];  m[i] ^= m[i-2] (i = 2..15);  m[i] ^= t[order[i]];
//          m[i] ^= m[i-1] (i = 1..15);  m[i] ^= footer_key[i]
```

Blender and assimp do not compute anything: they force `CreationTime` to
`"1970-01-01 10:00:00:000"` and write two constants, `FileId = 28 b3 2a eb b6 24 cc c2 bf c8 b0 2a
a9 2b fc f1` and footer id `fa bc ab 09 d0 c8 d4 66 b1 76 fb 83 1c f7 26 7e` [V]. **I ran the
ufbx_write algorithm on that timestamp and it reproduces both constants byte for byte** [V, by
computation] — so the algorithm and the constants are the same thing, and a writer may either use
the fixed triple or compute it for the real time.

These three top-level nodes exist in binary only, between `FBXHeaderExtension` and
`GlobalSettings` [V]:

| Node | Property | Value |
| --- | --- | --- |
| `FileId` | `R`, 16 bytes | Derived from `CreationTime` |
| `CreationTime` | `S` | `"YYYY-MM-DD HH:MM:SS:mmm"` |
| `Creator` | `S` | Free text |

### 1.6 Who validates the footer

| Reader | Behaviour | Mark |
| --- | --- | --- |
| Blender legacy Python importer | Stops at the first record whose `EndOffset` is 0. Never reads the footer | [V] `parse_fbx.py` |
| ufbx, hence Blender's default importer since 4.5 | Checks the magic only; the word "footer" does not occur in `ufbx.c` | [V] |
| assimp | "fbx files have a mysterious extra footer which I don't know": stops at the null record | [V] `FBXBinaryTokenizer.cpp` |
| Autodesk FBX SDK, Maya, MotionBuilder | **Not verified.** Blender's source says "fbx has very strict CRC rules, all based on file timestamp", and both Blender and assimp ship the fixed-timestamp triple because it is "a known-working version". An Autodesk forum thread mentions hardening checks that `IMP_RELAXED_FBX_CHECK` disables, without saying which | [R] |

**Answer to "is a hand-written writer with a fixed footer accepted by Maya and Blender?"** Blender:
yes, by construction [V]. Maya: every binary FBX Blender has exported since 2013 carries exactly
that fixed footer and is in daily use in Maya, Unity and Unreal [R] — strong practical evidence,
not a reading of the SDK. It must be confirmed once on the owner's Maya (section "What could not
be verified"). Writing a *consistent* triple (fixed, or computed) is free, so do that and never an
arbitrary one.

---

## 2. ASCII 7.x: who reads it, what to emit

| Application | Reads ASCII | Reads binary | Source |
| --- | --- | --- | --- |
| Maya / FBX SDK | yes | yes | Maya exports both (the two reference files are ASCII 7700) [V]; import of ASCII [R], not re-read today |
| Blender ≥ 4.5, `File > Import > FBX` (`wm.fbx_import`, C++ on ufbx 0.24.0) | **yes**, and binary older than 7.1 | yes | [V] `space_topbar.py`, `extern/ufbx/README.blender`; release notes 4.5 [R via search summary] |
| Blender legacy `import_scene.fbx`, still shipped as "FBX (Legacy)" | **no**: "ASCII FBX files are not supported"; binary < 7100 refused | yes | [V] `import_fbx.py` |
| ufbx | yes | yes | [V] |
| assimp | yes (`Tokenize`) | yes (`TokenizeBinary`) | [V] |

Blender's **exporter** is still the Python one and writes binary 7400 only (`FBX_VERSION = 7400`,
header version 1003) [V].

**Emit binary 7400 by default.** It is what every reader above accepts, including Blender older
than 4.5, and it keeps 32-bit offsets (our files are far below 4 GB). Offer ASCII as a
`--fbx-ascii` debugging output: the node tree is identical, only the serialiser differs, and a
diff-able file is the fastest way to compare our output with a Maya export. Use 7500 only if a
consumer demands it. Avoid ≥ 7700 until needed, because of the KTime opt-in (section 6).

---

## 3. Minimum document for a hierarchy of transforms with meshes

Top-level order, as Maya, Blender and ufbx_write all write it [V]:

```
FBXHeaderExtension, FileId*, CreationTime*, Creator*, GlobalSettings, Documents, References,
Definitions, Objects, Connections, Takes            (* binary only)
```

Which sections a reader truly needs — Maya was **not** tested; the last column is what I would
write:

| Section | ufbx / Blender | Write it? |
| --- | --- | --- |
| `FBXHeaderExtension` | Read for versions and `OtherFlags` | Yes |
| `GlobalSettings` | Defaults assumed when absent | Yes, always — it carries axes and unit |
| `Documents`, `References` | Ignored | Yes, they are ten lines; every exporter has them |
| `Definitions` | Optional; supplies property defaults | Yes, with counts; templates optional [S] |
| `Objects`, `Connections` | Required | Yes |
| `Takes` | Legacy | Empty or omitted when there is no animation [S] |

### 3.1 `FBXHeaderExtension`

```
FBXHeaderVersion: 1003            (I)   Maya 2025 writes 1004 with FBXVersion 7700
FBXVersion: 7400                  (I)
EncryptionType: 0                 (I)   Blender writes it, Maya 2025 ASCII does not
CreationTimeStamp: { Version: 1000, Year, Month, Day, Hour, Minute, Second, Millisecond }  (all I)
Creator: "<tool name and version>"      (S)
SceneInfo: "GlobalInfo\x00\x01SceneInfo", "UserData" {
    Type: "UserData"  Version: 100
    MetaData: { Version: 100, Title, Subject, Author, Keywords, Revision, Comment : "" }
    Properties70: { DocumentUrl, SrcDocumentUrl ("KString","Url"); Original|ApplicationName ... }
}
```

[V: Blender `fbx_header_elements`; Maya file.] `SceneInfo` is where the originating application is
recorded (`Original|ApplicationName`); optional for readers [S].

### 3.2 `GlobalSettings`

`Version: 1000`, then `Properties70`. What Maya 2025 writes for a Y-up, centimetre scene [V]:

```
P: "UpAxis", "int", "Integer", "", 1          P: "UpAxisSign", "int", "Integer", "", 1
P: "FrontAxis", "int", "Integer", "", 2       P: "FrontAxisSign", "int", "Integer", "", 1
P: "CoordAxis", "int", "Integer", "", 0       P: "CoordAxisSign", "int", "Integer", "", 1
P: "OriginalUpAxis", "int", "Integer", "", 1  P: "OriginalUpAxisSign", "int", "Integer", "", 1
P: "UnitScaleFactor", "double", "Number", "", 1
P: "OriginalUnitScaleFactor", "double", "Number", "", 1
P: "TimeMode", "enum", "", "", 11             P: "TimeSpanStart"/"TimeSpanStop", "KTime", "Time", "", ...
```

Axis indices are 0 = X, 1 = Y, 2 = Z. `UnitScaleFactor` is **centimetres per unit**: 1 = cm,
100 = m. ufbx computes `unit_meters = UnitScaleFactor * 0.01` and maps `UpAxis`→up,
`FrontAxis`→front, `CoordAxis`→right [V].

| World | Up | Front | Coord | Source |
| --- | --- | --- | --- | --- |
| Y-up right-handed (Maya default) | (1, +1) | (2, +1) | (0, +1) | [V] Maya file |
| Z-up right-handed (URDF, Blender) | (2, +1) | (1, −1) | (0, +1) | [V] Blender `RIGHT_HAND_AXES[('Z','Y')]`; equals `ufbx_axes_right_handed_z_up` (right +X, up +Z, front −Y) [V]. That Maya's own Z-up export uses the same triple is [S] |

### 3.3 `Documents`, `References`, `Definitions`

```
Documents: { Count: 1
    Document: <id L>, "", "Scene" {
        Properties70: { P: "SourceObject","object","",""   P: "ActiveAnimStackName","KString","","","" }
        RootNode: 0 } }
References: { }
Definitions: { Version: 100  Count: <total objects + 1>
    ObjectType: "GlobalSettings" { Count: 1 }
    ObjectType: "Model"    { Count: n  PropertyTemplate: "FbxNode" { Properties70: {...} } }
    ObjectType: "Geometry" { Count: n  PropertyTemplate: "FbxMesh" { Properties70: {...} } }
    ObjectType: "NodeAttribute" { Count: n  PropertyTemplate: "FbxNull" {...} } }
```

[V: Maya file; Blender `fbx_documents_elements`, `fbx_definitions_elements`.]

A `PropertyTemplate` lists the default of every property of a class; an object then writes only
the values that differ. Two consequences an implementer must not miss:

- **Reading**: a property absent from an object takes the template value, and absent from the
  template takes the SDK default. ufbx does this for you (`ufbx_props.defaults`) [V]. Blender's
  legacy importer notes that user properties cannot live in templates [V].
- **Writing without templates**: readers fall back to SDK defaults [V for ufbx; S for Maya]. The
  default that bites is `RotationActive`: **0 in Maya's `FbxNode` template** [V], treated as
  **1 by ufbx when the property is missing** [V], and **false by Blender's legacy importer when
  missing** [V]. Whenever `PreRotation`, `PostRotation` or a non-XYZ `RotationOrder` is used,
  write `RotationActive = 1` explicitly on the node. Maya itself does [V].

### 3.4 `Objects`

**Model** — one per transform node. Record properties `L id, S "name\0\1Model", S type`, where
type is `"Null"`, `"Mesh"`, `"LimbNode"`, `"Root"`, `"Camera"` or `"Light"`.

What Maya writes for a mesh transform [V]:

```
Model: 1834207267520, "Model::pCube1", "Mesh" {
    Version: 232
    Properties70: {
        P: "RotationActive", "bool", "", "", 1
        P: "InheritType", "enum", "", "", 1
        P: "ScalingMax", "Vector3D", "Vector", "", 0,0,0
        P: "DefaultAttributeIndex", "int", "Integer", "", 0
        P: "Lcl Translation", "Lcl Translation", "", "A", 2,0,0      (only when not default)
    }
    Shading: T            (C)      Blender adds MultiLayer: 0, MultiTake: 0
    Culling: "CullingOff" (S)
}
```

**NodeAttribute** — carries the "kind" of a non-mesh node. Blender writes one for each empty,
`NodeAttribute: id, "name\0\1NodeAttribute", "Null" { TypeFlags: "Null" }` [V]; assimp writes
`Null` models with **no** attribute at all [V]; a Maya mesh transform has none — its `Geometry`
connects straight to the `Model` [V]. For joints see section 6. Whether Maya shows an
attribute-less `"Null"` model as a transform or a locator: not verified.

**Geometry** — `L id, S "name\0\1Geometry", S "Mesh"`. Minimal body, from the Maya file [V]:

```
Vertices: *24 { a: x0,y0,z0, x1,... }                      (d, 3 per control point)
PolygonVertexIndex: *24 { a: 0,1,3,-3, 2,3,5,-5, ... }     (i)
Edges: *12 { ... }                                         (i, optional)
GeometryVersion: 124
LayerElementNormal: 0 {
    Version: 102   Name: ""
    MappingInformationType: "ByPolygonVertex"      | "ByVertice" | "AllSame" | "ByPolygon"
    ReferenceInformationType: "Direct"             | "IndexToDirect"
    Normals: *72 { ... }     (d, 3 per element)    NormalsW optional; NormalsIndex if indexed
}
LayerElementUV: 0 {
    Version: 101   Name: "map1"
    MappingInformationType: "ByPolygonVertex"   ReferenceInformationType: "IndexToDirect"
    UV: *n { ... } (d, 2 per element)           UVIndex: *m { ... } (i)
}
Layer: 0 { Version: 100
    LayerElement: { Type: "LayerElementNormal"  TypedIndex: 0 }
    LayerElement: { Type: "LayerElementUV"      TypedIndex: 0 } }
```

**Negative-last-index convention**: the last index of each polygon is stored as its bitwise
complement, `~i = -(i + 1)`. The quad `0,1,3,2` is `0,1,3,-3` [V]. Polygons may have any vertex
count; triangles from the DAE meshes are `a,b,~c`. Note the spelling `ByVertice`. Blender writes
`Version: 101` for normals, Maya and ufbx_write 102 [V]; both load.

**Material** — optional for a first version; a mesh with no material loads [S].

### 3.5 `Connections`

```
C: "OO", <child id>, <parent id>               object → object
C: "OP", <source id>, <dest id>, "<property>"  object → property of an object
```

Binary: `S, L, L` and a trailing `S` for `OP`. The **first id is the child/source** [V]. What a
static robot needs:

| Connection | Meaning |
| --- | --- |
| `OO` Model → 0 | Root-level node |
| `OO` Model → Model | Parent–child hierarchy |
| `OO` Geometry → Model | The mesh of that node |
| `OO` NodeAttribute → Model | Its attribute |
| `OO` Material → Model | Material slot, in order |

### 3.6 `Properties70` and user-defined properties

`P` record: `S name, S type, S subtype, S flags, values…` [V]. ASCII ↔ binary value types: `int`,
`bool`, `enum` → `I`; `double`, `Number` → `D`; `KTime` → `L`; strings → `S`; vectors → three `D`.

| Property | type | subtype | flags | values |
| --- | --- | --- | --- | --- |
| `Lcl Translation` | `Lcl Translation` | `""` | `A` | D D D |
| `Lcl Rotation` | `Lcl Rotation` | `""` | `A` | D D D, **degrees** |
| `Lcl Scaling` | `Lcl Scaling` | `""` | `A` | D D D |
| `RotationOrder` | `enum` | `""` | `""` | I: 0 XYZ, 1 XZY, 2 YZX, 3 YXZ, 4 ZXY, 5 ZYX, 6 SphericXYZ |
| `PreRotation`, `PostRotation` | `Vector3D` | `Vector` | `""` | D D D, degrees, always XYZ order |
| `RotationPivot`, `RotationOffset`, `ScalingPivot`, `ScalingOffset` | `Vector3D` | `Vector` | `""` | D D D |
| `RotationActive` | `bool` | `""` | `""` | I |
| `InheritType` | `enum` | `""` | `""` | I: 0 RrSs, 1 RSrs, 2 Rrs |
| `Visibility` | `Visibility` | `""` | `A` | D |
| `UnitScaleFactor` | `double` | `Number` | `""` | D |
| `TimeSpanStart` | `KTime` | `Time` | `""` | L |

[V: Maya `FbxNode` template; Blender `FBX_PROPERTIES_DEFINITIONS`; ufbx enums for the orders and
inherit modes.] Flag letters: `A` animatable, `+` animated, `U` user-defined, `H` hidden, `L<n>`
locked components, `M<n>` muted components [V: ufbx parser, ufbx_write emitter].

**How Maya exports "extra attributes"** — verbatim from a Maya 2025 export [V]:

```
P: "User_Vector",        "Vector",  "", "A+U", 0.1,0.2,0.3
P: "User_Int_Bounded",   "Integer", "", "A+U", 4,1,10            value, min, max
P: "User_Int_Unbounded", "Integer", "", "A+U", 1,1,1             unbounded: min = max = value
P: "User_Float_Bounded", "Number",  "", "A+U", 0.4,0,1           value, min, max
P: "User_String",        "KString", "", "U",   "Hello"
P: "User_Bool",          "Bool",    "", "A+U", 1
P: "User_Enum",          "Enum",    "", "A+U", 1, "ValueA~ValueB~ValueC"
```

So: capitalised type names `Integer`/`Number`/`Bool`/`Enum` with an empty subtype, min and max
after the value, `U` in the flags. In that file the keyable attributes were also animated, which
is where `+` comes from; a second Maya file has a non-animated `lockInfluenceWeights` with `A+U`
as well [V], so Maya appears to write `A+U` for any keyable user attribute [S].

Who reads them:

| Reader | Rule | Types kept |
| --- | --- | --- |
| ufbx | `prop.flags & UFBX_PROP_FLAG_USER_DEFINED` when the flags contain `U`; type from the type string (`Number`/`double`/`Float` → number, `Integer`/`int`/`Enum` → integer, `Bool`/`bool` → boolean, `KString` → string, `Vector`/`Vector3D` → vector) [V] | value, and `value_str` for enum labels; **min and max are not exposed** [S: `ufbx_prop` has four reals, the third field is not documented as a limit] |
| Blender default importer | Only props with `UFBX_PROP_FLAG_USER_DEFINED` become custom properties [V] | bool, int, number, string, vector |
| Blender legacy importer | `b'U' in props[3]`, reads `props[4]` (ignores min/max) [V] | Vector, Vector3D, Color, Integer/int, KString, Number/double, Float, Bool, Enum |
| Blender exporter | Writes `KString`, `int`/`Integer`, `double`/`Number`, `Vector` — all with flags `A+U`, "customprops always need those flags, see T69554" [V] | |
| assimp importer | Every property it did not consume becomes `aiNode::mMetaData`, typed [V] | bool, int, uint64, float, string, vec3 |
| assimp exporter | Writes `mMetaData` back as `P` records with **empty flags** — not marked `U` [V] | So an assimp round trip silently demotes user properties: Blender and ufbx no longer see them as custom |

**Recommended encoding for URDF data** [S, to be validated in Maya]:

- Prefix every name: `urdf_joint_type`, `urdf_axis`, `urdf_limit_lower`, `urdf_limit_upper`,
  `urdf_limit_effort`, `urdf_limit_velocity`, `urdf_mass`, `urdf_inertia_diag`,
  `urdf_inertia_offdiag`, `urdf_origin_xyz`, `urdf_origin_rpy`, `urdf_schema` (version integer on
  the root). Maya attribute names cannot contain `:` or `.`; Blender's importer sanitises names.
- Scalars as `"Number","","A+U", v, v, v`; vectors as `"Vector","","A+U", x,y,z`; strings as
  `"KString","","U","revolute"`; integers as `"Integer","","A+U", v, v, v`.
- A six-component inertia does not fit one vector: use two vectors, or six scalars.
- Store **radians and metres exactly as in the URDF** in these properties, whatever unit and axis
  conversion the visible transforms go through. The reader then restores the URDF from the
  properties and uses the transforms only as a consistency check — that is what makes the round
  trip bit-exact.
- Put joint data on the node that represents the joint (section 6), link data (mass, inertia) on
  the node of the child link.

Maya limitation worth knowing: the FBX plug-in exports "extra attributes" of supported types on
transforms; whether it re-creates every one of them on import with the same type is [R] and is
the first thing to test.

---

## 4. Transform model

### 4.1 Local transform

Autodesk's formula, identical in the SDK and in Maya [V, FBX Developer Help]:

```
WorldTransform = ParentWorldTransform * T * Roff * Rp * Rpre * R * Rpost^-1 * Rp^-1 * Soff * Sp * S * Sp^-1
V' = WorldTransform * V          (column vectors: scale first, then rotate, then translate)
```

| Term | Property | Note |
| --- | --- | --- |
| T | `Lcl Translation` | |
| Roff, Rp | `RotationOffset`, `RotationPivot` | |
| Rpre | `PreRotation` | Euler XYZ, degrees. Maya's `jointOrient` |
| R | `Lcl Rotation` | Euler in `RotationOrder`, degrees |
| Rpost⁻¹ | `PostRotation` | **Inverted** after conversion from Euler. The 2011 documentation omitted the inverse, a known error [R]; ufbx inverts [V] |
| Soff, Sp, S | `ScalingOffset`, `ScalingPivot`, `Lcl Scaling` | |

Geometric transforms (`GeometricTranslation/Rotation/Scaling`) apply to the node's attribute only
and are **not inherited** by children [V]. Maya does not write them for ordinary objects; do not
emit them.

`Rpre`, `Rpost` and `RotationOrder` take effect only when `RotationActive` is true and
`RotationSpaceForLimitOnly` is false; otherwise the rotation is plain XYZ [V: ufbx
`use_rotation_space`; Blender legacy `is_rot_act`].

### 4.2 Euler order

"For the default rotation order of XYZ, **R = Rz · Ry · Rx**" [V, Autodesk]. The name lists the
axes in order of application to the vector: X first, Z last. ufbx's generated quaternion for XYZ
is algebraically `qz · qy · qx` [V, checked against the code]. Angles are **degrees** in the file.

This is exactly URDF's `rpy` (fixed-axis roll about X, pitch about Y, yaw about Z, i.e.
`Rz(yaw) · Ry(pitch) · Rx(roll)`) [R for the URDF side: standard definition, not re-read today].
So a URDF `<origin rpy="r p y">` maps to FBX Euler XYZ `(deg(r), deg(p), deg(y))` with **no
re-decomposition**, hence no gimbal or branch ambiguity.

### 4.3 Units and axes

- The SDK's implicit unit is the **centimetre**; objects are "always created in the right handed,
  Y-Up axis system" [V, Autodesk]. `GlobalSettings` declares what the file actually uses.
- `FbxAxisSystem::ConvertScene()` and `FbxSystemUnit::ConvertScene()` "do not change the vertex
  values of meshes, and only affect node transforms and animations" — they adjust the root nodes
  (pre-rotation, scale) [V]. That is what Maya does on import when the file's axes or unit differ
  from the scene's: expect a rotated and/or scaled top node [S for the exact Maya result].

**Converting URDF (Z-up, metres, right-handed) without baking errors.** Two modes, both worth
having:

| Mode | What is written | Numeric loss | When |
| --- | --- | --- | --- |
| **Declare** (default) | Data exactly as in URDF; `UpAxis=2, FrontAxis=1, FrontAxisSign=-1, CoordAxis=0`, `UnitScaleFactor=100` | None: translations and vertices are copied; only `rpy` goes rad→deg (one rounding, about 1 ulp) | Round trips through our own tool, Blender (Z-up, metres natively), ufbx consumers |
| **Bake for Maya** (`--fbx-space maya`) | Translations and vertices × 100, `UnitScaleFactor=1`; one extra root `Null` carrying `PreRotation = (-90, 0, 0)`, `UpAxis=1` | × 100 in double is exact for most decimal inputs but not all; the root rotation is exact | Riggers who want a clean centimetre, Y-up Maya scene with no scale of 100 on the top node |

Rules that keep it lossless either way:

1. Never bake the axis change into every joint: put it in **one root node**. Children keep their
   URDF-frame values.
2. Never decompose a matrix back into Euler angles when the source already has them.
3. Scale is 1 everywhere; `InheritType = 1` (RSrs), as Maya writes for transforms [V]. Avoid 2
   (Rrs, "segment scale compensate"), which the unit conversion treats specially [V, Autodesk
   note on `eINHERIT_Rrs`].
4. On reading foreign files, let ufbx normalise instead of doing it by hand (section 5.1), and
   read the result from `node->local_transform`, not from raw properties.

---

## 5. Libraries

| Library | Version, date | Licence | vcpkg (`master`, 25/12/2026) | Reads | Writes | arm64 Linux | Verdict |
| --- | --- | --- | --- | --- | --- | --- | --- |
| **ufbx** `ufbx/ufbx` | tag v0.25.0, 13/12/2026; push 23/12/2026; 1481 stars; no GitHub "release" objects, tags only [V] | MIT **or** public domain (Unlicense), reader's choice [V] | **No port** [V] | Binary and ASCII "starting from version 3000" [V, README], also OBJ | No | Yes: one C99 file, no OS code [V/S]; shipped inside Blender on every platform [V] | **Reader of choice** |
| **ufbx_write** `bqqbarbhg/ufbx_write` | header version 0.6.0; push 21/12/2026; created 22/06/2025; 23 stars; 18 open issues; no tags [V] | MIT or public domain [V] | No port [V] | — | Binary and ASCII; nodes, meshes, materials, skin deformers and clusters, bind poses, blend shapes, bones, animation stacks/layers/curves, user properties with min/max, coordinate axes, unit scale [V, API] | Same single-file C99/C++11 design [V] | **Candidate writer**, but "still a work-in-progress, and issues/breaking changes are to be expected" [V, README] |
| **Autodesk FBX SDK** | 2020.3 line; the page shows a "2020.3.12" heading, no dates [R] | Proprietary, free; "subject to the end-user licence agreement that accompanies the software"; text not on the page, **not read** [V for the sentence] | No port [V] | Everything | Everything | **No evidence of a Linux arm64 build.** Platform page: Windows, Linux (GCC), macOS Intel, iOS (ARMv7/ARM64) [V, 2018 page]; forum staff: Linux libraries are built for Intel/AMD and ARM "is not on our current roadmap" [R, undated] | **Rejected**: cannot run on the Pi, cannot be redistributed in an MIT repository, not in vcpkg |
| **assimp** | v6.0.6, 09/11/2026 [V] | BSD-3-Clause (vcpkg records "BSD-2-Clause AND BSD-3-Clause AND ISC AND MIT" for bundled parts) [V] | **Yes**, 6.0.6 on master; **6.0.4#3 at this repository's pinned baseline** (`aae277ac…`, 11/08/2026) [V] | Binary and ASCII; inserts `_$AssimpFbx$_*` helper nodes for pivots unless `preservePivots` is off; unknown properties → `aiMetadata` [V] | Binary **7500** only (`EXPORT_VERSION_INT = 7500`) and ASCII; fixed footer copied from Blender; metadata written without the `U` flag; `GlobalSettings` hard-coded to Y-up, `UnitScaleFactor` 1 unless scene metadata overrides [V] | Yes (builds from source) [S] | Use it for **COLLADA input** if nothing lighter is chosen; **not** for FBX output |
| **OpenFBX** `nem0/OpenFBX` | **Archived**; last commit 19/11/2026 "Mark OpenFBX as abandoned and suggest ufbx" [V] | MIT [V] | Yes, `2024-12-28#1` [V] | Binary and ASCII | No | Yes [S] | **Rejected**: abandoned by its author in favour of ufbx |
| `hamish-milne/FbxWriter` | push 10/2022, 180 stars, no licence file [V] | none stated | — | .NET | .NET | — | Reference only: origin of the footer algorithm |

### 5.1 ufbx — the API that matters

```c
ufbx_load_opts opts = {0};
opts.target_axes        = ufbx_axes_right_handed_z_up;   // right +X, up +Z, front -Y
opts.target_unit_meters = 1.0f;                          // 1 unit = 1 m
opts.space_conversion   = UFBX_SPACE_CONVERSION_ADJUST_TRANSFORMS;
ufbx_error err;
ufbx_scene *scene = ufbx_load_file(path, &opts, &err);   // NULL on failure, err.description
// scene->settings.axes / .unit_meters hold the ORIGINAL values from the file
for (size_t i = 0; i < scene->nodes.count; i++) {
    ufbx_node *n = scene->nodes.data[i];                 // n->is_root, n->parent, n->children
    ufbx_transform t = n->local_transform;               // translation, rotation (quat), scale
    ufbx_matrix   m = n->node_to_parent;                 // or n->node_to_world
    ufbx_prop *p = ufbx_find_prop(&n->props, "urdf_limit_lower");
    if (p && (p->flags & UFBX_PROP_FLAG_USER_DEFINED)) { double v = p->value_real; }
    if (n->mesh) { /* n->mesh->vertices, vertex_indices, faces, vertex_normal, vertex_uv */ }
    if (n->bone) { /* LimbNode */ }
}
ufbx_free_scene(scene);
```

All names above exist in `ufbx.h` 0.25.0 [V]. Details:

- `ufbx_prop`: `name`, `type` (`UFBX_PROP_BOOLEAN/INTEGER/NUMBER/VECTOR/STRING/…`), `flags`,
  `value_str`, `value_int`, `value_real`, `value_vec3`. Helpers `ufbx_find_real`,
  `ufbx_find_vec3`, `ufbx_find_int`, `ufbx_find_bool`, `ufbx_find_string` take a default and so
  **cannot distinguish "absent" from "equal to the default"** — use `ufbx_find_prop` and test for
  `NULL` where absence must be an error, in line with this repository's no-silent-failure rule.
- `ufbx_space_conversion` [V]: `TRANSFORM_ROOT` stores the conversion in the root node;
  `ADJUST_TRANSFORMS` compensates on the top-level nodes via `adjust_pre_rotation` /
  `adjust_pre_scale` (already folded into `local_transform`); `MODIFY_GEOMETRY` also scales the
  vertices. Blender uses `MODIFY_GEOMETRY` when "bake space transform" is on, with
  `pivot_handling = ADJUST_TO_ROTATION_PIVOT` and `geometry_transform_handling = MODIFY_GEOMETRY`
  [V] — a good default set to copy for foreign files. For a file our own tool wrote in Z-up
  metres, every option is a no-op.
- Other options present: `generate_missing_normals`, `ignore_geometry`, `strict`,
  `inherit_mode_handling`, `handedness_conversion_axis`, `node_depth_limit` [V]. Triangulate with
  `ufbx_triangulate_face` [V].
- Integration: not in vcpkg, so under this repository's rule it is a `FetchContent` pinned to the
  tag (`v0.25.0`), one `ufbx.c` compiled **as C** in its own static target. `ufbx_real` is
  `double` unless `UFBX_REAL_IS_FLOAT` is defined [V]. Exclude the file from clang-tidy as vendored code.

### 5.2 Reading: recommendation

**ufbx.** MIT/public domain, one file, reads binary and ASCII from any exporter, resolves
templates, pivots, pre/post rotation, inherit modes, axes and units, and flags user properties.
It is the engine of Blender's importer, so behaviour on odd files is exercised daily. Writing an
own reader would re-implement all of section 4 for no gain.

### 5.3 Writing: library or own writer?

| Option | For | Against |
| --- | --- | --- |
| **ufbx_write** | Real footer algorithm; binary and ASCII from one scene; templates and "redundant FBX structures" generated by `ufbxw_prepare_scene`; user-property types that match Maya's (`UFBXW_PROP_TYPE_USER_NUMBER` writes value, min, max); skin and animation ready for later; deflate optional (`disable_compression`, or the adapters in `extra/ufbxw_zlib.h`, `ufbxw_libdeflate.h`) [V] | Declared work in progress, no tags, API "cleanup" merged three weeks ago, 18 open issues, 23 stars; a blob property path is `assert(0 && "TODO")` [V]. Must be pinned to a commit hash |
| **Own binary writer** | The subset needed (Null/Mesh models, one geometry type, `P`, `C`, fixed footer, raw arrays) is roughly 400–600 lines [S]; no third-party churn; Blender's `encode_bin.py` is a 430-line reference [V] | We own the Maya-compatibility risk: `Definitions`, templates, node attributes. Skin and animation later cost real work |
| assimp exporter | Already in vcpkg | 7500 only, loses the `U` flag, flattens semantics, drags in a large dependency for output |
| FBX SDK | Reference implementation | Not available on arm64 Linux, proprietary |

**Recommendation.** Put FBX output behind a small interface (`FbxSceneWriter` taking the tool's own
neutral scene: nodes, transforms, meshes, typed user properties) and implement it **first with
ufbx_write pinned to a commit**, because it removes the parts most likely to be rejected by Maya
(footer, templates, definitions) and already speaks Maya's user-property dialect. Keep the
interface narrow enough that an own writer of about 500 lines can replace it if the library
breaks or stalls; section 1 and 3 of this note are the specification for that fallback. If the
project prefers zero work-in-progress dependencies from day one, the own writer is a legitimate
first choice — the format subset is small — but then the Maya acceptance test below is mandatory
before anything else is built on it.

Either way: **binary 7400, fixed or computed consistent footer, uncompressed arrays at first.**

---

## 6. Skeletons and animation, briefly

### 6.1 How a DCC rig represents the articulated robot

A Maya joint exports as [V, Maya 2025 file]:

```
NodeAttribute: <idA>, "NodeAttribute::", "LimbNode" {
    Properties70: { P: "Size", "double", "Number", "", 18.39 }
    TypeFlags: "Skeleton" }
Model: <idM>, "Model::joint1", "LimbNode" {
    Version: 232
    Properties70: {
        P: "PreRotation", "Vector3D", "Vector", "", 0,180,0        <- jointOrient
        P: "RotationActive", "bool", "", "", 1
        P: "InheritType", "enum", "", "", 1                         (2 on child joints)
        P: "Lcl Translation", "Lcl Translation", "", "A", 2,0,0
        P: "Lcl Rotation", "Lcl Rotation", "", "A", 0,0,45 } }
C: "OO", <idA>, <idM>          C: "OO", <child joint>, <parent joint>
```

This maps one-to-one onto a URDF joint, which is the main design finding of this note:

| URDF | FBX `LimbNode` |
| --- | --- |
| `<origin xyz>` | `Lcl Translation` (file units) |
| `<origin rpy>` | **`PreRotation`** = degrees of (r, p, y), order XYZ, with `RotationActive = 1` |
| joint variable about `<axis>` | `Lcl Rotation`, zero at rest; for an axis along X/Y/Z it is a single channel, which is what an animator wants to key |
| `<limit lower/upper>` | Optionally the native `RotationMin`/`RotationMax` + `RotationMinX…` booleans (they exist in the `FbxNode` template [V]); **always** the `urdf_limit_*` user properties, which are the authority |
| type, effort, velocity, mass, inertia | User properties only |

For this robot the 18 joint axes should be checked against the URDF: if any `<axis>` is not a
principal axis, either store the motion as a general Euler triple or absorb an extra fixed
rotation into `PreRotation` so that the motion axis becomes principal [S]. Fixed joints and links
without a joint become `Null` nodes; visual meshes hang under the link node as `Mesh` models
carrying the `<visual><origin>`.

Whether to emit `LimbNode` or plain `Null` for the joints is a product choice: `LimbNode` gives
Maya joints (jointOrient preserved, ready for skinning and IK), `Null` gives transforms. Blender
turns a `LimbNode` chain into an armature, which changes rest-pose conventions (bones point along
+Y) [R] — for Blender users `Null` round-trips more faithfully. Make it an option, default `Null`
[S].

Skinning, only if a skinned mesh is ever exported [V, same file]:

```
Deformer: <skin>,    "Deformer::",    "Skin"    { Version: 101  Link_DeformAcuracy: 50  SkinningType: "Linear" }
Deformer: <cluster>, "SubDeformer::", "Cluster" { Version: 100  UserData: "", ""
    Indexes: *n (i)   Weights: *n (d)
    Transform: *16 (d)        mesh-to-bone at bind time
    TransformLink: *16 (d) }  bone world matrix at bind time
Pose: <id>, "Pose::skinCluster1", "BindPose" { Type: "BindPose"  Version: 100  NbPoseNodes: 4
    PoseNode: { Node: <model id>  Matrix: *16 (d) } ... }
C: "OO", <skin>, <geometry>      C: "OO", <cluster>, <skin>      C: "OO", <joint model>, <cluster>
```

A rigid robot does not need it: each link mesh is parented to its link node.

### 6.2 Animation

```
AnimationStack: <s>, "AnimStack::Take 001", "" { Properties70: {
    P: "LocalStart","KTime","Time","",<t0>   P: "LocalStop","KTime","Time","",<t1>
    P: "ReferenceStart" ...                   P: "ReferenceStop" ... } }
AnimationLayer: <l>, "AnimLayer::BaseLayer", "" { }
AnimationCurveNode: <n>, "AnimCurveNode::R", "" { Properties70: {
    P: "d|X","Number","","A",0   P: "d|Y","Number","","A",0   P: "d|Z","Number","","A",0 } }
AnimationCurve: <c>, "AnimCurve::", "" {
    Default: 0   KeyVer: 4009
    KeyTime: *k (l)            KeyValueFloat: *k (f)
    KeyAttrFlags: *m (i)       KeyAttrDataFloat: *4m (f)    KeyAttrRefCount: *m (i) }

C: "OO", <l>, <s>                        layer  -> stack
C: "OO", <n>, <l>                        curve node -> layer
C: "OP", <n>, <model>, "Lcl Rotation"    curve node -> property of the model
C: "OP", <c>, <n>, "d|X"                 curve -> channel of the curve node
Takes: { Current: "Take 001"  Take: "Take 001" { FileName: "Take_001.tak"
         LocalTime: t0,t1  ReferenceTime: t0,t1 } }
```

[V: Maya 2025 file. Blender writes `KeyVer` 4008.] Key attributes are run-length shared:
`KeyAttrRefCount` says how many consecutive keys use each flags/data entry; Maya's default
`24840` is cubic, auto tangent [V, from the file's own comment]. `Lcl Rotation` curves are in
degrees.

**KTime.** 1 second = **46 186 158 000** ticks [V: Blender `FBX_KTIME_V7`, assimp `FBX::SECOND`,
ufbx, ufbx_write `UFBXW_KTIME_SECOND`]; frame 1 at 24 fps is 1 924 423 250, the value in the Maya
file [V]. **Trap**: FBX 7700 introduced a second definition, **141 120 000** ticks per second,
opt-in through `FBXHeaderExtension/OtherFlags/TCDefinition` when `FBXHeaderVersion ≥ 1004`: 127
means the old unit, any other value the new one, and it becomes the default at version 8000 [V:
Blender comments, ufbx reader]. Maya 2025 writes `TCDefinition: 127` [V]. Writing 7400 with header
1003 avoids the question; a reader must honour it — ufbx does.

For joint trajectories later: one `AnimationCurveNode` per animated `Lcl Rotation`, one curve per
moving axis, sampled at the control rate, linear interpolation. User properties flagged `A` can
be animated the same way (`OP` to the property name), which Maya does for keyable extra
attributes [V].

---

## What could not be verified

| Unknown | How to settle it |
| --- | --- |
| Does the FBX SDK / Maya check the footer id against `CreationTime`? | Import three variants of one file in the owner's Maya: correct triple, fixed 1970 triple, garbage footer id. Read the Script Editor for warnings |
| Does Maya accept a file without `Definitions` templates, or without `NodeAttribute` on `Null` models? | Same session: import a minimal file, check node types and values |
| Does Maya re-create our user properties on import with type and value intact (`Number` with min = max = value, `Vector`, `KString`)? Are `A+U` properties without curves fine? | Import, then `listAttr -ud` and `getAttr` on a joint; export again and diff the ASCII |
| Exact Maya result of importing a Z-up, metre file into a Y-up, centimetre scene (rotation and scale on the top node?) | Import the "declare" variant, inspect the top node |
| Maya's own Z-up `GlobalSettings` triple | Export any scene from a Z-up Maya session as ASCII and read it |
| FBX SDK licence text and current platform list | Read the EULA shipped in the installer; the public page shows neither |
| ufbx_write output accepted by Maya for our subset | Covered by the tests above if it is the writer |
| Blender release notes wording for the 4.5 importer | Read on `developer.blender.org`; today the page body was not extracted, the claim rests on the source code [V] and a search summary [R] |
| Whether ufbx exposes user-property min/max | Load `maya_user_props_7700_ascii.fbx` in a test and inspect `value_real_arr` |

## Proposed tests (none executed)

All in the dev container or on a workstation with Maya; nothing here touches the robot.

```sh
# 1. Structural round trip in the tool's own test suite (no DCC needed)
#    write FBX from the repository URDF, read it back with ufbx, compare every joint field
#    exactly (user properties) and every transform within 1e-12
colcon test --packages-select <converter_pkg> && colcon test-result --all --verbose

# 2. Independent reader: Blender headless on x86-64 (bpy wheels are x86-64 only)
blender --background --python-expr "import bpy; bpy.ops.wm.fbx_import(filepath='hexapod.fbx'); \
print([(o.name, dict(o.items())) for o in bpy.data.objects])"

# 3. Maya acceptance (the owner's licence)
mayapy -c "import maya.standalone as s; s.initialize(); import maya.cmds as c; \
c.loadPlugin('fbxmaya'); c.file('hexapod.fbx', i=True, type='FBX'); \
print(c.ls(type='joint')); print(c.listAttr(c.ls(type='joint')[0], ud=True))"
```

A golden-file test should also assert the first 27 bytes, the last 160 bytes (footer) and that
every `EndOffset` lands on a record boundary — a defect there produces files that ufbx forgives
and Maya may not.

## Constraints for the other areas

- **Build**: ufbx (and ufbx_write, if used) are not in vcpkg → `FetchContent` pinned to a tag or
  commit, compiled as C, excluded from clang-tidy. zlib is in the pinned baseline (1.3.2) but is
  not required while arrays are written raw.
- **COLLADA input** is outside FBX: ufbx does not read `.dae`. Whoever owns the mesh path decides
  between assimp (in vcpkg) and converting the meshes once to OBJ/STL.
- **Neutral scene model**: the converter needs one internal representation with joint origin as
  (xyz, rpy) kept in source form, so that FBX `PreRotation` and USD xform ops are both written
  from the original numbers and not from a matrix.
- **Naming**: URDF names (`L_front_coxa_jnt`) are valid FBX and Maya names as they are. The
  mapping to the motor names of `motors.lua` is not recorded in the repository and must not be
  invented by the converter.
- **Arm64**: every recommended component builds on the Pi; the FBX SDK does not exist there.

## Sources

All consulted 25/12/2026.

| URL | What was taken | Mark |
| --- | --- | --- |
| https://code.blender.org/2013/08/fbx-binary-file-format-specification/ | Header, node record, property codes, array header; "footer with unknown contents" | V |
| https://github.com/blender/blender/blob/main/scripts/addons_core/io_scene_fbx/encode_bin.py | Magic, 32/64-bit record header, sentinel rules, fixed `FileId`/footer id, footer layout, zlib threshold | V |
| https://github.com/blender/blender/blob/main/scripts/addons_core/io_scene_fbx/parse_fbx.py | Reader stops at null record; array type table; sentinel check | V |
| https://github.com/blender/blender/blob/main/scripts/addons_core/io_scene_fbx/fbx_utils.py | `FBX_VERSION` 7400, element versions, name/class separator, KTime V7/V8 and `TCDefinition`, property type table, flags, axis table | V |
| https://github.com/blender/blender/blob/main/scripts/addons_core/io_scene_fbx/export_fbx_bin.py | Header extension, GlobalSettings, Documents, Definitions, Model, NodeAttribute, skin, custom property export | V |
| https://github.com/blender/blender/blob/main/scripts/addons_core/io_scene_fbx/import_fbx.py | ASCII refused, < 7100 refused, custom property import, `RotationActive` default | V |
| https://github.com/blender/blender/tree/main/source/blender/io/fbx/importer | C++ importer: ufbx load options, user-property filter | V |
| https://github.com/blender/blender/blob/main/extern/ufbx/README.blender | Bundled ufbx v0.24.0 (06/12/2026), MIT | V |
| https://github.com/blender/blender/blob/main/scripts/startup/bl_ui/space_topbar.py | Import menu uses `wm.fbx_import`; Python one labelled "(Legacy)" | V |
| https://github.com/ufbx/ufbx (`ufbx.h`, `ufbx.c`, `LICENSE`, tags, `data/`) | API, version 0.25.0, licence, transform code, Euler order, flag parsing, type names, KTime logic, axes presets, no footer parsing | V |
| https://github.com/ufbx/ufbx/blob/main/data/maya_user_props_7700_ascii.fbx | Maya 2025 output: header, GlobalSettings, templates, Model, Geometry, user properties, animation, connections, Takes | V |
| https://github.com/ufbx/ufbx/blob/main/data/maya_advanced_skinned_pivot_7700_ascii.fbx | Maya 2025 output: LimbNode, PreRotation, Skin, Cluster, BindPose, connections | V |
| https://github.com/bqqbarbhg/ufbx_write (`README.md`, `ufbx_write.h`, `ufbx_write.c`, `LICENSE`, `extra/`) | Existence, state, licence, API surface, footer algorithm, property emission, save options | V |
| https://github.com/assimp/assimp/tree/master/code/AssetLib/FBX | Exporter version 7500, fixed footer, GlobalSettings, P70 helpers with empty flags, node types; tokenizer ignoring footer; metadata import; pivot helper nodes | V |
| https://github.com/microsoft/vcpkg/tree/master/ports | Ports present: `assimp` 6.0.6, `openfbx`, `usd`, `urdfdom`; absent: `ufbx`, `ufbx-write`, `fbx-sdk` | V |
| https://github.com/microsoft/vcpkg/commit/aae277acf4e7de287ddb5e208b5316614de6aad7 | Repository's pinned baseline (11/08/2026): assimp 6.0.4#3, zlib 1.3.2, miniz 3.1.2, libdeflate 1.25, usd 26.5 | V |
| https://github.com/nem0/OpenFBX | Archived, "abandoned, suggests ufbx", MIT | V |
| https://github.com/hamish-milne/FbxWriter | Origin of the footer algorithm; .NET; no licence | V |
| https://help.autodesk.com/cloudhelp/2018/ENU/FBX-Developer-Help/nodes_and_scene_graph/fbx_nodes/computing_transformation_matrix.html | Transform formula, R = Rz·Ry·Rx for XYZ, geometric transforms | V |
| https://help.autodesk.com/cloudhelp/2018/ENU/FBX-Developer-Help/nodes_and_scene_graph/fbx_scenes/scene_axis_and_unit_conversion.html | Y-up right-handed, centimetres, `ConvertScene` touches transforms only, Rrs caveat | V |
| https://help.autodesk.com/cloudhelp/2018/ENU/FBX-Developer-Help/welcome_to_the_fbx_sdk/platform_requirements.html | Platforms (2018 documentation, may be stale) | V |
| https://aps.autodesk.com/developer/overview/fbx-sdk | 2020.3 line, platforms named without architectures, licence sentence | R (page read through a summariser) |
| https://forums.autodesk.com/t5/fbx-forum/fbx-sdk-on-arm-architecture/m-p/6937720 | Linux libraries are Intel/AMD only; ARM not on the roadmap | R |
| https://developer.blender.org/docs/release_notes/4.5/pipeline_assets_io/ | New ufbx importer in 4.5, ASCII and pre-7.1 binary | R (search summary) |
| https://projects.blender.org/blender/blender-addons/pulls/104561 | 2011 documentation omitted the PostRotation inverse | R |
| https://docs.rs/crate/fbxcel/latest/source/src/low/v7400/fbx_footer.rs | A reader that validates the footer layout | R |
