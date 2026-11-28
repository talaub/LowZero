#include "LowEditorSimpleAssetEditors.h"

#include "LowCore.h"
#include "LowEditor.h"
#include "LowEditorGui.h"
#include "LowEditorViewport.h"
#include "LowEditorChangeList.h"

#include "LowGui.h"
#include "LowGuiFonts.h"
#include "LowGuiThemes.h"
#include "LowGuiButtons.h"

#include "LowMath.h"
#include "LowRendererMaterialType.h"
#include "LowRendererMesh.h"
#include "LowRendererMeshType.h"
#include "LowRendererTexture.h"
#include "LowRendererFont.h"
#include "LowRendererAnimationClip.h"
#include "LowRendererTextureState.h"
#include "LowRendererResourceManager.h"
#include "LowEditorPropertyEditors.h"
#include "LowUtilAssert.h"
#include "LowUtilHandle.h"
#include "LowUtilHashing.h"
#include "LowUtilLogger.h"
#include "LowUtilAssetManager.h"
#include "LowUtil.h"
#include <imgui.h>

namespace Low {
  namespace Editor {
    static void
    draw_header(const Util::String &p_Name,
                const Util::String &p_Type,
                const Util::Identifier p_AssetTypeIdentifier,
                float p_Height = 72.0f)
    {
      ImDrawList *l_DrawList = ImGui::GetWindowDrawList();
      ImGuiStyle &l_Style = ImGui::GetStyle();

      const ImVec2 l_Pos = ImGui::GetCursorScreenPos();
      const float l_Width = ImGui::GetContentRegionAvail().x;

      const float l_Rounding = 10.0f;
      const float l_AccentHeight = 4.0f;
      const float l_PaddingX = 14.0f;
      const float l_PaddingTop = 2.0f;
      const float l_NameOffsetY = 10.0f;
      const float l_TypeOffsetY = 42.0f;

      const ImVec2 l_Min = l_Pos;
      const ImVec2 l_Max =
          ImVec2(l_Pos.x + l_Width, l_Pos.y + p_Height);

      const ImU32 l_BgColor =
          ImGui::GetColorU32(ImVec4(0.11f, 0.12f, 0.13f, 1.0f));
      const ImU32 l_BorderColor =
          ImGui::GetColorU32(ImVec4(1.f, 1.f, 1.f, 0.06f));
      const ImU32 l_AccentU32 = Gui::color_to_imcolor(
          get_color_for_asset_type(p_AssetTypeIdentifier));
      const ImU32 l_TypeColor =
          ImGui::GetColorU32(ImVec4(1.f, 1.f, 1.f, 0.58f));

      // Background panel
      l_DrawList->AddRectFilled(l_Min, l_Max, l_BgColor, l_Rounding);
      l_DrawList->AddRect(l_Min, l_Max, l_BorderColor, l_Rounding);

      // Horizontal accent strip at the top
      l_DrawList->AddRectFilled(
          l_Min, ImVec2(l_Max.x, l_Min.y + l_AccentHeight),
          l_AccentU32, l_Rounding, ImDrawFlags_RoundCornersTop);

      // Optional subtle separator near bottom
      l_DrawList->AddLine(
          ImVec2(l_Min.x + 1.0f, l_Max.y - 1.0f),
          ImVec2(l_Max.x - 1.0f, l_Max.y - 1.0f),
          ImGui::GetColorU32(ImVec4(1.f, 1.f, 1.f, 0.04f)));

      const ImVec2 l_IconPos = ImVec2(l_Min.x + l_PaddingX,
                                      l_Min.y + l_PaddingTop + 10.0f);

      const ImVec2 l_TextPos = ImVec2(l_Min.x + l_PaddingX + 60.0f,
                                      l_Min.y + l_PaddingTop);

      const ImVec2 l_IconDim = ImVec2(50, 50);

      l_DrawList->AddImage(
          get_editor_image_for_asset_type(p_AssetTypeIdentifier)
              .get_gpu()
              .get_imgui_texture_id(),
          l_IconPos, l_IconPos + l_IconDim);

      // Name
      ImGui::SetCursorScreenPos(
          ImVec2(l_TextPos.x, l_TextPos.y + l_NameOffsetY));
      ImGui::PushFont(Gui::Fonts::UI(23.0f));
      ImGui::TextUnformatted(p_Name.c_str());
      ImGui::PopFont();

      // Type
      ImGui::SetCursorScreenPos(
          ImVec2(l_TextPos.x, l_TextPos.y + l_TypeOffsetY));
      ImGui::PushStyleColor(ImGuiCol_Text, l_TypeColor);
      ImGui::TextUnformatted(p_Type.c_str());
      ImGui::PopStyleColor();
      ImGui::Dummy(ImVec2(0, 10));
    }

