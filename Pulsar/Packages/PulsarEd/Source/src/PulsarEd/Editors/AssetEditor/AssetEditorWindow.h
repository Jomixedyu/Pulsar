#pragma once
#include "Editors/EditorWindow.h"
#include <Pulsar/AssetObject.h>
#include <PulsarEd/Utils/AssetEditorManager.h>
#include "AssetDatabase.h"
#include <Pulsar/AssetManager.h>

namespace pulsared
{
    class AssetEditorMenuContext : public MenuContextBase
    {
        CORELIB_DEF_TYPE(AssemblyObject_pulsared, pulsared::AssetEditorMenuContext, MenuContextBase);

    public:
        explicit AssetEditorMenuContext(ObjectPtr<ObjectBase> asset)
            : Asset(asset)
        {
        }
        ObjectPtr<ObjectBase> Asset;
    };

    class AssetEditorWindow : public EditorWindow
    {
        CORELIB_DEF_TYPE(AssemblyObject_pulsared, pulsared::AssetEditorWindow, EditorWindow);
    public:

        virtual ImGuiWindowFlags GetGuiWindowFlags() const override;
        string_view GetWindowDisplayName() const override;
        AssetEditorWindow();
        virtual bool IsDirtyAsset() const;
        virtual string GetWindowName() const override;
    public:
        virtual void OnDrawAssetEditor(float dt);

        ObjectPtr<ObjectBase> GetAssetObject() const { return m_assetObject; }
        void SetAssetObject(ObjectPtr<ObjectBase> asset)
        {
            m_assetObject = asset;
            m_assetWindowDisplayName.clear();
            if (m_assetObject)
            {
                m_assetWindowDisplayName = m_assetObject->GetName();
                if (m_assetWindowDisplayName.empty())
                    m_assetWindowDisplayName = m_assetObject->GetType()->GetShortName();
            }
        }

        void OnDrawImGui(float dt) override;
        void OnBuildMenuContexts(SPtr<MenuContexts> ctxs) override;
        virtual void OnRefreshMenuContexts();
    protected:
        ObjectPtr<ObjectBase> m_assetObject;
        string m_assetWindowDisplayName;
        MenuContexts_sp m_menuBarCtxs;
    };


}