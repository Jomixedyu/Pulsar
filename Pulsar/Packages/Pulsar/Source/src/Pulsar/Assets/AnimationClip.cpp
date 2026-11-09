#include <sstream>
#include "Assets/AnimationClip.h"
#include <CoreLib.Serialization/ReadWriteArchiveValue.h>
#include "EngineMath.h"
#include <Pulsar/Asset.h>

namespace pulsar
{
    // -----------------------------------------------------------------------
    // Serialization helpers
    // -----------------------------------------------------------------------
    static void SerializeAnimFloatKey(std::iostream& s, bool w, AnimFloatKey& k)
    {
        sser::ReadWriteStream(s, w, k.Time);
        sser::ReadWriteStream(s, w, k.Value);
    }
    static void SerializeAnimVector3Key(std::iostream& s, bool w, AnimVector3Key& k)
    {
        sser::ReadWriteStream(s, w, k.Time);
        ReadWriteStream(s, w, k.Value);
    }
    static void SerializeAnimQuatKey(std::iostream& s, bool w, AnimQuatKey& k)
    {
        sser::ReadWriteStream(s, w, k.Time);
        ReadWriteStream(s, w, k.Value);
    }

    template<typename T>
    static void SerializeKeys(std::iostream& s, bool w, array_list<T>& keys, auto&& serFn)
    {
        uint32_t count = static_cast<uint32_t>(keys.size());
        sser::ReadWriteStream(s, w, count);
        if (!w) keys.resize(count);
        for (auto& k : keys) serFn(s, w, k);
    }

    static void SerializeTransformAnimTrack(std::iostream& s, bool w, TransformAnimationTrack& t)
    {
        sser::ReadWriteStream(s, w, t.TargetName);
        SerializeKeys(s, w, t.PositionKeys, SerializeAnimVector3Key);
        SerializeKeys(s, w, t.RotationKeys, SerializeAnimQuatKey);
        SerializeKeys(s, w, t.ScaleKeys,    SerializeAnimVector3Key);
    }

    static void SerializePropertyAnimTrack(std::iostream& s, bool w, PropertyAnimationTrack& t)
    {
        sser::ReadWriteStream(s, w, t.ComponentTypeName);
        sser::ReadWriteStream(s, w, t.FieldName);
        SerializeKeys(s, w, t.FloatKeys,   SerializeAnimFloatKey);
        SerializeKeys(s, w, t.Vector3Keys, SerializeAnimVector3Key);
        SerializeKeys(s, w, t.QuatKeys,    SerializeAnimQuatKey);
    }

    // -----------------------------------------------------------------------
    // AnimationClip
    // -----------------------------------------------------------------------
    ObjectPtr<AnimationClip> AnimationClip::StaticCreate(
        string_view name,
        float duration,
        float fps,
        array_list<SPtr<AnimationTrack>>&& tracks)
    {
        auto self = NewAssetObject<AnimationClip>();
        self->SetIndexName(name);
        self->m_duration = duration;
        self->m_fps      = fps;
        self->m_tracks   = std::move(tracks);
        return self;
    }

    SPtr<TransformAnimationTrack> AnimationClip::FindTransformTrack(const string& targetName) const
    {
        for (auto& t : m_tracks)
        {
            if (t->TrackType == AnimationTrackType::Transform)
            {
                auto transformTrack = sptr_cast<TransformAnimationTrack>(t);
                if (transformTrack && transformTrack->TargetName == targetName)
                    return transformTrack;
            }
        }
        return nullptr;
    }

    void AnimationClip::Serialize(ser::Archive& s)
    {
        base::Serialize(s);
        ser::ArchiveField(s, "Duration", m_duration);
        ser::ArchiveField(s, "FPS", m_fps);
        // clear before touching the array so a missing/invalid "Tracks" node
        // still resets the track list instead of leaving stale tracks behind
        if (s.IsReading())
            m_tracks.clear();
        auto tracks = s.Field("Tracks");
        size_t count = s.IsWriting() ? m_tracks.size() : 0;
        if (tracks.Array(count))
        {
            for (size_t i = 0; i < count; ++i)
            {
                auto item = tracks.Element(i);
                const bool objectValid = item.Object();
                int32_t typeInt = 0;
                std::string name;
                if (s.IsWriting())
                {
                    typeInt = static_cast<int32_t>(m_tracks[i]->TrackType);
                    name = m_tracks[i]->Name;
                }
                bool typeValid = false;
                bool nameValid = false;
                bool dataValid = false;
                ser::ArchiveBlobHandle dataBlob;
                std::vector<uint8_t> packed;
                if (objectValid)
                {
                    typeValid = ser::ArchiveField(item, "Type", typeInt);
                    nameValid = ser::ArchiveField(item, "Name", name);
                    // keyframe payload: bulk float data through the blob channel
                    if (s.IsWriting())
                    {
                        std::stringstream ss;
                        auto& t = m_tracks[i];
                        if (t->TrackType == AnimationTrackType::Transform)
                            SerializeTransformAnimTrack(ss, true, *sptr_cast<TransformAnimationTrack>(t));
                        else
                            SerializePropertyAnimTrack(ss, true, *sptr_cast<PropertyAnimationTrack>(t));
                        packed.assign(std::istreambuf_iterator<char>(ss), std::istreambuf_iterator<char>{});
                        if (!WriteBlobData(GetAssetGuid(), packed.data(), packed.size(), dataBlob))
                        {
                            s.Fail();
                            return;
                        }
                    }
                    dataValid = ser::ArchiveField(item, "Data", dataBlob);
                }
                if (s.IsReading() && typeValid && nameValid && dataValid)
                {
                    if (ReadBlobData(dataBlob, packed))
                    {
                        const auto trackType = static_cast<AnimationTrackType>(typeInt);
                        std::stringstream ss;
                        ss.write(reinterpret_cast<const char*>(packed.data()), static_cast<std::streamsize>(packed.size()));
                        SPtr<AnimationTrack> track;
                        if (trackType == AnimationTrackType::Transform)
                        {
                            auto t = mksptr(new TransformAnimationTrack());
                            SerializeTransformAnimTrack(ss, false, *t);
                            track = t;
                        }
                        else
                        {
                            auto t = mksptr(new PropertyAnimationTrack());
                            SerializePropertyAnimTrack(ss, false, *t);
                            track = t;
                        }
                        track->TrackType = trackType;
                        track->Name = name;
                        m_tracks.push_back(track);
                    }
                }
            }
        }
    }

} // namespace pulsar