    MeshAssetEditor::MeshAssetEditor(Util::Handle p_Handle)
        : TypeEditor(p_Handle)
    {
      Renderer::Mesh l_Mesh = p_Handle.get_id();
      if (l_Mesh.get_type() == Renderer::MeshType::SKELETAL) {
        m_MeshViewer =
            new SkeletalMeshViewer(l_Mesh, Math::UVector2(500, 500));
      } else {
        m_MeshViewer =
            new MeshViewer(l_Mesh, Math::UVector2(500, 500));
      }
    }

    MeshAssetEditor::~MeshAssetEditor()
    {
      delete m_MeshViewer;
    }

    void MeshAssetEditor::render(const float p_Delta)
    {
      Renderer::Mesh l_Mesh = m_Handle.get_id();

      // PERF: Hardcoded
      draw_header(l_Mesh.get_name().c_str(), "Mesh",
                  Util::Identifier(N(Low), N(Mesh)));

      show_line("ID", Util::hash_to_string(
                          l_Mesh.get_resource().get_mesh_id()));

      show_line("Type", Renderer::MeshTypeEnumHelper::entry_name(
                            l_Mesh.get_type())
                            .c_str());

      if (l_Mesh.get_type() == Renderer::MeshType::SKELETAL) {
        show_editor(N(skeleton));
      }

      {
        Util::StringBuilder l_Line;
        l_Line.append(l_Mesh.get_submesh_count());
        show_line("Submeshes", l_Line.get());
      }

      show_line("Source file",
                Util::to_project_relative_path(
                    l_Mesh.get_resource().get_source_file()));

      ImGui::Dummy(ImVec2{0, 5});

      if (Gui::SaveButton()) {
        Util::AssetManager::save(l_Mesh);
      }

      const ImVec2 l_Avail = ImGui::GetContentRegionAvail();

      m_MeshViewer->tick(LOW_DELTA_TIME);

      m_MeshViewer->set_dimensions(l_Avail.x, l_Avail.y);
    }

    struct MaterialSetPropertyOperation : public Operation
    {
      MaterialSetPropertyOperation(Renderer::Material p_Material,
                                   Util::Name p_PropertyName,
                                   Util::Variant p_OldValue,
                                   Util::Variant p_NewValue)
          : m_Material(p_Material), m_PropertyName(p_PropertyName),
            m_OldValue(p_OldValue), m_NewValue(p_NewValue)
      {
        LOW_EXPECT(p_Material.is_alive())
            << "Created changelist operation for dead material"
            << LOW_LOG_END;
        LOW_EXPECT(p_OldValue.get_type() == p_NewValue.get_type())
            << "Material input types don't match for changelist "
               "operation"
            << LOW_LOG_END;
      }

      void execute(ChangeList &p_ChangeList,
                   Transaction &p_Transaction)
      {
        m_Material.set_property_variant(m_PropertyName, m_NewValue);
      }

      Util::UniquePtr<Operation> invert(ChangeList &p_ChangeList,
                                        Transaction &p_Transaction)
      {
        return Util::make_unique<MaterialSetPropertyOperation>(
            m_Material, m_PropertyName, m_NewValue, m_OldValue);
      }

      Renderer::Material m_Material;
      Util::Name m_PropertyName;
      Util::Variant m_OldValue;
      Util::Variant m_NewValue;
    };

    MaterialAssetEditor::MaterialAssetEditor(Util::Handle p_Handle)
        : TypeEditor(p_Handle)
    {
      m_MaterialViewer = new MaterialViewer(p_Handle.get_id(),
                                            Math::UVector2(500, 500));
    }

    MaterialAssetEditor::~MaterialAssetEditor()
    {
      delete m_MaterialViewer;
    }

