#include <sstream>
#include "Assets/SkinnedMesh.h"

#include <CoreLib.Serialization/ReadWriteArchiveValue.h>
#include <Pulsar/Rendering/MeshProxy.h>
#include <Pulsar/Application.h>
#include <Pulsar/Rendering/RenderThread.h>

#include "EngineMath.h"
#include <Pulsar/Asset.h>

namespace pulsar
{
    void SkinnedMesh::OnDestroy()
    {
        base::OnDestroy();
        DestroyGPUResource();
    }

    // -----------------------------------------------------------------------
    // SkinnedMeshSection::BuildInterleavedVertices
    // -----------------------------------------------------------------------
    array_list<SkinnedMeshVertex> SkinnedMeshSection::BuildInterleavedVertices() const
    {
        const size_t vertCount = Positions.size();
        array_list<SkinnedMeshVertex> result(vertCount);

        for (size_t i = 0; i < vertCount; i++)
        {
            SkinnedMeshVertex& v = result[i];
            v.Position = Positions[i];
            v.Normal   = Normals.empty()  ? Vector3f{0, 1, 0}          : Normals[i];
            v.Tangent  = Tangents.empty() ? Vector4f{1, 0, 0, 1}       : Tangents[i];
            v.Color    = Colors.empty()   ? Color4b{255, 255, 255, 255} : Colors[i];

            for (uint8_t uvIdx = 0; uvIdx < NumTexCoords && uvIdx < STATICMESH_MAX_TEXTURE_COORDS; uvIdx++)
                v.TexCoords[uvIdx] = TexCoords[uvIdx][i];

            if (!BoneIndices.empty())
            {
                v.BoneIndices[0] = static_cast<uint8_t>(BoneIndices[i][0]);
                v.BoneIndices[1] = static_cast<uint8_t>(BoneIndices[i][1]);
                v.BoneIndices[2] = static_cast<uint8_t>(BoneIndices[i][2]);
                v.BoneIndices[3] = static_cast<uint8_t>(BoneIndices[i][3]);
                v.BoneWeights[0] = BoneWeights[i][0];
                v.BoneWeights[1] = BoneWeights[i][1];
                v.BoneWeights[2] = BoneWeights[i][2];
                v.BoneWeights[3] = BoneWeights[i][3];
            }
        }
        return result;
    }

    // -----------------------------------------------------------------------
    // Serialization helper for SkinnedMeshSection
    // -----------------------------------------------------------------------
    std::iostream& ReadWriteStream(std::iostream& stream, bool isWrite, SkinnedMeshSection& data)
    {
        sser::ReadWriteStream(stream, isWrite, data.NumTexCoords);
        sser::ReadWriteStream(stream, isWrite, data.Positions);
        sser::ReadWriteStream(stream, isWrite, data.Normals);
        sser::ReadWriteStream(stream, isWrite, data.Tangents);
        sser::ReadWriteStream(stream, isWrite, data.Colors);
        sser::ReadWriteStream(stream, isWrite, data.TexCoords);
        sser::ReadWriteStream(stream, isWrite, data.Indices);
        sser::ReadWriteStream(stream, isWrite, data.MaterialIndex);

        // BoneIndices / BoneWeights 手动展开（sser vector 模板无法推导 std::array<T,N>）
        uint32_t vertCount = static_cast<uint32_t>(data.Positions.size());
        if (!isWrite)
        {
            data.BoneIndices.resize(vertCount);
            data.BoneWeights.resize(vertCount);
        }
        for (uint32_t vi = 0; vi < vertCount; ++vi)
            for (uint32_t bi = 0; bi < SKINNEDMESH_MAX_BONE_INFLUENCES; ++bi)
                sser::ReadWriteStream(stream, isWrite, data.BoneIndices[vi][bi]);
        for (uint32_t vi = 0; vi < vertCount; ++vi)
            for (uint32_t bi = 0; bi < SKINNEDMESH_MAX_BONE_INFLUENCES; ++bi)
                sser::ReadWriteStream(stream, isWrite, data.BoneWeights[vi][bi]);
        return stream;
    }

