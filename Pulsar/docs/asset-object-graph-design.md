# Asset and Object Graph Redesign

> Historical design. For the current identity and reference model, ownership
> rules, and proposed type renames, use [Scene graph identity and type
> renames](scene-graph-identity-handoff.md). Its decisions take precedence
> over conflicting statements below.

## Scope

This document records the agreed model and the implementation boundary. This
refactor does not preserve old source APIs or old asset formats. Existing asset
data is migrated to the current format instead of adding compatibility readers.
These decisions supersede earlier asset proposals in serialization-redesign.md.

## Asset and Object Ownership

- The container is named Asset, to distinguish it from engine package management.
  It has a role similar to UPackage: asset identity and a loaded object graph.
- AssetObject is removed. Material, Texture, NodeCollection and other content
  classes derive from ObjectBase, directly or through their business base class.
- Each Asset has an AssetGuid, a root object and a table of owned objects.
  The root object's type supplies the editor-visible asset type.
- Asset membership expresses ownership and shared lifetime, independently of
  object references. The root object and other members may have no references
  to one another. The Asset owns every member; the root object represents the
  asset rather than owning the other objects through its fields.
- Saving, copying and unloading enumerate every registered member, including
  objects unreachable from the root object or from any other member.
  CollectObjectReferences describes references only; it never defines membership.
- ObjectBase::GetOwnerAsset returns the containing Asset for both its root object and
  embedded objects. An independent runtime object has no owner Asset; there is
  no automatic shared transient container.
- NodeCollection manages scene structure. Nodes and Components are independently
  identifiable members of the same Asset graph. Transform hierarchy, component
  attachment and asset membership are distinct relationships.
- SceneObjectGuid is removed. Persistent objects have an AssetLocalId, stable
  across save and load and unique within their Asset. The current representation
  is a GUID. Runtime ObjectHandle remains a separate identity.
- Asset is exclusively a persistent asset container. There is no nonpersistent
  Asset. Runtime instances and resident scenes use ordinary runtime objects.
- PersistentManager stores ObjectHandle-to-Asset/AssetLocalId registrations only
  for persistent objects. ObjectBase keeps the query APIs without storing either
  the owner pointer or local ID. Runtime objects allocate no persistence record.
  Registrations are removed when an object leaves its Asset or is destroyed.

## Object Creation

NewObject is the single object creation entry point. NewObject<T>() creates a
runtime object with no Asset. NewObject<T>(owner) creates a member of that Asset
and automatically assigns an AssetLocalId. NewObject(type, owner, localId) is the
runtime-type entry point used to restore a saved identity during loading.
A nonempty LocalId requires an owner; duplicate IDs are rejected before creating
the instance.

Creation registers the runtime handle and Asset membership before OnConstruct,
so Node initialization creates its default Component in the same Asset. Root
selection remains explicit through Asset::SetRootObject. Asset manages member
registration, lookup, removal and lifetime but has no CreateObject factory.
NewAsset remains a convenience that creates a container, creates its object via
NewObject, and selects that root. Copying and deserialization use NewObject too.
An OnConstruct exception removes the failed object's runtime and Asset records.

## Persistent State

- OF_Transient is removed in favor of OF_Persistent.
- Only the Asset root object stores OF_Persistent. Embedded objects do not store an
  additional persistence flag; their persistence follows their owner Asset.
- ObjectBase::IsAssetRoot identifies the root object by reading OF_Persistent.
  ObjectBase::IsPersistent uses the root object flag or a persistent owner registration.
  Independent runtime objects return false. An Asset never represents a runtime
  graph with persistence disabled.
- Flags are internal engine state. SetObjectFlags is protected and directly assigns
  the supplied value, without persistence lookup or silently masking bits. Asset
  root object changes and object removal maintain OF_Persistent; callers use business
  APIs rather than manually updating flags.
- Editor helper Nodes are kept outside the Asset object table. Existing OF_NoPack
  helper creation remains an explicit way to create these runtime scene members.
  Saving a scene does not turn editor helper objects into embedded objects.