    void MaterialAssetEditor::render(const float p_Delta)
    {
      Renderer::Material l_Material = m_Handle.get_id();

      // PERF: Hardcoded
      draw_header(l_Material.get_name().c_str(), "Material",
                  Util::Identifier(N(Low), N(Material)));

      show_line("ID",
                Util::hash_to_string(
                    l_Material.get_resource().get_material_id()));

      /*
      {
        Util::StringBuilder l_Line;
        l_Line.append(l_Mesh.get_submesh_count());
        show_line("Submeshes", l_Line.get());
      }
      */

      Util::List<Util::Name> l_InputNames;
      Renderer::MaterialType l_MaterialType =
          l_Material.get_material_type();
      l_MaterialType.fill_input_names(l_InputNames);

      const u64 l_MaterialHandleId = l_Material.get_id();

      Transaction l_Transaction(
          "Edit material " +
          Util::String(l_Material.get_name().c_str()));

      for (Util::Name i_InputName : l_InputNames) {
        Renderer::MaterialTypeInputType i_InputType =
            l_MaterialType.get_input_type(i_InputName);
        switch (i_InputType) {
        case Renderer::MaterialTypeInputType::FLOAT: {
          show_line(
              i_InputName.c_str(),
              [l_MaterialHandleId, i_InputName,
               &l_Transaction]() -> bool {
                Renderer::Material i_Material = l_MaterialHandleId;
                float i_Val =
                    i_Material.get_property_float(i_InputName);
                const float i_Saved = i_Val;
                if (Gui::DragFloatWithButtons(
                        (Util::String("##") + i_InputName.c_str())
                            .c_str(),
                        &i_Val)) {
                  i_Material.set_property_float(i_InputName, i_Val);
                  l_Transaction.add_operation(
                      Util::make_unique<MaterialSetPropertyOperation>(
                          i_Material, i_InputName, i_Saved, i_Val));
                  return true;
                }
                return false;
              });
          break;
        }
        case Renderer::MaterialTypeInputType::VECTOR3: {
          show_line(
              i_InputName.c_str(),
              [l_MaterialHandleId, i_InputName,
               &l_Transaction]() -> bool {
                Renderer::Material i_Material = l_MaterialHandleId;
                Math::Vector3 i_Val =
                    i_Material.get_property_vector3(i_InputName);
                const Math::Vector3 i_Saved = i_Val;
                if (Gui::ColorRGBInput(
                        (Util::String("##") + i_InputName.c_str())
                            .c_str(),
                        &i_Val)) {
                  i_Material.set_property_vector3(i_InputName, i_Val);
                  l_Transaction.add_operation(
                      Util::make_unique<MaterialSetPropertyOperation>(
                          i_Material, i_InputName, i_Saved, i_Val));
                  return true;
                }
                return false;
              });
          break;
        }
        case Renderer::MaterialTypeInputType::VECTOR4: {
          show_line(
              i_InputName.c_str(),
              [l_MaterialHandleId, i_InputName,
               &l_Transaction]() -> bool {
                Renderer::Material i_Material = l_MaterialHandleId;
                Math::Vector4 i_Val =
                    i_Material.get_property_vector4(i_InputName);
                const Math::Vector4 i_Saved = i_Val;
                if (ImGui::ColorPicker4(
                        (Util::String("##") + i_InputName.c_str())
                            .c_str(),
                        (float *)&i_Val)) {
                  i_Material.set_property_vector4(i_InputName, i_Val);
                  l_Transaction.add_operation(
                      Util::make_unique<MaterialSetPropertyOperation>(
                          i_Material, i_InputName, i_Saved, i_Val));
                }
                return false;
              });
          break;
        }
        case Renderer::MaterialTypeInputType::TEXTURE: {

          Renderer::Texture i_Val =
              l_Material.get_property_texture(i_InputName);
          Renderer::Texture i_Saved = i_Val;
          if (PropertyEditors::render_handle_selector(
                  i_InputName.c_str(), Renderer::Texture::type_id(),
                  (u64 *)&i_Val)) {
            l_Material.set_property_texture(i_InputName, i_Val);

            l_Transaction.add_operation(
                Util::make_unique<MaterialSetPropertyOperation>(
                    l_Material, i_InputName, i_Saved, i_Val));
          }
          /*)
    show_line(
        i_InputName.c_str(),
        [l_MaterialHandleId, i_InputName]() -> bool {
          Renderer::Material i_Material = l_MaterialHandleId;
          Renderer::Texture i_Val =
              i_Material.get_property_texture(i_InputName);
          if (PropertyEditors::render_handle_selector(
                  (Util::String("##") + i_InputName.c_str())
                      .c_str(),
                  Renderer::Texture::type_id(),
                  (u64 *)&i_Val)) {
            i_Material.set_property_texture(i_InputName, i_Val);
          }
          return false;
        });
        */
          break;
        }
        }
      }

      ImGui::Dummy(ImVec2(0, 10));

      if (!l_Transaction.empty()) {
        get_global_changelist().add_entry(std::move(l_Transaction));
      }

      if (Gui::SaveButton()) {
        Util::AssetManager::save(l_Material);
      }

      ImGui::Dummy(ImVec2(0, 5));

      const ImVec2 l_Avail = ImGui::GetContentRegionAvail();

      m_MaterialViewer->tick(LOW_DELTA_TIME);

      m_MaterialViewer->set_dimensions(l_Avail.x, l_Avail.y);
    }