    // -----------------------------------------------------------------------
    // Vertex layout
    // -----------------------------------------------------------------------
    static gfx::GFXVertexLayoutDescription _GetSkinnedVertexLayout()
    {
        gfx::GFXVertexLayoutDescription layout;
        layout.BindingPoint = 0;
        layout.Stride = sizeof(SkinnedMeshVertex);

        layout.Attributes.push_back({(int)EngineInputSemantic::POSITION,  offsetof(SkinnedMeshVertex, Position), gfx::GFXVertexInputDataFormat::R32G32B32_SFloat});
        layout.Attributes.push_back({(int)EngineInputSemantic::NORMAL,    offsetof(SkinnedMeshVertex, Normal), gfx::GFXVertexInputDataFormat::R32G32B32_SFloat});
        layout.Attributes.push_back({(int)EngineInputSemantic::TANGENT,   offsetof(SkinnedMeshVertex, Tangent), gfx::GFXVertexInputDataFormat::R32G32B32A32_SFloat});
        layout.Attributes.push_back({(int)EngineInputSemantic::COLOR,     offsetof(SkinnedMeshVertex, Color), gfx::GFXVertexInputDataFormat::R8G8B8A8_UNorm});

        layout.Attributes.push_back({(int)EngineInputSemantic::TEXCOORD0 + 0, (uint32_t)offsetof(SkinnedMeshVertex, TexCoords[0]), gfx::GFXVertexInputDataFormat::R32G32_SFloat});
        layout.Attributes.push_back({(int)EngineInputSemantic::TEXCOORD0 + 1, (uint32_t)offsetof(SkinnedMeshVertex, TexCoords[1]), gfx::GFXVertexInputDataFormat::R32G32_SFloat});
        layout.Attributes.push_back({(int)EngineInputSemantic::TEXCOORD0 + 2, (uint32_t)offsetof(SkinnedMeshVertex, TexCoords[2]), gfx::GFXVertexInputDataFormat::R32G32_SFloat});
        layout.Attributes.push_back({(int)EngineInputSemantic::TEXCOORD0 + 3, (uint32_t)offsetof(SkinnedMeshVertex, TexCoords[3]), gfx::GFXVertexInputDataFormat::R32G32_SFloat});
        layout.Attributes.push_back({(int)EngineInputSemantic::TEXCOORD0 + 4, (uint32_t)offsetof(SkinnedMeshVertex, TexCoords[4]), gfx::GFXVertexInputDataFormat::R32G32_SFloat});
        layout.Attributes.push_back({(int)EngineInputSemantic::TEXCOORD0 + 5, (uint32_t)offsetof(SkinnedMeshVertex, TexCoords[5]), gfx::GFXVertexInputDataFormat::R32G32_SFloat});
        layout.Attributes.push_back({(int)EngineInputSemantic::TEXCOORD0 + 6, (uint32_t)offsetof(SkinnedMeshVertex, TexCoords[6]), gfx::GFXVertexInputDataFormat::R32G32_SFloat});
        layout.Attributes.push_back({(int)EngineInputSemantic::TEXCOORD0 + 7, (uint32_t)offsetof(SkinnedMeshVertex, TexCoords[7]), gfx::GFXVertexInputDataFormat::R32G32_SFloat});

        layout.Attributes.push_back({(int)EngineInputSemantic::BLENDINDICES, offsetof(SkinnedMeshVertex, BoneIndices), gfx::GFXVertexInputDataFormat::R8G8B8A8_UInt});
        layout.Attributes.push_back({(int)EngineInputSemantic::BLENDWEIGHT,  offsetof(SkinnedMeshVertex, BoneWeights), gfx::GFXVertexInputDataFormat::R32G32B32A32_SFloat});

        return layout;
    }

