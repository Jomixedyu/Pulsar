# Serialization Design

## DOM Data

`jxcorlib::ser::Value` owns one DOM node. Its type is Null, Int, Unsigned,
Double, Bool, String, Object or Array. Object and Array values own their child
values. A root Value and its descendants form the complete document.

DOM operations have explicit meanings:

```cpp
ser::Value root;
root.SetObject();
root.AddField("Width").Set(int64_t{1024});
const auto* width = root.FindField("Width");
```

`FindField` does not create data. `AddField` requires an Object and returns the
existing or newly added child. `SetObject`, `SetArray`, `Set`, `SetNull`,
`Resize` and `RemoveField` modify the tree. Missing fields are represented by a
null node pointer and remain distinct from a present Null value.

JSON Parse and Stringify convert between JSON text and Value. Engine assets,
object identity and bulk storage have no special representation in this layer.

## Directional Node Access

`NodeAccessor` refers to an existing Value and carries the operation's reading
or writing direction and shared error state. It does not own the document.
The caller must keep the root alive throughout access.

```cpp
ser::Value root;
auto writer = ser::NodeAccessor::CreateWriter(root);
writer.PrepareObject();
ser::Field(writer, "Width", width);

auto reader = ser::NodeAccessor::CreateReader(root);
ser::Field(reader, "Width", width);
```

Field and Element return child accessors sharing the operation's error state.
Access is repeatable and does not consume values. Separate readers have separate
error state. PrepareObject sets the structure when writing and validates it when
reading. PrepareArray does the same for arrays and transfers their element count.
Field access does not silently turn a Null into an Object.

Field selection checks field presence and the parent structure. Value reading
handles type and representable numeric conversions. Missing or mismatched
optional values remain distinct from explicitly reported operation failure.
`Fail` and `HasError` retain the existing explicit error policy.

There is no application context bag, arbitrary service lookup, Asset pointer,
BulkDataManager or bulk remapping state in NodeAccessor or Value.

## Type Extensions

Custom types provide an ADL-visible `ReadWriteValue` overload in their own
namespace. Each type owns its node structure. `ser::Field` selects a child and
calls that overload without qualifying the call, preserving ADL.

```cpp
void ReadWriteValue(ser::NodeAccessor node, DamageRange& value)
{
    if (!node.PrepareObject()) return;
    ser::Field(node, "Minimum", value.Minimum);
    ser::Field(node, "Maximum", value.Maximum);
}
```

Ordinary vectors and reflected lists use arrays. Binary buffers are not inferred
from an array's element type. Reflected inline Object values use their existing
field traversal and polymorphic type metadata. Persistent ObjectPtr references
remain strings or Null, with engine-specific resolution outside the DOM layer.

## Engine Object Serialization

Engine objects use one virtual entry point:

```cpp
void Texture2D::Serialize(SerializeContext& context)
{
    auto node = context.Node;
    ser::Field(node, "Size", m_textureSize);
    context.BulkField("Pixels", m_pixels);
}
```

`pulsar::SerializeContext` explicitly contains a NodeAccessor and a reference to
an engine BulkSerializer. `At(child)` creates a child context reusing the same
bulk behavior. Derived objects pass the same context to their base class.

BulkSerializer encodes a BulkDataId or Null and delegates registration and
resolution to a concrete behavior:

- AssetBulkSerializer registers written blocks with the asset's BulkDataManager
  and resolves read IDs through that manager, loading the bytes synchronously.
  Missing payloads or read failures fail deserialization.
- CopyBulkSerializer retains source block references and creates independent
  clones with new IDs, preserving repeated references within the copied graph.

A caller may supply another BulkSerializer through its explicit Register and
Resolve operations. Object serialization does not change for that behavior.
No additional Undo, asynchronous or packed-asset implementations are introduced.

Objects are created through NewObject<T>(owner), with a null owner for temporary
objects. Asset loading uses NewObject(type, owner, savedLocalId); registration
precedes OnConstruct and duplicate LocalIds are rejected before allocation.
Asset has no CreateObject factory. Root selection remains a separate operation.

Asset is a storage container rather than an ObjectBase. Its Serialize method
accepts a NodeAccessor, creates the asset bulk behavior and invokes each object
with a SerializeContext. Graph copying uses one CopyBulkSerializer across its
source and destination objects. Both flows own their DOM roots explicitly.

## PostLoad

