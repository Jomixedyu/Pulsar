#include "Assets/AnimatorController.h"
#include <Pulsar/AssetObject.h>

namespace pulsar
{
    // -----------------------------------------------------------------------
    // 序列化辅助
    // -----------------------------------------------------------------------
    static void ReadWriteArchiveValue(ser::Archive s, AnimatorParam& v)
    {
        ser::ArchiveField(s, "Name", v.Name);
        ser::ArchiveField(s, "Type", v.Type);
        ser::ArchiveField(s, "FloatValue", v.FloatValue);
        ser::ArchiveField(s, "IntValue", v.IntValue);
        ser::ArchiveField(s, "BoolValue", v.BoolValue);
    }

    static void ReadWriteArchiveValue(ser::Archive s, AnimatorCondition& v)
    {
        ser::ArchiveField(s, "ParamName", v.ParamName);
        ser::ArchiveField(s, "Op", v.Op);
        ser::ArchiveField(s, "Threshold", v.Threshold);
    }

    static void ReadWriteArchiveValue(ser::Archive s, AnimatorTransition& v)
    {
        ser::ArchiveField(s, "FromState", v.FromState);
        ser::ArchiveField(s, "ToState", v.ToState);
        ser::ArchiveField(s, "HasExitTime", v.HasExitTime);
        ser::ArchiveField(s, "ExitTime", v.ExitTime);
        ser::ArchiveField(s, "Duration", v.Duration);
        ser::ArchiveField(s, "Conditions", v.Conditions);
    }

    static void ReadWriteArchiveValue(ser::Archive s, AnimatorState& v)
    {
        ser::ArchiveField(s, "Name", v.Name);
        ser::ArchiveField(s, "Clip", v.Clip);
        ser::ArchiveField(s, "Speed", v.Speed);
        ser::ArchiveField(s, "Loop", v.Loop);
    }

    // -----------------------------------------------------------------------
    // AnimatorController
    // -----------------------------------------------------------------------
    ObjectPtr<AnimatorController> AnimatorController::StaticCreate(string_view name)
    {
        auto self = NewAssetObject<AnimatorController>();
        self->SetIndexName(name);
        return self;
    }

    // --- States ---
    void AnimatorController::AddState(AnimatorState state)
    {
        m_states.push_back(std::move(state));
        if (m_defaultState.empty() && !m_states.empty())
            m_defaultState = m_states.front().Name;
    }
    void AnimatorController::RemoveState(const string& name)
    {
        auto it = std::find_if(m_states.begin(), m_states.end(),
            [&](const AnimatorState& s) { return s.Name == name; });
        if (it != m_states.end()) m_states.erase(it);
        if (m_defaultState == name && !m_states.empty())
            m_defaultState = m_states.front().Name;
    }
    const AnimatorState* AnimatorController::FindState(const string& name) const
    {
        for (auto& s : m_states) if (s.Name == name) return &s;
        return nullptr;
    }
    AnimatorState* AnimatorController::FindState(const string& name)
    {
        for (auto& s : m_states) if (s.Name == name) return &s;
        return nullptr;
    }

    // --- Transitions ---
    void AnimatorController::AddTransition(AnimatorTransition transition)
    {
        m_transitions.push_back(std::move(transition));
    }
    void AnimatorController::RemoveTransition(int index)
    {
        if (index >= 0 && index < (int)m_transitions.size())
            m_transitions.erase(m_transitions.begin() + index);
    }

    // --- Parameters ---
    void AnimatorController::AddParam(AnimatorParam param)
    {
        m_params.push_back(std::move(param));
    }
    void AnimatorController::RemoveParam(const string& name)
    {
        auto it = std::find_if(m_params.begin(), m_params.end(),
            [&](const AnimatorParam& p) { return p.Name == name; });
        if (it != m_params.end()) m_params.erase(it);
    }
    const AnimatorParam* AnimatorController::FindParam(const string& name) const
    {
        for (auto& p : m_params) if (p.Name == name) return &p;
        return nullptr;
    }
    AnimatorParam* AnimatorController::FindParam(const string& name)
    {
        for (auto& p : m_params) if (p.Name == name) return &p;
        return nullptr;
    }

    // --- Serialize ---
    void AnimatorController::Serialize(ser::Archive& s)
    {
        base::Serialize(s);
        ser::ArchiveField(s, "DefaultState", m_defaultState);
        ser::ArchiveField(s, "Params", m_params);
        ser::ArchiveField(s, "Transitions", m_transitions);
        ser::ArchiveField(s, "States", m_states);
        if (s.IsReading() && m_defaultState.empty() && !m_states.empty())
            m_defaultState = m_states.front().Name;
    }

    void AnimatorController::CollectObjectReferences(array_list<ObjectHandle>& references) const
    {
        base::CollectObjectReferences(references);
        for (auto& state : m_states)
            if (state.Clip) references.push_back(state.Clip.GetHandle());
    }

} // namespace pulsar
