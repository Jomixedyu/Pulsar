#include "ShaderPropertySheet.h"

#include <CoreLib.Serialization/ReadWriteValue.h>
#include <Pulsar/EngineMath.h>

namespace pulsar
{
    void ReadWriteValue(jxcorlib::ser::NodeAccessor s, ShaderPropertySheet& v)
    {
        size_t count = v.GetAllProperties().size();
        if (s.PrepareArray(count))
        {
            if (s.IsWriting())
            {
                size_t i = 0;
                for (const auto& [name, property] : v.GetAllProperties())
                {
                    auto item = s.Element(i++);
                    item.PrepareObject();
                    std::string nameStr = name;
                    jxcorlib::ser::Field(item, "Name", nameStr);
                    auto type = property.GetType();
                    jxcorlib::ser::Field(item, "Type", type);
                    switch (type)
                    {
                    case ShaderPropertyType::Int:
                    {
                        auto value = property.AsInt();
                        jxcorlib::ser::Field(item, "Value", value);
                        break;
                    }
                    case ShaderPropertyType::Float:
                    {
                        auto value = property.AsFloat();
                        jxcorlib::ser::Field(item, "Value", value);
                        break;
                    }
                    case ShaderPropertyType::Float4:
                    {
                        auto value = property.AsFloat4();
                        jxcorlib::ser::Field(item, "Value", value);
                        break;
                    }
                    case ShaderPropertyType::Texture2D:
                    {
                        auto value = property.AsTexture2D();
                        jxcorlib::ser::Field(item, "Value", value);
                        break;
                    }
                    default:
                        break;
                    }
                }
            }
            else
            {
                for (size_t i = 0; i < count; ++i)
                {
                    auto item = s.Element(i);
                    if (item.PrepareObject())
                    {
                        std::string name;
                        const bool nameValid = jxcorlib::ser::Field(item, "Name", name);
                        ShaderPropertyType type{};
                        const bool typeValid = jxcorlib::ser::Field(item, "Type", type);
                        bool propertyValid = nameValid && typeValid;
                        ShaderPropertyValue property;
                        if (propertyValid)
                        {
                            switch (type)
                            {
                            case ShaderPropertyType::Int:
                            {
                                int value{};
                                propertyValid = jxcorlib::ser::Field(item, "Value", value);
                                if (propertyValid) property.SetValue(value);
                                break;
                            }
                            case ShaderPropertyType::Float:
                            {
                                float value{};
                                propertyValid = jxcorlib::ser::Field(item, "Value", value);
                                if (propertyValid) property.SetValue(value);
                                break;
                            }
                            case ShaderPropertyType::Float4:
                            {
                                Vector4f value{};
                                propertyValid = jxcorlib::ser::Field(item, "Value", value);
                                if (propertyValid) property.SetValue(value);
                                break;
                            }
                            case ShaderPropertyType::Texture2D:
                            {
                                RCPtr<Texture> value;
                                propertyValid = jxcorlib::ser::Field(item, "Value", value);
                                if (propertyValid) property.SetValue(value);
                                break;
                            }
                            default:
                                propertyValid = false;
                                break;
                            }
                        }
                        if (propertyValid)
                        {
                            v.SetProperty(name, property);
                        }
                    }
                }
            }
        }
    }
}
