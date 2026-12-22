# Scene graph identity and type renames

**Status: design for implementation, not a description of shipped behavior.**
This is the handoff for two changes: separate scene identity from serialization
numbering, and rename the two scene base classes. For these topics this document
supersedes the older proposals in `asset-object-graph-design.md` and
`serialization-redesign.md`. Paths below are relative to `Pulsar/`.

## 1. Identity and references

An asset may reference another asset's **root**, never an arbitrary object in
that asset. Consequently a number used to resolve a reference inside one saved
object graph does not have to survive the next save. Prefab matching does need
stable identities, but only for scene elements. Put those identities on nodes
and components, not on every engine object.

| Identifier | Scope and owner | Meaning |
| --- | --- | --- |
| `ObjectHandle` | Runtime object registry | Live object identity. Never write it as a persistent identity. |
| `AssetGuid` | Asset system, stored in `.pmeta` | Identifies an independent asset and resolves to its root. |
| `SerializationId` | One serialized graph, shared by its `.pmeta` and `.passet` | Temporary numeric key for object records and local references. |
| `Guid` | One `SceneGraphElement` in its `SceneGraph` | Stable identity of this node or component, including before first save. |
| `TemplateSourceGuid` | An element within a particular template instance | The corresponding element's `Guid` in the **source** graph, or empty if unlinked. |

The last two values are scene data, not pointer encodings. Do not introduce a
global element registry, a file ID hint on `ObjectBase` or `ManagedPointer`, or
another pointer type. An element does not become independently persistent.

### Stable scene identity

- Give `SceneGraphElement` two `guid_t` members, suggested names `m_guid` and
  `m_templateSourceGuid`. Both nodes and components, including transforms, use
  the same implementation. Expose read access, not an ordinary editable field.
- Generate a nonempty element GUID on creation. Restore saved GUIDs on load.
  Require uniqueness across **all nodes and components of the same graph**.
  Reject duplicate or empty identities in migrated data before publishing the
  graph. Never silently change an existing identity to fix a bad source link.
- Rename, reparent, reorder and save do not change either identity. A new
  component on an instance has its own GUID and no source until explicitly
  associated with a template element.
- Keep the template asset reference and instance roots in
  `TemplateInstanceInfo`. Resolve a match in the context of that instance and
  source prefab, not by searching the destination graph for a source GUID.
  A missing source is unresolved, not permission to match by name or position.

| Operation | Element GUID | Template source GUID |
| --- | --- | --- |
| Create a new element | Fresh | Empty |
| Save and reopen | Preserve | Preserve |
| Instantiate a linked prefab | Fresh for every copied element | Immediate source element's own GUID |
| Duplicate into the same graph | Fresh for every copy | Preserve only if copying a linked instance with its instance record; otherwise clear |
| Unpack a linked instance | Preserve | Clear recursively on nodes **and components**; remove the instance record |
| Copy a whole graph for PIE | May preserve in a separate graph | Preserve existing links; do not create a new prefab link |
| Restore a deletion via structural undo | Restore original if available | Restore original link and instance context |

Use the source-to-copy remap to apply these rules before observers or
`PostLoad` see the finished copy. Do not put an unconditional GUID regeneration
in `PostLoad`: loading, cloning and instantiating are different operations.
Ordinary object undo does not depend on asset files or serialization numbers.

### Example: two instances, one source

For brevity the letters below stand for full GUIDs. Both instances refer to
the same prefab asset. Numbers are local to the file in that row.

| Graph | Record number | Element | Own GUID | Source GUID |
| --- | ---: | --- | --- | --- |
| Player prefab | 2 | Player node | A | — |
| Player prefab | 3 | Camera component | B | — |
| Main scene, instance 1 | 10 | Player node | C | A |
| Main scene, instance 1 | 11 | Camera component | D | B |
| Main scene, instance 2 | 20 | Player node | E | A |
| Main scene, instance 2 | 21 | Camera component | F | B |

