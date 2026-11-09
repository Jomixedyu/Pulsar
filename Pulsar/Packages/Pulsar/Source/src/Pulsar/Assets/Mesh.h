#pragma once
#include <Pulsar/Asset.h>
#include <Pulsar/IGPUResource.h>

namespace pulsar
{
    class Mesh : public ObjectBase, public IGPUResource
    {
        CORELIB_DEF_TYPE(AssemblyObject_pulsar, pulsar::Mesh, ObjectBase);
    public:
        virtual size_t GetVertexCount() = 0;
    };
}
