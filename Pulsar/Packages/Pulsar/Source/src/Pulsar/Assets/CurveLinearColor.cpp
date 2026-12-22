#include "Pulsar/Assets/CurveLinearColor.h"
#include <CoreLib.Serialization/ReadWriteValue.h>


namespace pulsar
{

    CurveLinearColor::CurveLinearColor()
    {

    }

    static void SerializeCollection(ser::NodeAccessor& s, std::string_view name, CurveKeyCollection& collection)
    {
        auto collectionArchive = s.Field(name);
        size_t count = s.IsWriting() ? collection.Keys.size() : 0;
        if (collectionArchive.PrepareArray(count))
        {
            if (s.IsReading())
                collection.Keys.clear();

            for (size_t i = 0; i < count; ++i)
            {
                SPtr<jxcorlib::Object> boxed;
                if (s.IsWriting())
                    boxed = mkbox(collection.Keys[i]);
                else
                    boxed = mksptr(new BoxingCurveKey);

                auto item = collectionArchive.Element(i);
                const bool isValid = item.PrepareObject();
                if (isValid)
                    ser::ReadWriteValue(item, *boxed);

                if (s.IsReading() && isValid)
                {
                    if (auto curveKey = sptr_cast<BoxingCurveKey>(boxed))
                        collection.AddKey(curveKey->get_unboxing_value());
                }
            }
        }
    }
    void CurveLinearColor::Serialize(SerializeContext& context)
    {
        auto node = context.Node;
        auto curves = node.Field("Curves");
        if (curves.PrepareObject())
        {
            SerializeCollection(curves, "R", m_R);
            SerializeCollection(curves, "G", m_G);
            SerializeCollection(curves, "B", m_B);
            SerializeCollection(curves, "A", m_A);
        }
    }

    CurveKeyCollection CurveLinearColor::GetCurveData(size_t index) const
    {
        if (index == 0)
            return m_R;
        if (index == 1)
            return m_G;
        if (index == 2)
            return m_B;
        if (index == 3)
            return m_A;
        return {};
    }

    void CurveLinearColor::SetKeyR(int index, CurveKey r)
    {
        m_R.SetKey(index, r);
    }
    void CurveLinearColor::SetKeyG(int index, CurveKey g)
    {
        m_G.SetKey(index, g);
    }
    void CurveLinearColor::SetKeyB(int index, CurveKey b)
    {
        m_B.SetKey(index, b);
    }
    void CurveLinearColor::SetKeyA(int index, CurveKey a)
    {
        m_A.SetKey(index, a);
    }

    void CurveLinearColor::SetAllColorKey(int index, CurveKey all)
    {
        SetKeyR(index, all);
        SetKeyG(index, all);
        SetKeyB(index, all);
        SetKeyA(index, all);
    }

    CurveKey CurveLinearColor::GetKeyR(int index) const
    {
        return m_R.GetKey(index);
    }
    CurveKey CurveLinearColor::GetKeyG(int index) const
    {
        return m_G.GetKey(index);
    }
    CurveKey CurveLinearColor::GetKeyB(int index) const
    {
        return m_B.GetKey(index);
    }
    CurveKey CurveLinearColor::GetKeyA(int index) const
    {
        return m_A.GetKey(index);
    }

    std::array<CurveKey, 4> CurveLinearColor::GetColorsKey(int index) const
    {
        return std::array<CurveKey, 4>{
            GetKeyR(index),
            GetKeyG(index),
            GetKeyB(index),
            GetKeyA(index),
        };
    }
    void CurveLinearColor::SetColorsKey(int index, const std::array<CurveKey, 4>& colors)
    {
        SetKeyR(index, colors[0]);
        SetKeyG(index, colors[1]);
        SetKeyB(index, colors[2]);
        SetKeyA(index, colors[3]);
    }
    void CurveLinearColor::AddKey(CurveKey key)
    {
        m_R.AddKey(key);
        m_G.AddKey(key);
        m_B.AddKey(key);
        m_A.AddKey(key);
    }

    void CurveLinearColor::ClearKeys()
    {
        m_R.Keys.clear();
        m_G.Keys.clear();
        m_B.Keys.clear();
        m_A.Keys.clear();
    }
    void CurveLinearColor::AddKeyR(CurveKey key)
    {
        m_R.AddKey(key);
    }
    void CurveLinearColor::AddKeyG(CurveKey key)
    {
        m_G.AddKey(key);
    }
    void CurveLinearColor::AddKeyB(CurveKey key)
    {
        m_B.AddKey(key);
    }
    void CurveLinearColor::AddKeyA(CurveKey key)
    {
        m_A.AddKey(key);
    }

    Color4f CurveLinearColor::SampleColor(float t) const
    {
        Color4f color;
        color.r = m_R.Sample(t);
        color.g = m_G.Sample(t);
        color.b = m_B.Sample(t);
        color.a = m_A.Sample(t);

        return color;
    }

    void CurveLinearColor::PostEditChange(FieldInfo* info)
    {
        base::PostEditChange(info);
        RuntimeObjectManager::NotifyDependencySource(GetObjectHandle(), DependencyObjectState::Modified);
    }

} // namespace pulsar
