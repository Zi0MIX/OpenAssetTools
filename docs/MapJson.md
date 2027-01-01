# Map data as json (T4, T5, T6)

The Unlinker can dump the collision map, the path nodes and the entities of a map of World at War (T4), Black Ops (T5)
and Black Ops II (T6). The json files are for inspection and for tools that draw maps. The Linker cannot load them.

```
Unlinker --include-assets clipmap,gameworldsp,gameworldmp,mapents -o "out/?zone?" nazi_zombie_prototype.ff zombie_moon.ff
```

| Asset type                   | Output file                                                      | Contents                       |
|------------------------------|------------------------------------------------------------------|--------------------------------|
| `clipmap`, `clipmap_unused`  | `<map>.d3dbsp.clipmap.json`                                      | Collision                      |
| `gameworldsp`, `gameworldmp` | `<map>.d3dbsp.gameworld_sp.json`, `<map>.d3dbsp.gameworld_mp.json` | Path nodes and their links     |
| `mapents`                    | `<map>.d3dbsp.ents`                                              | Entity string, the game's text |

Files are named after the asset, such as `maps/nazi_zombie_prototype.d3dbsp`. `clipmap` is the type the game calls
`clipmap_pvs`. Zombies maps use `gameworldsp` in T4 and T5, and `gameworldmp` in T6.

The three games use the same keys. Differences are listed [below](#differences-between-the-games).

## Collision map

| Key               | Contents                                                                                                                          |
|-------------------|-----------------------------------------------------------------------------------------------------------------------------------|
| `submodels`       | Brush models with `mins`, `maxs`, `radius` and `leaf`. `*0` is the world, the others are what entities refer to as `"model" "*N"` |
| `planes`          | `normal` and `dist`                                                                                                               |
| `materials`       | `name`, `surfaceFlags` and `contentFlags`                                                                                         |
| `brushes`         | `mins`, `maxs`, `contents`, `sides`, `verts` and the flags of the axial sides                                                     |
| `staticModels`    | Models with collision: `model`, `origin`, `axis`, `scale`, `absmin`, `absmax` and `contents`                                      |
| `verts`           | Vertices of terrain and patches                                                                                                   |
| `triIndices`      | Triangles, three indices into `verts` each                                                                                        |
| `triEdgeWalkable` | For each triangle, whether each of its edges can be walked on                                                                     |
| `partitions`      | Groups of triangles: `triCount` triangles from `firstTri`, whose vertices are the `nuinds` entries of `uinds` from `fuind`        |
| `aabbTrees`       | Bounds tree over the partitions. Entries have either `firstChildIndex` and `childCount`, or a `partitionIndex`                    |
| `nodes`, `leafs`  | BSP tree of the world. A negative child of a node is the leaf `-1 - child`                                                        |
| `leafBrushNodes`  | Trees that list the brushes of leafs and submodels                                                                                |
| `leafBrushes`     | Brush indices that `leafBrushNodes` refer to                                                                                      |

A brush is the intersection of its axis-aligned bounds and the half-spaces `dot(normal, point) <= dist` of its `sides`.
The six axial sides are not part of `sides`, so a box has an empty list. Their flags are in `axialCflags` and
`axialSflags`: the first row is for the sides at `mins`, the second for the sides at `maxs`, in the order x, y, z.

### Finding the geometry of a submodel

Brush models, such as triggers, doors and zone volumes, are in the same lists as the world. To find the brushes of a
submodel, start at the entry `leaf.leafBrushNode` of `leafBrushNodes`:

- If `leafBrushCount` is above 0, the entry is a leaf and `brushes` has the brush indices.
- Otherwise, continue at the entry's own index plus each value of `childOffset`, skipping zeros.
- If `leafBrushCount` is below 0, also continue at the next entry.

Entry 0 means that there are no brushes. Terrain of a submodel is in the `leaf.collAabbCount` entries of `aabbTrees` from
`leaf.firstCollAabbIndex`. A `script_brushmodel` without collision has neither, only its bounds.

To draw only the world, leave out the brushes of every submodel except `*0`. The coordinates of a submodel are relative
to the `origin` of the entity that uses it.

## Game world

Each entry of `nodes` has its `index`, `type` (the name scripts see), `typeId`, `origin`, `angles`, `spawnflags`, the
script fields it has (`targetname`, `target`, `script_noteworthy`, `script_linkname`, `animscript`) and its outgoing
`links`. A link has the index of the target `node` and the `distance` the game stores for it. That is the distance in 3D or
only in x and y, and links across a traversal (`Begin` to `End`) are often much shorter. Links have a direction: the way
back exists only if the other node has a link too.

`nodeTree` is the game's lookup tree. `pathVis` has the visibility bits of each pair of nodes as hex. With N nodes, nodes
`i < j` see each other if bit `j + i * N` is set, and with the game's expanded check if bit `i + (j - 1) * N` is set. Bit
`b` is in byte `b >> 3` under the mask `1 << (b & 7)`.

## Differences between the games

- **T4 brush sides** have no flags of their own. They refer to an entry of `materials` with `material`, and the axial sides
  with `axialMaterials`. `cflags`, `sflags`, `axialCflags` and `axialSflags` are the flags of those materials.
- **`contents` of static models** comes from the model in T4 and T5. It is missing if the model is in another zone.
- **`originalNodeCount`** and the `flags` of links only exist in T6.
- **Node types** differ: the `typeId` of a type is not the same in each game, so compare `type` instead.