The first camera's owner reference is the number `10`, not GUID `C`. An
override to the first camera identifies source `B` **within instance 1**.
Renumbering record 3 in the prefab cannot change that match. Neither instance
can use the source GUID as a general cross-asset pointer.

### Serialization changes

Keep the existing split between metadata, state and bulk data. Suggested
`.passet` fragment for the first camera, with unrelated fields omitted:

```json
{
  "Guid": "dddddddddddddddddddddddddddddddd",
  "TemplateSourceGuid": "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb",
  "Node": 10
}
```

- Keep `RootObject` and the `Objects` maps in both files. Use one numbering
  pass for both; `.pmeta` holds type/name, `.passet` holds state. The writer
  can start at 1 with the root and allocate positive integers in deterministic
  traversal order. Reserve 0 as invalid. Read the declared root, not a
  hard-coded index. A number may change between snapshots.
- A reference is a local number, an external root's asset GUID string, or
  null. Both pointer types follow the same rules. Preserve the existing
  cross-scene restriction. Do not silently embed an ordinary unresolved
  nonpersistent reference. Explicit embedding determines inclusion, not
  ownership. Preserve shared references, back-references and forward references.
- Build the temporary object table per operation. On load, create the complete
  graph before reading fields and retain objects until references are wired and
  `PostLoad` has run. Drop the table afterwards. The in-memory copy path may
  still use handles for remapping; never persist those handles.
- Replace the stable `AssetLocalId` contract with a serialization-local
  `SerializationId`. Remove the previous-table reuse and maximum-ID scan in
  `GraphReferences`. Do not use snapshot numbers for prefab matching, undo,
  editor selection or any other long-lived identity.

### Before removing the long-lived object table

The current table has consumers unrelated to reference decoding. Move them
first, then remove `Asset::m_objects` and its persistent lookup API.

| Current consumer | Required replacement |
| --- | --- |
| `NodeCollection::CombineFrom` | Use the copy remap to pair **every** copied node and component with its source. Today only nodes receive a numeric source ID. Distinguish plain merge from linked instantiation. |
| `PersistentManager::GetContainingAssets`, editor dirty tracking and promotion to an independent asset | Track non-owning membership by runtime handle, not serialization number. One embedded object may belong to multiple saved graphs. Publish membership on successful load/save, replace stale entries, remove on unregister, and preserve prior membership on failure. Keep the existing owner-graph shortcut for scene elements. |
| `Asset::FindRootObjectData`, `ShaderHotReloadWatcher` | Validate the loaded root against the asset GUID and root object. Check that the current metadata and data agree on `RootObject`, then read that record without consulting a previous save's table. |
| `Asset::CreateObjects`, `DeserializeObjects`, `CommitSave` | Keep lookup tables in the load/save operation. Commit only the resulting metadata, membership and bulk changes after success. |

Preserve root-only persistence, immediate `CreateAsset`, and the existing
three-file save transaction. Do not change bulk IDs or the `.pbulk` format.

## 2. Type and API renames

These are **renames**, not additional layers. A scene graph is the common
base of scenes and prefabs, not a new persistence container.

```text
ObjectBase
  SceneGraph
    Scene
    Prefab
  SceneGraphElement
    Node
    Component
      TransformComponent, ...
```

| Current name | Target name |
| --- | --- |
| `NodeCollection` | `SceneGraph` |
| `Assets/NodeCollection.h`, `Assets/NodeCollection.cpp` | `Assets/SceneGraph.h`, `Assets/SceneGraph.cpp` |
| `SceneObject`, `SceneObject.h` | `SceneGraphElement`, `SceneGraphElement.h` |
| `GetOwnerNodeCollection()`, `m_ownerCollection` | `GetOwnerSceneGraph()`, `m_ownerSceneGraph` |
| `GetTemplateLocalId()`, `ClearTemplateLocalId()` | `GetTemplateSourceGuid()`, `ClearTemplateSourceGuid()` |
| `SceneObjectDragInfo` and scene-object-specific helpers | `SceneGraphElementDragInfo` and corresponding graph-element names |

