#include "Assets/AnimatorController.h"
#include <Pulsar/Asset.h>

namespace pulsar
{
    // -----------------------------------------------------------------------
    // 序列化辅助
    // -----------------------------------------------------------------------
    static void ReadWriteValue(ser::NodeAccessor s, AnimatorParam& v)
    {
        ser::Field(s, "Name", v.Name);
        ser::Field(s, "Type", v.Type);
        ser::Field(s, "FloatValue", v.FloatValue);
        ser::Field(s, "IntValue", v.IntValue);
        ser::Field(s, "BoolValue", v.BoolValue);
    }

    static void ReadWriteValue(ser::NodeAccessor s, AnimatorCondition& v)
    {
        ser::Field(s, "ParamName", v.ParamName);
        ser::Field(s, "Op", v.Op);
        ser::Field(s, "Threshold", v.Threshold);
    }

    static void ReadWriteValue(ser::NodeAccessor s, AnimatorTransition& v)
    {
        ser::Field(s, "FromState", v.FromState);
        ser::Field(s, "ToState", v.ToState);
        ser::Field(s, "HasExitTime", v.HasExitTime);
        ser::Field(s, "ExitTime", v.ExitTime);
        ser::Field(s, "Duration", v.Duration);
        ser::Field(s, "Conditions", v.Conditions);
    }

    static void ReadWriteValue(ser::NodeAccessor s, AnimatorState& v)
    {
        ser::Field(s, "Name", v.Name);
        ser::Field(s, "Clip", v.Clip);
        ser::Field(s, "Speed", v.Speed);
        ser::Field(s, "Loop", v.Loop);
    }

    // -----------------------------------------------------------------------
    // AnimatorController
    // -----------------------------------------------------------------------
    RCPtr<AnimatorController> AnimatorController::StaticCreate(string_view name)
    {
        auto self = NewObject<AnimatorController>();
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
    void AnimatorController::Serialize(SerializeContext& context)
    {
        auto node = context.Node;
        ser::Field(node, "DefaultState", m_defaultState);
        ser::Field(node, "Params", m_params);
        ser::Field(node, "Transitions", m_transitions);
        ser::Field(node, "States", m_states);
        if (node.IsReading() && m_defaultState.empty() && !m_states.empty())
            m_defaultState = m_states.front().Name;
    }

    void AnimatorController::CollectObjectReferences(array_list<ObjectHandle>& references) const
    {
        base::CollectObjectReferences(references);
        for (auto& state : m_states)
            if (state.Clip) references.push_back(state.Clip.GetHandle());
    }

} // namespace pulsar