## References, Embedding and Inline Values

1. A reference records another object's identity without owning that object.
2. An embedded object has its own identity in the containing Asset object table.
3. An inline value writes its contents directly inside the current object.
   Existing SPtr<Object> value serialization remains an example of this case.

Object references can target any object in the same Asset or a different Asset,
including another Asset's embedded objects. The former restriction to external
root objects is removed. Imported models can still produce separate Prefab and
StaticMesh assets; the ability to reference subobjects does not require changing
that import policy.

ObjectPtr<T> is the single ordinary reference type for ObjectBase objects.
RCPtr and SceneObjectPtr are removed. ObjectPtr uses a shared managed control
block for runtime access, without retaining the target object or its Asset.
Neither ObjectPtr nor its control block stores AssetGuid or AssetLocalId. Its
runtime handle remains stable after deletion so an existing reference can report
Missing, without holding onto a persistent identity or reconnecting automatically.

Serialization converts a live persistent target through PersistentManager into
AssetGuid;AssetLocalId, including same-Asset references. Reading resolves against
objects already loaded and registered. An absent or deleted target becomes Null;
there is no unresolved placeholder, deferred resolution, or automatic reload.
Saving such a reference writes Null. Restoring objects and reloading serialized
data can reconstruct references, while old runtime pointers remain Missing.
Ordinary runtime targets have no persistent identity and save as Null.

Plain values, inline objects and internal non-engine resources may continue to
use ordinary C++ ownership types. They are not all converted to ObjectPtr.

## Object Graph Serialization

The asset format contains RootObject and a flat Objects array. Each record stores Id,
$type, Name and Data. Graph ownership is represented by membership in Objects;
object fields describe references and business relationships.

Reading first creates every object and registers its AssetLocalId. A second
pass reads fields and synchronously resolves bulk payloads; PostLoad runs only
after the complete graph is read successfully. Failed reads invoke no PostLoad
callbacks. Graph copies use the same boundary. PostLoad order does not imply a
dependency ordering between callbacks.
This supports forward references and reference cycles inside a graph. Default
Node component creation is suppressed while graph records are being created.

AssetDatabase saves the Asset containing the supplied object. It has no special
NodeCollection traversal. Actual serialized object references are collected in
an object-serialization scope, outside NodeAccessor, to produce direct external asset
dependencies. Only live persistent references contribute dependencies; Missing
references write Null. Runtime fields that were not serialized do not add metadata
dependencies. CollectObjectReferences, returning ObjectHandles, remains the
runtime object-reference collection API.

Whole-Asset duplication and copying into an existing Asset share the same
CopyObjectGraph operation. Copies receive fresh runtime handles and, when the
destination is an Asset, fresh local IDs. A complete source-to-copy table restores
internal references; references to objects outside the copied graph stay external. In-memory graph copying remaps runtime
handles in an internal serialization scope, so it also works for runtime objects
without local IDs. These temporary handles are never written to asset files.
Prefab expansion uses that generic copy operation, including embedded objects
other than Nodes and Components. Runtime scene copies are not wrapped in Assets;
NodeCollection manages the copied objects' lifetime. Nodes and Components stay
owned by the scene structure and their Nodes respectively. A separate runtime
extra-object list owns only the remaining embedded objects; it does not duplicate
the Node or Component lists. Persistent extra objects stay owned by their Asset.
The current Prefab representation stores expanded objects and the template and
instance-root links; overrides and source reconciliation remain future work.

## Lifetime Boundary

Asset owns and unloads its entire object table. Ordinary ObjectPtr references do
not hold an Asset resident. In particular, Node and Component references do not
prevent explicit scene unloading. Removing a root object through the runtime object
manager unloads its Asset rather than leaving the remaining graph orphaned.

This refactor does not implement an automatic asset residency collector. The
runtime asset manager owns loaded containers until explicit unload or shutdown.
A Material's Texture therefore remains loaded until explicit unload, but automatic
unloading of unused assets is not implemented in this step. Runtime reference
collection is available for the subsequent residency policy. That policy must
preserve Material-to-Texture retention, avoid same-Asset self-retention and reject
cycles of strong Asset dependencies. These lifetime rules must not require a
caller to choose a different pointer type for each field assignment.