    gfx::GFXVertexLayoutDescription SkinnedMesh::StaticGetVertexLayout()
    {
        static gfx::GFXVertexLayoutDescription layout = _GetSkinnedVertexLayout();
        return layout;
    }

    // -----------------------------------------------------------------------
    // GPU Resource
    // -----------------------------------------------------------------------
    bool SkinnedMesh::EnsureGPUResource()
    {
        if (m_isCreatedResource) return true;
        m_isCreatedResource = true;

        m_proxy = std::make_shared<rendering::MeshProxy>();
        auto proxy = m_proxy;
        auto sections = rendering::BuildMeshProxySections<SkinnedMeshSection, SkinnedMeshVertex>(m_sections);
        Application::GetRenderThread()->EnqueueUpdate_AnyThread(
            [proxy = std::move(proxy), sections = std::move(sections)](gfx::GFXResourceRegistry*) mutable
            {
                proxy->Init(std::move(sections));
            });
        return true;
    }

    void SkinnedMesh::DestroyGPUResource()
    {
        if (!m_isCreatedResource) return;
        m_isCreatedResource = false;
        if (auto proxy = std::move(m_proxy))
        {
            Application::GetRenderThread()->EnqueueDestroy_AnyThread(
                [proxy = std::move(proxy)](gfx::GFXResourceRegistry*) mutable
                {
                    proxy->Release();
                });
        }
    }    bool SkinnedMesh::IsCreatedGPUResource() const { return m_isCreatedResource; }

    // -----------------------------------------------------------------------
    // Serialize  （v2: SkeletonSerialize 以 GUID 引用方式存储）
    // -----------------------------------------------------------------------
    void SkinnedMesh::Serialize(ser::Archive& s)
    {
        base::Serialize(s);
        ser::ArchiveField(s, "Skeleton", m_skeleton);
        ser::ArchiveField(s, "MaterialNames", m_materialNames);
        // vertex data: packed binary, carried by the blob channel
        ser::ArchiveBlobHandle sectionsBlob;
        std::vector<uint8_t> packed;
        if (s.IsWriting())
        {
            std::stringstream ss;
            sser::ReadWriteStream(ss, true, m_sections);
            packed.assign(std::istreambuf_iterator<char>(ss), std::istreambuf_iterator<char>{});
            if (!WriteBlobData(GetAssetGuid(), packed.data(), packed.size(), sectionsBlob))
            {
                s.Fail();
                return;
            }
        }
        const bool sectionsAccepted = ser::ArchiveField(s, "Sections", sectionsBlob);
        if (s.IsReading() && sectionsAccepted)
        {
            if (ReadBlobData(sectionsBlob, packed))
            {
                array_list<SkinnedMeshSection> sections;
                std::stringstream ss;
                ss.write(reinterpret_cast<const char*>(packed.data()), static_cast<std::streamsize>(packed.size()));
                sser::ReadWriteStream(ss, false, sections);
                m_sections = std::move(sections);
            }
        }
    }

    // -----------------------------------------------------------------------
    // StaticCreate
    // -----------------------------------------------------------------------
    ObjectPtr<SkinnedMesh> SkinnedMesh::StaticCreate(
        string_view                      name,
        ObjectPtr<Skeleton>                  skeleton,
        array_list<SkinnedMeshSection>&& sections,
        array_list<string>&&             materialNames)
    {
        auto self = NewAssetObject<SkinnedMesh>();
        self->SetIndexName(name);
        self->m_skeleton      = skeleton;
        self->m_sections      = std::move(sections);
        self->m_materialNames = std::move(materialNames);
        return self;
    }

    void SkinnedMesh::CollectObjectReferences(array_list<ObjectHandle>& references) const
    {
        base::CollectObjectReferences(references);
        if (m_skeleton)
            references.push_back(m_skeleton.GetHandle());
    }

    SkinnedMesh::~SkinnedMesh() = default;

} // namespace pulsar