Update forward declarations, includes, reflection type names and base types,
pointer aliases, casts, World APIs, serialization checks, editor inspectors,
drag/drop producers and consumers, importers and project code. Keep `Scene`,
`Prefab`, `Node` and `Component` as concrete type names. Do not globally
replace the words "object" or "collection" in unrelated code. A C++ rename
does not itself require renaming the serialized `Collection` reference.

Preserve existing lifetime semantics: the graph owns nodes via `RCPtr`, nodes
own components via `RCPtr`, hierarchy and back-references are non-owning.
Neither GUID grants ownership. Do not change World unload policy, add a GC,
implement a full override/undo system, or redesign scene loading in this task.

## 3. Migration and delivery

Recommended review units:

1. Rename the types and their callers; keep file contents unchanged in this step.
2. Introduce element identities, save/load and copy rules, and migrate existing
   data **before discarding the old numeric source mappings**.
3. Decouple dirty tracking and shader root lookup, then make numbering temporary.
4. Regenerate the build files if needed after source moves. Build `PulsarEd`
   and `ProjectEd` in Debug and run the checks below.

### One-time data conversion

Migrate assets in place rather than adding compatibility readers. Work on a
copy first. Inventory all packages, including ignored local project assets.

1. Read each old metadata/data pair. Record a mapping from
   `(AssetGuid, old local ID)` to a new element GUID for every node and
   component. Preserve valid GUIDs on reruns. Do not assign element GUIDs to
   roots or ordinary embedded resources.
2. For each instance, use its `Template` asset GUID and roots to resolve the
   old numeric `TemplateSource` **against the source prefab's old table**.
   Convert that value to `TemplateSourceGuid`. Inspect both the explicit node
   field and the reflected component field `m_templateLocalId`. Write identity
   fields once: nodes use custom serialization, components also walk reflection.
3. If component links were never saved, reconstruct only verified matches on
   an already matched node. Report ambiguous, missing or conflicting pairs
   for review; never silently pair repeated component types by array position.
   Leave genuinely instance-added elements unlinked.
4. Validate all links before replacing any source tables. Remove obsolete
   numeric source fields. Preserve asset GUIDs, external references, tags and
   bulk payloads. Keep a migration report for any unresolved cases.

**Local example, not a repository dependency:** in the inspected workspace,
`Packages/Project/Assets/ZZZ/zzz.passet` uses the prefab
`Model/Avatar_Female_Size02_Alice_UIPrefab` (asset GUID
`f923c242d6eba74bae663247e24f38c2`). Scene record `10` has
`TemplateSource: 400`: look up **prefab** record `400`, not scene record
`400`. All 282 numeric links resolved to distinct source nodes. The 293
components on those nodes had matching type lists and no repeated type per
node. Verify again on the recipient's data. `Packages/Project/` is ignored
by Git; provide the migration tool or instructions, not just local edits.

### Acceptance checks

- Create nodes and multiple same-type components before first save. Check
  nonempty, unique GUIDs, then rename, reorder, reparent, save and reload.
  Verify stable identities even after deliberately changing record numbers.
- Instantiate one prefab twice. Check distinct destination GUIDs, identical
  source GUIDs for corresponding elements, and correct remapping of local
  pointers. Unpack one instance; the other remains linked.
- Exercise plain duplication, PIE and structural restore separately. Verify
  a failed copy/load leaves no published partial graph. Reject duplicate
  element GUIDs and illegal cross-graph references.
- Round-trip a shared embedded profile, a weak back-reference and an external
  material. Verify dirty propagation to all containing assets, including
  after failed save, successful removal and promotion to an independent asset.
- Verify shader hot reload after renumbering. Check the property panel shows
  the new GUIDs and drag/drop still works. Check both tracked and local
  packages for stale type names, includes, reflected fields and numeric links.
