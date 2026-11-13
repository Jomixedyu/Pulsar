
#include <Pulsar/Prefab.h>
#include <Pulsar/Node.h>

namespace pulsar
{

    ObjectPtr<Prefab> Prefab::StaticCreate(string_view name)
    {
        auto self = NewAsset<Prefab>();
        self->SetName(name);

        return self;
    }
} // namespace pulsar
