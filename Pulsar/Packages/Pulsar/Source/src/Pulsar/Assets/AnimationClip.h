#pragma once
#include <Pulsar/Asset.h>
#include <Pulsar/EngineMath.h>

namespace pulsar
{
    // -----------------------------------------------------------------------
    // Keyframe types
    // -----------------------------------------------------------------------
    struct AnimFloatKey    { float Time; float    Value; };
    struct AnimVector3Key  { float Time; Vector3f Value; };
    struct AnimQuatKey     { float Time; Quat4f   Value; };

    // -----------------------------------------------------------------------
    // Track types
    // -----------------------------------------------------------------------
    enum class AnimationTrackType
    {
        Transform,
        Property,
    };

    class AnimationTrack : public Object
    {
        CORELIB_DEF_TYPE(AssemblyObject_pulsar, pulsar::AnimationTrack, Object);
    public:
        AnimationTrackType TrackType = AnimationTrackType::Transform;
        string Name;
        BulkDataId DataId = BulkDataId::create_new();
    };
    CORELIB_DECL_SHORTSPTR(AnimationTrack);

    class TransformAnimationTrack : public AnimationTrack
    {
        CORELIB_DEF_TYPE(AssemblyObject_pulsar, pulsar::TransformAnimationTrack, AnimationTrack);
    public:
        string TargetName;
        array_list<AnimVector3Key> PositionKeys;
        array_list<AnimQuatKey>    RotationKeys;
        array_list<AnimVector3Key> ScaleKeys;
    };
    CORELIB_DECL_SHORTSPTR(TransformAnimationTrack);

    class PropertyAnimationTrack : public AnimationTrack
    {
        CORELIB_DEF_TYPE(AssemblyObject_pulsar, pulsar::PropertyAnimationTrack, AnimationTrack);
    public:
        string ComponentTypeName;  // e.g. "pulsar::CameraComponent"
        string FieldName;          // e.g. "FOV"

        array_list<AnimFloatKey>   FloatKeys;
        array_list<AnimVector3Key> Vector3Keys;
        array_list<AnimQuatKey>    QuatKeys;
    };
    CORELIB_DECL_SHORTSPTR(PropertyAnimationTrack);

    // -----------------------------------------------------------------------
    // AnimationClip asset
    // -----------------------------------------------------------------------
    class AnimationClip : public ObjectBase
    {
        CORELIB_DEF_TYPE(AssemblyObject_pulsar, pulsar::AnimationClip, ObjectBase);
        CORELIB_CLASS_ATTR(new AssetIconAttribute("PulsarEd/Icons/animationclip.png"))
    public:
        using ThisClass = AnimationClip;

        static RCPtr<AnimationClip> StaticCreate(
            string_view name,
            float duration,
            float fps,
            array_list<SPtr<AnimationTrack>>&& tracks);

        float GetDuration() const { return m_duration; }
        float GetFPS()      const { return m_fps; }
        const array_list<SPtr<AnimationTrack>>& GetTracks() const { return m_tracks; }

        SPtr<TransformAnimationTrack> FindTransformTrack(const string& targetName) const;

        void Serialize(SerializeContext& context) override;

    private:
        float m_duration = 0.f;
        float m_fps = 30.f;
        array_list<SPtr<AnimationTrack>> m_tracks;
    };
    DECL_PTR(AnimationClip);

} // namespace pulsar