## Undo and DOM

Undo is an independent action framework. Custom actions implement Undo and Redo;
ValueDiff may be one action implementation. Object creation, deletion and
ownership changes may need dedicated actions or snapshots. Applying a tree diff
alone does not synchronize live objects. The current Undo framework is not yet
integrated with object editing or graph snapshots.

Value owns the structured DOM. NodeAccessor supplies directional access without
owning the root. Numeric reading is tolerant when the value is representable.
ObjectBase::Serialize receives one SerializeContext with named Node and Bulk
capabilities. Engine services and bulk behavior are absent from the core DOM.
A backend-independent transfer interface remains separate design work.

## Bulk Data and File Transactions

- pulsar::BulkData is a shared data-block object, not ObjectBase and not a
  jxcorlib boxed value. Its identity is independent of AssetLocalId. Generic
  in-memory byte buffers remain vector<uint8_t>; NodeAccessor treats them as arrays.
- BulkDataManager creates memory-only blocks and resolves asset-local
  BulkDataId references. Objects explicitly call
  SerializeContext::BulkField to serialize a string ID or Null. Null and a valid zero-byte block are
  different states. Field names are not block identities.
- Each Asset owns a BulkDataManager. One .pbulk contains all blocks referenced
  by serialization of every object in the asset, including disconnected graph
  members. Repeated references to the same block produce one stored payload.
- The current .pbulk layout is little-endian: eight-byte magic PBULK001,
  uint64 entry count, then entries containing a 16-byte ID, uint64 absolute
  offset, and uint64 byte size, followed by payload bytes. Index loading
  validates identities, bounds and overlapping payload ranges.
- BulkData exposes scoped Read and Modify access plus whole-buffer Replace.
  Reads synchronously load bytes when needed. Access scopes pin memory; writes
  exclude readers. Modified or unsaved data cannot be unloaded. A successful
  asset save establishes a current reloadable source. There is no disk-write
  operation on BulkData and no asynchronous or concurrent-access guarantee.
- Temporary objects use memory-only BulkData without an Asset. Adopting an
  object into an Asset and saving it establishes its backing store. Keeping a
  BulkData reference does not keep its containing Asset or ObjectBase alive.
- Texture no longer implements IGPUResource. PostLoad schedules creation through
  UpdateRenderResource; FromNativeData and creation/edit APIs schedule updates
  for generated data. Consumers read stable proxies and do not call Ensure.
  Textures load source bytes for processing and can release clean source bytes
  after producing an independent upload buffer. Meshes and animation currently
  unpack their bulk bytes synchronously into their existing CPU structures.
- Object graph copying creates SerializeContexts backed by one CopyBulkSerializer
  across source and destination objects. It preserves repeated references with
  fresh block IDs. Asset serialization uses AssetBulkSerializer instead.
  NodeAccessor and Value retain no source data or application state; a bare value
  tree contains IDs only and cannot reconstruct bulk contents by itself.
- Asset saving collects referenced blocks, stages .passet, .pmeta and .pbulk,
  then switches the full set or restores the old files on ordinary failure.
  Bulk storage locations and clean state update only after successful commit.
  Live removed blocks are materialized before their old storage is compacted.
  Rename updates live sources; deletion preserves data held by live references.
- Old BlobManager APIs, .pblob, jxcorlib::Blob, BoxingBlob and the Base64 JSON
  marker are removed. Source asset data is migrated directly; no legacy loader
  or Library layer is introduced. Crash and power-loss recovery are excluded.
- Undo remains object-level. Bulk content changes are excluded for now.

## Remaining Design Work

- Automatic residency, strong dependency cycle validation and editor/Undo roots.
- Object deletion, reassignment and undo restoration of ownership and identities.
- Prefab overrides, nested template provenance and template update reconciliation.
- Connecting Undo actions and ValueDiff to live object graphs.
- Detailed load/save failure policy and transactional application to live state.
