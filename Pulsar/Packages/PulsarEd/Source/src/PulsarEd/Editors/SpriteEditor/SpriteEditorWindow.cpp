#include "Editors/SpriteEditor/SpriteEditorWindow.h"

#include "PropertyControls/PropertyControl.h"

namespace pulsared
{
    SpriteEditorWindow::~SpriteEditorWindow()
    {
    }
    void SpriteEditorWindow::OnOpen()
    {
        base::OnOpen();
    }
    void SpriteEditorWindow::OnClose()
    {
        base::OnClose();
    }
    void SpriteEditorWindow::OnDrawAssetPropertiesUI(float dt)
    {
        base::OnDrawAssetPropertiesUI(dt);
        RCPtr<SpriteAtlas> atlas = cast<SpriteAtlas>(m_assetObject);

        if (PImGui::PropertyGroup("Sprite"))
        {
            PImGui::ObjectFieldProperties(
                BoxingRCPtrBase::StaticType(),
                m_assetObject->GetType(),
                mkbox(static_cast<const RCPtrBase&>(m_assetObject)).get(),
                m_assetObject.GetPtr());
        }
    }
    void SpriteEditorWindow::OnDrawAssetPreviewUI(float dt)
    {
        base::OnDrawAssetPreviewUI(dt);
    }
} // namespace pulsared
