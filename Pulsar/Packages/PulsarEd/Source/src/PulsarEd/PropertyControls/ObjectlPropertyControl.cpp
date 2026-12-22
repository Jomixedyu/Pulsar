#include "AssetDatabase.h"
#include "DragInfo.h"
#include "PropertyControls/ObjectPropertyControl.h"
#include <Pulsar/AssetManager.h>
#include <Pulsar/Node.h>
#include <Pulsar/IconsForkAwesome.h>
#include <imgui/imgui.h>
#include <imgui/imgui_internal.h>

namespace PImGui
{

}

namespace pulsared
{

    template<typename Pointer>
    static void RenderAssetPickerList(SPtr<AssetFileNode> node, Type* type, const string& searchLower, BasicBoxingObjectPtr<Pointer>* obj, bool& isChanged)
    {
        if (!node) return;
        for (auto& child : node->GetChildren())
        {
            if (child->IsFolder)
            {
                RenderAssetPickerList(child, type, searchLower, obj, isChanged);
                if (isChanged) return;
                continue;
            }
            if (!child->GetAssetType() || !child->GetAssetType()->IsSubclassOf(type))
                continue;
            if (!searchLower.empty())
            {
                string nameLower;
                for (char c : child->AssetName)
                {
                    nameLower += (char)std::tolower(c);
                }
                if (nameLower.find(searchLower) == string::npos)
                    continue;
            }
            if (ImGui::Selectable(child->AssetName.c_str()))
            {
                obj->SetPointer(AssetDatabase::LoadAssetById(child->AssetMeta->Guid).GetPtr());
                isChanged = true;
                ImGui::CloseCurrentPopup();
                return;
            }
        }
    }

    template<typename Pointer>
    static bool AssetObjectControl(BasicBoxingObjectPtr<Pointer>* obj, Type* type)
    {
        auto ptr = obj->ptr;

        char buf[128] = "[Null ObjectBase Reference]";

        string objectName;
        if (ptr.IsValid())
        {
            auto id = ptr->IsPersistent() ? ptr->GetAssetGuid().to_string().substr(24, 8) : ptr.GetHandle().to_string();
            objectName = StringUtil::Concat(ptr->GetName(), " (", id, ")");

            StringUtil::strcpy(buf, objectName);
        }
        else if (!ptr.IsEmpty())
        {
            StringUtil::strcpy(buf, StringUtil::Concat("[Missing Object]"));
        }

        ImGui::InputTextEx("##i", nullptr, buf, sizeof(buf), ImVec2(-80, 0), 0);
        bool isChanged = false;
        if (ImGui::BeginDragDropTarget())
        {
            const ImGuiPayload* payload = ImGui::GetDragDropPayload();
            string dragType;

            if (payload->DataType == AssetObjectDragInfo::Name)
            {
                const auto dragData = static_cast<AssetObjectDragInfo*>(payload->Data);

                if (dragData->Type->IsSubclassOf(type))
                {
                    if ((payload = ImGui::AcceptDragDropPayload(AssetObjectDragInfo::Name.data())))
                    {
                        (void)payload;
                        obj->SetPointer(AssetDatabase::LoadAssetById(dragData->AssetGuid).GetPtr());
                        isChanged = true;
                    }
                }
            }

            if (payload->DataType == SceneObjectDragInfo::Name)
            {
                const auto* dragData = static_cast<const SceneObjectDragInfo*>(payload->Data);
                if (dragData->Type->IsSubclassOf(type) && ImGui::AcceptDragDropPayload(SceneObjectDragInfo::Name.data()))
                {
                    obj->SetHandle(dragData->Handle);
                    isChanged = true;
                }
            }

            ImGui::EndDragDropTarget();
        }
        ImGui::SameLine();
        if (ImGui::Button("...##pick", ImVec2(30, 0)))
        {
            ImGui::OpenPopup("AssetPicker");
        }
        ImVec2 center = ImGui::GetMainViewport()->GetCenter();
        ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowSize(ImVec2(450, 350), ImGuiCond_Appearing);
        if (ImGui::BeginPopupModal("AssetPicker", nullptr, ImGuiWindowFlags_NoResize))
        {
            static char pickerSearch[256];
            if (ImGui::IsWindowAppearing())
            {
                pickerSearch[0] = '\0';
            }
            ImGui::InputTextWithHint("##pickerSearch", "Search...", pickerSearch, sizeof(pickerSearch));

            string searchLower;
            for (char c : pickerSearch)
            {
                if (c == '\0') break;
                searchLower += (char)std::tolower(c);
            }

            if (ImGui::BeginChild("AssetList", ImVec2(0, -30)))
            {
                RenderAssetPickerList(AssetDatabase::FileTree, type, searchLower, obj, isChanged);
            }
            ImGui::EndChild();

            if (ImGui::Button("None"))
            {
                obj->ptr = nullptr;
                isChanged = true;
                ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel"))
            {
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }

        return isChanged;
    }
    bool ObjectPropertyControl::OnDrawImGui(const string& name, Type* type, Object* prop, std::span<Attribute*> attrs)
    {
        if (auto* object = dynamic_cast<BoxingRCPtrBase*>(prop))
            return AssetObjectControl(object, type);
        if (auto* object = dynamic_cast<BoxingObjectPtrBase*>(prop))
            return AssetObjectControl(object, type);
        return false;
    }
} // namespace pulsared