ObjectBase::PostLoad is the single post-deserialization callback. It replaces
OnAfterDeserialize. Asset loading first creates every object, then reads all
fields and bulk payloads, and only after success invokes PostLoad on all graph
members, including disconnected objects. A failed deserialization invokes no
PostLoad callbacks. Cross-object references point to deserialized objects, but
PostLoad callback order is not a dependency ordering guarantee.

Graph copying uses the same phase boundary: all destination fields and internal
references are restored before any destination PostLoad. Construction and saving
do not invoke PostLoad. Callers deserializing individual objects must invoke it
after successfully completing the read. Shader hot reload follows that rule.

PostLoad performs derived initialization such as restoring observers or material
state. Texture2D::Serialize loads CPU source data without issuing GPU commands.
Texture::PostLoad calls UpdateRenderResource, which queues GPU initialization.
Texture no longer implements IGPUResource. Consumers obtain a proxy or resource
and do not initiate texture creation. Texture2D and generated atlas proxies exist
before PostLoad so a material callback can retain the proxy even if the texture's
callback runs later. Render-thread queue order completes initialization before
rendering consumes the texture.

Texture2D::FromNativeData initiates resource creation for runtime/imported data;
SetCompressedFormat schedules a rebuild when source data exists. Configure the
format before providing pixels to avoid an unnecessary intermediate conversion.
RenderTexture::PostInitializeData establishes dimensions and creates the target.
Generated atlas data updates queue their resource update directly. OnDestroy
releases texture resources through Texture's lifecycle hook. UpdateRenderResource
may be called explicitly by the owning creation/edit flow, not by material,
volume, preview or pool consumers. A headless process without a render thread
keeps CPU data and does not create GPU resources.

Clean source bulk bytes may be released once an independent upload buffer owns
the required data. The rendering operation owns that buffer for as long as
needed. Unsaved or modified source bytes remain resident so they can be saved or
used to rebuild resources.

## Texture Source Data and Editor Settings

Texture2D retains its source image or original pixels in BulkData. GPU-format
conversion creates a separate upload buffer and never overwrites the source.
UpdateRenderResource synchronously reloads source bytes when required, queues the
upload with ownership of that buffer, and attempts to unload clean source bytes.
Modified or unsaved source data stays resident.

Changing the compression format marks pixel data for rebuilding. SetCompressedFormat
also marks that state for programmatic changes. A read or processing failure
preserves the current GPU resource and leaves the rebuild pending for retry.

Filter and address changes update only sampler configuration on the render
thread. They neither reload source bytes nor recreate the GPU image. Descriptor
set cache keys include the sampler configurations as well as resource identities,
so existing materials use the new sampler without mutating an in-flight set.
Sampler filter and address mode are serialized as ordinary Texture2D fields.

## Diff and Undo

`ValueDiff::Compare(before, after)` compares two Value trees directly. Applying a
diff takes a mutable Value, checks the expected state on a temporary clone, and
commits only if the complete operation succeeds. Reverse application restores
the previous state. This does not require a read/write accessor.

Undo is an independent action framework. The DOM stores bulk references, not
bulk payloads. An ID does not contain old versions of mutable bulk bytes. Bulk
content changes remain outside the current Undo scope; no complete Undo
snapshot or bulk-reference lifetime policy is implemented here.

## Bulk Storage and Saving

BulkData belongs to pulsar and is not ObjectBase. It provides scoped Read and
Modify access, Replace, synchronous loading, and Unload. Active accesses pin
memory. Unsaved or modified data cannot be discarded. Temporary objects can use
memory-only blocks without an Asset.

One .pbulk stores blocks referenced by all objects in an asset, including graph
members not referenced by the root. The little-endian format uses PBULK001,
a uint64 entry count, then entries containing a 16-byte ID, uint64 absolute
offset and uint64 size, followed by payload bytes. The index validates IDs,
bounds and overlapping payload ranges.

Saving collects blocks through object serialization, stages .passet, .pmeta
and .pbulk, and switches the complete set or restores previous files on ordinary
I/O failure. Bulk source locations and clean state change only after successful
commit. File replacement preserves live blocks removed from the saved graph.
Rename updates sources; deletion detaches surviving blocks after retaining bytes.
Crash and power-loss recovery are excluded.

The asset object-graph and metadata layout remain unchanged by this API cleanup.
No global BulkDataManager, Library cache, async loading, stream-only backend,
Base64 payload nodes or legacy compatibility aliases are added.