    void TextureAssetEditor::render(const float p_Delta)
    {
      Renderer::Texture l_Texture = m_Handle.get_id();

      // PERF: Hardcoded
      draw_header(l_Texture.get_name().c_str(), "Texture",
                  Util::Identifier(N(Low), N(Texture)));

      show_line("ID", Util::hash_to_string(
                          l_Texture.get_resource().get_texture_id()));

      {
        Util::StringBuilder l_Line;
        if (l_Texture.get_state() == Renderer::TextureState::LOADED) {
          l_Line.append(l_Texture.get_gpu().get_full_mip_count());
        } else {
          l_Line.append("Unknown (unloaded)");
        }
        show_line("Mipcount", l_Line.get());
      }

      show_line("Source file",
                Util::to_project_relative_path(
                    l_Texture.get_resource().get_source_file()));

      Renderer::EditorImage l_EditorImage =
          l_Texture.get_editor_image();
      const ImVec2 l_Avail = ImGui::GetContentRegionAvail();
      if (l_EditorImage.is_alive()) {
        if (l_EditorImage.get_state() ==
            Renderer::TextureState::UNLOADED) {
          Renderer::ResourceManager::load_editor_image(l_EditorImage);
        }
        if (l_EditorImage.get_state() ==
            Renderer::TextureState::LOADED) {
          ImGui::Image(l_EditorImage.get_gpu().get_imgui_texture_id(),
                       ImVec2(l_Avail.x, l_Avail.y));
        }
      }
    }

    void FontAssetEditor::render(const float p_Delta)
    {
      Renderer::Font l_Font = m_Handle.get_id();

      // PERF: Hardcoded
      draw_header(l_Font.get_name().c_str(), "Font",
                  Util::Identifier(N(Low), N(Font)));

      show_line("ID", Util::hash_to_string(
                          l_Font.get_resource().get_font_id()));

      show_line("Source file",
                Util::to_project_relative_path(
                    l_Font.get_resource().get_source_file()));
    }

    void SkeletonAssetEditor::render(const float p_Delta)
    {
      Renderer::Skeleton l_Skeleton = m_Handle.get_id();

      // PERF: Hardcoded
      draw_header(l_Skeleton.get_name().c_str(), "Skeleton",
                  Util::Identifier(N(Low), N(Skeleton)));

      show_line("ID",
                Util::hash_to_string(
                    l_Skeleton.get_resource().get_skeleton_id()));

      ImGui::Dummy(ImVec2(0, 10));

      const u64 l_SkeletonId =
          l_Skeleton.get_resource().get_skeleton_id();
      u32 l_LinkedClipCount = 0u;

      for (u32 i = 0u; i < Renderer::AnimationClip::living_count();
           ++i) {
        Renderer::AnimationClip i_Clip =
            Renderer::AnimationClip::living_instances()[i];
        if (!i_Clip.is_alive()) {
          continue;
        }

        Renderer::Skeleton i_ClipSkeleton = i_Clip.get_skeleton();
        if (!i_ClipSkeleton.is_alive() ||
            i_ClipSkeleton.get_resource().get_skeleton_id() !=
                l_SkeletonId) {
          continue;
        }

        ++l_LinkedClipCount;
      }

      Util::StringBuilder l_Header;
      l_Header.append("Animation clips (");
      l_Header.append(l_LinkedClipCount);
      l_Header.append(")");

      if (!Gui::CollapsibleHeader(
              l_Header.get().c_str(), nullptr,
              get_color_for_asset_type(
                  // PERF: Cache
                  Util::Identifier(N(Low), N(AnimClip))),
              true)) {
        return;
      }

      if (l_LinkedClipCount == 0u) {
        ImGui::TextDisabled("No linked animation clips.");
        return;
      }

      const float l_CardWidth = 140.0f;
      const float l_CardSpacing = 14.0f;
      const float l_AvailableWidth = ImGui::GetContentRegionAvail().x;
      const int l_Columns = LOW_MATH_MAX(
          1,
          (int)Math::Util::floor((l_AvailableWidth + l_CardSpacing) /
                                 (l_CardWidth + l_CardSpacing)));
      int l_Column = 0;

      for (u32 i = 0u; i < Renderer::AnimationClip::living_count();
           ++i) {
        Renderer::AnimationClip i_Clip =
            Renderer::AnimationClip::living_instances()[i];
        if (!i_Clip.is_alive()) {
          continue;
        }

        Renderer::Skeleton i_ClipSkeleton = i_Clip.get_skeleton();
        if (!i_ClipSkeleton.is_alive() ||
            i_ClipSkeleton.get_resource().get_skeleton_id() !=
                l_SkeletonId) {
          continue;
        }

        /*
        AssetCardResult i_Result =
            asset_card(i_Clip.get_id(), AssetType::AnimClip, i_Clip,
                       i_Clip.get_name().c_str());

        if (i_Result.clicked) {
          set_selected_handle(i_Clip);
        }

        ++l_Column;
        if (l_Column < l_Columns) {
          ImGui::SameLine(0.0f, l_CardSpacing);
        } else {
          l_Column = 0;
          ImGui::Dummy(ImVec2(0, 8.0f));
        }
        */
      }
    }
  } // namespace Editor
} // namespace Low
