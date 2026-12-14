#include "LowEditorUiWidgetEditor.h"
#include "LowCore.h"
#include "LowCoreScriptAsset.h"
#include "LowCoreScriptAssetGenerator.h"
#include "LowCoreScriptModule.h"
#include "LowCoreScripting.h"
#include "LowCoreUiController.h"
#include "LowCoreUiText.h"
#include "LowCoreUiWidgetAsset.h"
#include "LowCoreUiWidgetInstance.h"
#include "LowEditorGui.h"
#include "LowEditorNotifications.h"
#include "LowEditorTypeEditor.h"
#include "LowEditorEditingLayerHelpers.h"
#include "LowEditorVisualScriptAssetBuilder.h"
#include "LowEditorVisualScriptBuilder.h"
#include "LowEditorVisualScriptEditor.h"
#include "LowEditorVisualScripting.h"
#include "LowEditorPropertyEditors.h"

#include "LowGui.h"
#include "LowGuiThemes.h"
#include "LowGuiIcons.h"

#include "LowCoreUiElement.h"
#include "LowCoreUiDisplay.h"
#include "LowCoreUiImage.h"
#include "LowCoreUiLayout.h"
#include "LowMath.h"
#include "LowRenderer.h"
#include "LowRendererFont.h"
#include "LowRendererPrimitives.h"
#include "LowRendererTexture.h"
#include "LowRendererUiCanvas.h"
#include "LowRendererUiDrawCommand.h"
#include "LowUtil.h"
#include "LowUtilAssetManager.h"
#include "LowUtilHandle.h"
#include "LowUtilHashing.h"
#include "LowUtilLogger.h"
#include "LowUtilString.h"
#include <IconsCodicons.h>
#include <imgui.h>
#include "glm/matrix.hpp"
#include "glm/trigonometric.hpp"
#include <glm/gtx/rotate_vector.hpp>
#include <glm/gtc/constants.hpp>

#define SEARCH_LENGTH 300

#define PAN_SPEED 50.0f
#define ZOOM_SPEED 1.0f

namespace Low {
  namespace Editor {
    enum class ElementAction
    {
      None,
      Rename,
      Delete,
      DeleteHierarchy
    };

    UiWidgetEditor::UiWidgetEditor(Util::Handle p_Handle)
        : TypeEditor(p_Handle), m_LeftPaneWidth(280.0f),
          m_TopPaneHeight(400.0f),
          m_ElementSearch((char *)calloc(SEARCH_LENGTH, sizeof(char)))
    {
      Util::AssetManager::load_sync(p_Handle);

      m_Viewport = new UiWidgetInteractiveViewport(
          p_Handle, Math::UVector2(500, 500));

      m_SelectedMarker = Renderer::UiDrawCommand::make_standalone(
          m_Viewport->get_canvas(), Renderer::get_primitives()
                                        .unitQuad.get_gpu()
                                        .get_submeshes()[0]);
      m_SelectedMarker.set_material(
          Renderer::get_default_material_ui_outline());
      m_SelectedMarker.set_z_sorting(5000);
      m_SelectedMarker.set_color(Math::Color(1.0f, 0.0f, 0.0f, 0.0f));

      Core::UI::WidgetAsset l_Asset = p_Handle.get_id();

      if (l_Asset.has_custom_controller() &&
          l_Asset.get_controller().is_alive()) {
        const u64 l_CustomControllerId =
            l_Asset.get_custom_controller_id();

        m_CustomControllerDocument.load_by_unique_id(
            l_CustomControllerId);
        m_VisualScriptEditor.load_document(
            m_CustomControllerDocument);
        m_VisualScriptEditor.embedded = true;
        m_VisualScriptEditor.sidebar_left = false;
      }
    }
    UiWidgetEditor::~UiWidgetEditor()
    {
      m_SelectedMarker.destroy();
      delete m_Viewport;
    }

    Core::UI::Element
    UiWidgetEditor::create_element(const Util::Name p_Name,
                                   Renderer::UiCanvas p_Canvas,
                                   Core::UI::Element p_Parent)
    {
      Core::UI::WidgetAsset l_Asset = m_Handle.get_id();

      Core::UI::Element l_Element =
          Core::UI::Element::make(p_Name, p_Canvas);
      l_Element.set_local_id(l_Asset.get_next_local_id());
      l_Element.set_widget_instance(m_Viewport->m_Instance);
      Core::UI::Component::Display l_Display =
          Core::UI::Component::Display::make(l_Element);

      l_Display.pixel_scale(100, 100);

      l_Display.set_parent(p_Parent.get_display());

      return l_Element;
    }

    bool
    UiWidgetEditor::draw_list_element(Core::UI::Element p_Element)
    {
      ImGuiTreeNodeFlags l_BaseFlags =
          ImGuiTreeNodeFlags_OpenOnArrow |
          ImGuiTreeNodeFlags_OpenOnDoubleClick |
          ImGuiTreeNodeFlags_SpanAvailWidth;

      Core::UI::Component::Display l_Display =
          p_Element.get_display();

      Core::UI::WidgetInstance l_Instance =
          p_Element.get_widget_instance();
      const bool l_IsMainWidget =
          l_Instance == m_Viewport->m_Instance;
      const bool l_ShouldDraw =
          l_IsMainWidget || l_Instance.get_root() == p_Element;

      Util::String l_DisplayName = p_Element.get_name().c_str();

      bool l_HasChildren = !l_Display.get_children().empty();

      if (!l_IsMainWidget) {
        Core::UI::WidgetAsset l_Asset = l_Instance.get_asset();
        l_DisplayName = l_Asset.get_name().c_str();
        l_HasChildren = false;
        for (Core::UI::Component::Display i_Child :
             l_Display.get_children()) {
          if (i_Child.get_element().get_widget_instance() ==
              m_Viewport->m_Instance) {
            l_HasChildren = true;
          }
        }
      }

      const bool l_Leaf = !l_HasChildren;

      if (l_Leaf) {
        l_BaseFlags |= ImGuiTreeNodeFlags_Leaf |
                       ImGuiTreeNodeFlags_NoTreePushOnOpen;
      }

      if (m_SelectedElement == p_Element) {
        l_BaseFlags |= ImGuiTreeNodeFlags_Selected;
      }

      bool l_Destroy = false;

      Util::StringBuilder l_IdBuilder;
      l_IdBuilder.append("##row_").append(p_Element.get_id());

      if (l_ShouldDraw) {
        const bool l_Open =
            ImGui::TreeNodeEx(l_IdBuilder.get().c_str(), l_BaseFlags,
                              "%s", l_DisplayName.c_str());

        const ImVec2 l_RectMin = ImGui::GetItemRectMin();
        const ImVec2 l_RectMax = ImGui::GetItemRectMax();
        const float l_RectHeight = l_RectMax.y - l_RectMin.y;

        if (ImGui::BeginDragDropSource()) {
          Core::UI::Element l_PayloadElement = p_Element;

          ImGui::SetDragDropPayload("UI_ELEMENT", &l_PayloadElement,
                                    sizeof(Core::UI::Element));

          ImGui::TextUnformatted(p_Element.get_name().c_str());

          ImGui::EndDragDropSource();
        }

        if (ImGui::BeginDragDropTarget()) {
          if (const ImGuiPayload *l_Payload =
                  ImGui::AcceptDragDropPayload("UI_ELEMENT")) {
            LOW_ASSERT(l_Payload->DataSize ==
                           sizeof(Core::UI::Element),
                       "Invalid drag payload size");

            Core::UI::Element l_DraggedElement =
                *static_cast<const Core::UI::Element *>(
                    l_Payload->Data);

            if (l_DraggedElement != p_Element) {
              const ImVec2 l_MousePos = ImGui::GetMousePos();

              enum class DropPosition
              {
                Before,
                On,
                After
              };

              DropPosition l_DropPosition = DropPosition::On;

              const float l_UpperThreshold =
                  l_RectMin.y + l_RectHeight * 0.25f;
              const float l_LowerThreshold =
                  l_RectMax.y - l_RectHeight * 0.25f;

              /*
              if (l_MousePos.y < l_UpperThreshold) {
                l_DropPosition = DropPosition::Before;
              } else if (l_MousePos.y > l_LowerThreshold) {
                l_DropPosition = DropPosition::After;
              } else {
                l_DropPosition = DropPosition::On;
              }

              switch (l_DropPosition) {
              case DropPosition::Before:
                move_element_before(l_DraggedElement, p_Element);
                break;
              case DropPosition::On:
                move_element_as_child(l_DraggedElement, p_Element);
                break;
              case DropPosition::After:
                move_element_after(l_DraggedElement, p_Element);
                break;
              }
              */

              bool l_Own = false;
              for (auto i_D = p_Element.get_display(); i_D.is_alive();
                   i_D = i_D.get_parent()) {
                l_Own |= i_D == l_DraggedElement.get_display();
              }
              if (!l_Own) {
                l_DraggedElement.get_display().set_parent(
                    p_Element.get_display());
              } else {
                LOW_LOG_ERROR << "Don't create circular references."
                              << LOW_LOG_END;
              }
            }
          }

          ImGui::EndDragDropTarget();
        }

        if (ImGui::IsItemClicked()) {
          set_selected_element(p_Element);
        }

        l_IdBuilder.append("element_context_menu");

        ElementAction l_Action = ElementAction::None;

        if (ImGui::BeginPopupContextItem(l_IdBuilder.get().c_str())) {
          set_selected_element(p_Element);

          if (ImGui::MenuItem("Rename")) {
            l_Action = ElementAction::Rename;
          }
          if (ImGui::MenuItem("Delete")) {
            l_Action = ElementAction::Delete;
          }
          if (ImGui::MenuItem("Delete hierarchy")) {
            l_Action = ElementAction::DeleteHierarchy;
          }
          ImGui::EndPopup();
        }

        if (l_Action == ElementAction::Rename) {
          Rename("Rename element", p_Element.get_id());
        } else if (l_Action == ElementAction::DeleteHierarchy) {
          p_Element.destroy_with_hierarchy();
          l_Destroy = true;
        } else if (l_Action == ElementAction::Delete) {
          for (Core::UI::Component::Display i_Display :
               p_Element.get_display().get_children()) {
            i_Display.set_parent(
                p_Element.get_display().get_parent());
          }
          p_Element.destroy();
          l_Destroy = true;
        }

        if (!l_Leaf && l_Open) {
          if (!l_Destroy) {
            for (Core::UI::Component::Display i_Display :
                 l_Display.get_children()) {
              l_Destroy = draw_list_element(i_Display.get_element());
            }
          }
          ImGui::TreePop();
        }
      }
      return l_Destroy;
    }

    static Math::Matrix4x4
    build_ui_element_matrix(const Math::Vector2 &p_Position,
                            float p_RotationRadians,
                            const Math::Vector2 &p_Size)
    {
      Math::Matrix4x4 l_Translation = glm::translate(
          Math::Matrix4x4(1.0f),
          Math::Vector3(p_Position.x, p_Position.y, 0.0f));

      Math::Matrix4x4 l_Rotation = glm::toMat4(glm::angleAxis(
          p_RotationRadians, Math::Vector3(0.0f, 0.0f, 1.0f)));

      Math::Matrix4x4 l_Scale =
          glm::scale(Math::Matrix4x4(1.0f),
                     Math::Vector3(p_Size.x, p_Size.y, 1.0f));

      return l_Translation * l_Rotation * l_Scale;
    }

    static void decompose_ui_element_matrix(
        const Math::Matrix4x4 &p_Matrix, Math::Vector2 &p_Position,
        float &p_RotationRadians, Math::Vector2 &p_Size)
    {
      Math::Vector3 l_Skew;
      Math::Vector4 l_Perspective;
      Math::Vector3 l_Translation;
      Math::Vector3 l_Scale;
      Math::Quaternion l_Rotation;

      glm::decompose(p_Matrix, l_Scale, l_Rotation, l_Translation,
                     l_Skew, l_Perspective);

      p_Position = Math::Vector2(l_Translation.x, l_Translation.y);
      p_Size = Math::Vector2(l_Scale.x, l_Scale.y);

      Math::Vector3 l_Euler = glm::eulerAngles(l_Rotation);
      p_RotationRadians = l_Euler.z;
    }

    void UiWidgetEditor::create_local_controller()
    {
      Core::UI::WidgetAsset l_Asset = m_Handle.get_id();

      VisualScript::ScriptAssetBuilder l_Builder(
          N(vs_context_ui_controller));
      l_Builder.owner_unique_id = l_Asset.get_unique_id();

      const u64 l_CustomControllerId = Util::generate_unique_id();
      const Util::String l_FileName =
          Util::hash_to_string(l_CustomControllerId);
      const Util::String l_Path =
          Util::project_managed_path(l_FileName + ".flode.yaml");
      l_Builder.get_document().unique_id = l_CustomControllerId;
      l_Builder.get_document().output_path =
          Util::project_visual_script_out_path(l_FileName + ".as");
      const Util::String l_ClassName = "__UiController_" + l_FileName;

      l_Builder.get_graph_builder().add_spawn_node(
          N(vs_spawn_debug_log), Math::Vector2(100, 100));

      if (VisualScript::UiControllerCompileProfileSettings
              *l_Settings =
                  l_Builder.get_compile_settings<
                      VisualScript::
                          UiControllerCompileProfileSettings>()) {
        l_Settings->class_name = l_ClassName;
      }

      l_Builder.build_default_template();
      if (l_Builder.get_document().graph.graph.nodes.empty()) {
        LOW_LOG_ERROR
            << "Failed to create ui controller visual script."
            << LOW_LOG_END;
      }

      l_Asset.set_custom_controller_id(l_CustomControllerId);

      l_Builder.create_script_asset(
          LOW_NAME(l_FileName.c_str()),
          Core::Scripting::Module::find_by_name(N(ui.controller)),
          l_Builder.get_document().output_path);

      Util::resolve_handle_reference_by_name(
          m_Handle, N(controller), LOW_NAME(l_ClassName.c_str()));

      l_Builder.save_compile_and_build_module(l_Path);

      m_CreatedLocalController = true;

      m_CustomControllerDocument.load_by_unique_id(
          l_CustomControllerId);
      m_VisualScriptEditor.load_document(m_CustomControllerDocument);
      m_VisualScriptEditor.embedded = true;
      m_VisualScriptEditor.sidebar_left = false;
    }

    void UiWidgetEditor::render(const float p_Delta)
    {
      render_binding_popup(p_Delta);

      Core::UI::WidgetAsset l_Asset = m_Handle.get_id();

      if (m_CreatedLocalController &&
          l_Asset.get_controller().is_alive()) {
        l_Asset.has_custom_controller(true);
        l_Asset.fill_content_from_instance(m_Viewport->m_Instance);
        Util::AssetManager::save(l_Asset);
        LOW_LOG_DEBUG << "Successfully created and linked custom "
                         "controller and saved asset."
                      << LOW_LOG_END;

        m_CreatedLocalController = false;
      }

      if (m_SelectedElement.is_alive()) {
        m_SelectedMarker.set_color(
            Math::Color(1.0f, 0.0f, 0.0f, 1.0f));
        Core::UI::Component::Display l_Display =
            m_SelectedElement.get_display();
        const Math::Vector2 l_PixelPosition =
            l_Display.get_absolute_pixel_position();
        const float l_Rotation = l_Display.get_absolute_rotation();
        m_SelectedMarker.set_position(l_PixelPosition.x,
                                      l_PixelPosition.y, 0);
        m_SelectedMarker.set_rotation2D(glm::radians(-l_Rotation));
        m_SelectedMarker.set_size(
            l_Display.get_absolute_pixel_scale());

        if (m_SelectedElement.has_component(
                Core::UI::Component::Text::type_id())) {
          const Math::Vector2 l_Size =
              l_Display.get_absolute_pixel_scale();

          const Math::Vector2 l_UnrotatedMoveDirection(
              l_Size.x / 2.0f, l_Size.y / 2.0f);
          // Move from the text's top-left origin to the box center
          const Math::Vector2 l_MoveDirection = glm::rotate(
              l_UnrotatedMoveDirection, glm::radians(l_Rotation));

          const Math::Vector2 l_NewPosition =
              Math::Vector2(l_PixelPosition.x, l_PixelPosition.y) +
              l_MoveDirection;

          m_SelectedMarker.set_position(l_NewPosition.x,
                                        l_NewPosition.y, 0);
        }

      } else {
        m_SelectedMarker.set_color(
            Math::Color(1.0f, 0.0f, 0.0f, 0.0f));
      }

      if (Gui::SaveButton()) {
        l_Asset.fill_content_from_instance(m_Viewport->m_Instance);
        Util::AssetManager::save(l_Asset);
        if (l_Asset.has_custom_controller()) {
          m_VisualScriptEditor.get_document()->save();
        }

        Util::String l_NotificationSubtitle = "'";
        l_NotificationSubtitle += l_Asset.get_name().c_str();
        l_NotificationSubtitle += "'";
        push_notification(LOW_GUI_ICON_SAVE, "Saved",
                          l_NotificationSubtitle, "", 5.0f,
                          Gui::theme_get_current().save);
      }
      if (l_Asset.has_custom_controller() &&
          l_Asset.get_controller().is_alive()) {
        ImGui::SameLine();
        if (Gui::Button("Compile", false, ICON_LC_PLAY,
                        Gui::theme_get_current().play)) {
          m_VisualScriptEditor.get_document()->compile_and_write();
        }
      }

      if (m_Mode == Mode::Widget) {
        if (l_Asset.get_controller().is_alive() &&
            l_Asset.get_controller().is_script_controller()) {
          ImGui::SameLine();
          Gui::VerticalSeparator();
          ImGui::SameLine();
          if (l_Asset.has_custom_controller()) {
            if (Gui::Button("Controller", false,
                            LOW_GUI_ICON_CONTROLLER,
                            Gui::theme_get_current().controller)) {
              m_Mode = Mode::Controller;
            }
          } else {
            if (Gui::Button("Open controller", false,
                            LOW_GUI_ICON_CONTROLLER,
                            Gui::theme_get_current().controller)) {
              // TODO: Don't switch type, just open controller in new
              // window
              m_Mode = Mode::Controller;
            }
          }
        }
      } else {
        ImGui::SameLine();
        Gui::VerticalSeparator();
        ImGui::SameLine();
        if (Gui::Button("Widget", false, LOW_GUI_ICON_ELEMENT,
                        Gui::theme_get_current().info)) {
          m_Mode = Mode::Widget;
        }
      }

      // ----- Left side -----
      ImGui::BeginChild(
          "LeftContainer", ImVec2(m_LeftPaneWidth, 0.0f),
          ImGuiChildFlags_Borders | ImGuiChildFlags_ResizeX);
      {
        // Top-left pane
        ImGui::BeginChild("LeftTop", ImVec2(0.0f, m_TopPaneHeight),
                          ImGuiChildFlags_Borders |
                              ImGuiChildFlags_ResizeY);
        {
          if (ImGui::BeginPopup("create_element_selection_popup")) {
            if (ImGui::Selectable(LOW_GUI_ICON_ELEMENT " Empty")) {
              Core::UI::Element l_Element =
                  create_element("Empty", m_Viewport->get_canvas(),
                                 m_Viewport->m_Instance.get_root());
              set_selected_element(l_Element);
            }
            if (ImGui::Selectable(LOW_GUI_ICON_PLUS " Widget")) {
              m_OpenWidgetSelectPopup = true;
            }
            ImGui::Separator();
            if (ImGui::Selectable(LOW_GUI_ICON_IMAGE " Image")) {
              Core::UI::Element l_Element =
                  create_element("Image", m_Viewport->get_canvas(),
                                 m_Viewport->m_Instance.get_root());
              Core::UI::Component::Image l_Image =
                  Core::UI::Component::Image::make(l_Element);
              l_Image.set_material(
                  Renderer::get_default_material_ui());
              l_Image.set_texture(Renderer::get_default_texture());
              set_selected_element(l_Element);
            }
            if (ImGui::Selectable(LOW_GUI_ICON_TEXT " Text")) {
              Core::UI::Element l_Element =
                  create_element("Text", m_Viewport->get_canvas(),
                                 m_Viewport->m_Instance.get_root());
              Core::UI::Component::Text l_Text =
                  Core::UI::Component::Text::make(l_Element);
              l_Text.set_font(Renderer::Font::living_instances()[0]);
              l_Text.set_text("Text");
              l_Text.set_size(32);
              l_Text.set_color(Math::Color(1, 1, 1, 1));
              set_selected_element(l_Element);
            }
            ImGui::EndPopup();
          }
          if (m_OpenWidgetSelectPopup) {
            ImGui::OpenPopup("Select widget to add");
            m_OpenWidgetSelectPopup = false;
          }
          ImGui::SetNextWindowSize(ImVec2(400.0f, 200.0f),
                                   ImGuiCond_FirstUseEver);
          if (ImGui::BeginPopupModal("Select widget to add")) {
            PropertyEditors::render_handle_selector(
                "Widget", Core::UI::WidgetAsset::type_id(),
                (u64 *)&m_CreateWidget);

            if (Gui::AddButton("Create")) {
              if (m_CreateWidget.is_alive() &&
                  m_CreateWidget != m_Handle) {
                Util::AssetManager::load_sync(m_CreateWidget);
                Core::UI::WidgetInstance l_NewInstance =
                    m_CreateWidget.spawn_instance(
                        m_Viewport->get_canvas());
                if (m_SelectedElement.is_alive()) {
                  l_NewInstance.get_root().get_display().set_parent(
                      m_SelectedElement.get_display());
                } else {
                  l_NewInstance.get_root().get_display().set_parent(
                      m_Viewport->m_Instance.get_root()
                          .get_display());
                }
              }

              m_CreateWidget = Util::Handle::DEAD;
              ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (Gui::Button("Cancel")) {
              m_CreateWidget = Util::Handle::DEAD;
              ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
          }
          {
            if (Gui::AddButton()) {
              ImGui::OpenPopup("create_element_selection_popup");
            }
            ImGui::SameLine();
            if (Gui::SearchField("##searchelementinwidget",
                                 m_ElementSearch, SEARCH_LENGTH)) {
            }
            ImGui::Dummy(ImVec2{0, 5});
            ImGui::Separator();
          }

          RenamePopup("Rename element");

          for (Core::UI::Component::Display i_Display :
               m_Viewport->m_Instance.get_root()
                   .get_display()
                   .get_children()) {
            if (draw_list_element(i_Display.get_element())) {
              break;
            }
          }
          // Make the whole remaining content region a drop zone
          ImVec2 l_CursorScreenPos = ImGui::GetCursorScreenPos();
          ImVec2 l_Avail = ImGui::GetContentRegionAvail();

          if (l_Avail.y < 20.0f) {
            l_Avail.y = 20.0f;
          }

          ImGui::InvisibleButton("##root_drop_target", l_Avail);

          if (ImGui::BeginDragDropTarget()) {
            if (const ImGuiPayload *l_Payload =
                    ImGui::AcceptDragDropPayload("UI_ELEMENT")) {
              LOW_ASSERT(l_Payload->DataSize ==
                             sizeof(Core::UI::Element),
                         "Invalid drag payload size");

              Core::UI::Element l_DraggedElement =
                  *static_cast<const Core::UI::Element *>(
                      l_Payload->Data);

              l_DraggedElement.get_display().set_parent(
                  m_Viewport->m_Instance.get_root().get_display());
            }

            ImGui::EndDragDropTarget();
          }
        }
        ImGui::EndChild();

        // Bottom-left pane fills the rest
        ImGui::BeginChild("LeftBottom", ImVec2(0.0f, 0.0f),
                          ImGuiChildFlags_Borders);
        {
          if (m_DetailsSections.empty()) {
            if (m_CreatedLocalController &&
                !l_Asset.get_controller().is_alive()) {
              Gui::spinner("Creating controller", 7.0f, 2,
                           Gui::theme_get_current().controller);
              ImGui::SameLine();
              ImGui::Text("Creating controller...");
            } else if (!l_Asset.has_custom_controller() &&
                       !l_Asset.get_controller().is_alive()) {
              show_editor(N(controller));
              ImGui::Dummy(ImVec2(0, 10.0f));
              if (Gui::Button("Create controller", false,
                              LOW_GUI_ICON_CONTROLLER,
                              Gui::theme_get_current().controller)) {
                create_local_controller();
              }
            }
          } else if (m_SelectedElement.is_alive()) {
            bool l_HasLayout = m_SelectedElement.has_component(
                Core::UI::Component::Layout::type_id());
            if (Gui::ToggleButtonSimple("Layout##Layouttoggle",
                                        &l_HasLayout)) {
              if (l_HasLayout) {
                Core::UI::Component::Layout::make(m_SelectedElement);
              } else {
                Core::UI::Component::Layout(
                    m_SelectedElement.get_component(
                        Core::UI::Component::Layout::type_id()))
                    .destroy();
              }
              set_selected_element(m_SelectedElement);
            }
            ImGui::Dummy(ImVec2(0, 4.0f));

            show_line("Clickthrough", [&]() -> bool {
              bool l_ClickThrough =
                  m_SelectedElement.is_click_passthrough();
              if (Gui::Checkbox("##clickthroughelement",
                                &l_ClickThrough)) {
                m_SelectedElement.set_click_passthrough(
                    l_ClickThrough);
                return true;
              }
              return false;
            });

            for (auto it = m_DetailsSections.begin();
                 it != m_DetailsSections.end(); ++it) {
              it->render(LOW_DELTA_TIME);
            }
          }
        }
        ImGui::EndChild();
      }
      ImGui::EndChild();

      ImGui::SameLine();

      // ----- Right side -----
      ImGui::BeginChild("RightPane", ImVec2(0.0f, 0.0f),
                        ImGuiChildFlags_Borders);
      {

        if (m_Mode == Mode::Widget) {
          render_viewport();
        } else {
          m_VisualScriptEditor.render(p_Delta);
        }
      }
      ImGui::EndChild();
    }

    void UiWidgetEditor::render_viewport()
    {
      const float l_Delta = LOW_DELTA_TIME;
      const ImVec2 l_Avail = ImGui::GetContentRegionAvail();

      if (m_Viewport->m_Instance.is_alive()) {
        Core::UI::Element l_Root = m_Viewport->m_Instance.get_root();
        Core::UI::Component::Display l_RootDisplay =
            l_Root.get_display();

        l_RootDisplay.pixel_position(l_Avail.x / 2.0f,
                                     l_Avail.y / 2.0f);
      }

      ImGuiIO &l_Io = ImGui::GetIO();

      if (m_Viewport->is_hovered()) {

        if (l_Io.MouseWheel != 0.0f) {
          float l_ZoomLevel =
              m_Viewport->m_RenderView.get_ui_camera_zoom();
          l_ZoomLevel = Math::Util::clamp(
              l_ZoomLevel * (1.0f + l_Io.MouseWheel * 0.1f), 0.1f,
              8.0f);
          m_Viewport->m_RenderView.set_ui_camera_zoom(l_ZoomLevel);
        }

        if (ImGui::IsMouseDown(ImGuiMouseButton_Right)) {
          const ImVec2 l_MouseDelta = l_Io.MouseDelta;

          if (l_MouseDelta.x != 0.0f || l_MouseDelta.y != 0.0f) {
            const ImVec2 l_MoveDelta =
                l_MouseDelta * PAN_SPEED * l_Delta;
            Math::Vector2 l_Pan =
                m_Viewport->m_RenderView.get_ui_camera_position();
            l_Pan += Math::Vector2(-l_MoveDelta.x, l_MoveDelta.y);
            m_Viewport->m_RenderView.set_ui_camera_position(l_Pan);
          }
        }
      }

      m_Viewport->set_dimensions(l_Avail.x, l_Avail.y);
      m_Viewport->tick(LOW_DELTA_TIME);

      if (m_SelectedElement.is_alive()) {
        Core::UI::Component::Display l_Display =
            m_SelectedElement.get_display();

        TransformGizmoConfig l_GizmoConfig;
        l_GizmoConfig.operation = TransformGizmoOperation::Translate;
        l_GizmoConfig.local = false;
        l_GizmoConfig.set_viewport(
            *m_Viewport, TransformGizmoViewportMatrices::Ui2D);

        Util::List<Core::UI::Component::Display> l_Displays;
        l_Displays.push_back(l_Display);
        render_transform_gizmo(l_GizmoConfig, l_Displays);
      }
    }

    void UiWidgetEditor::add_section(Util::Handle p_Handle)
    {
      Util::RTTI::TypeInfo &l_TypeInfo =
          Util::Handle::get_type_info(p_Handle.get_type());

      if (!l_TypeInfo.is_alive(p_Handle)) {
        return;
      }

      HandlePropertiesSection l_Section(p_Handle, true);
      l_Section.render_footer = nullptr;

      m_DetailsSections.push_back(l_Section);
    }

    void
    UiWidgetEditor::set_selected_element(Core::UI::Element p_Element)
    {
      m_SelectedElement = p_Element;
      m_DetailsSections.clear();

      if (!p_Element.is_alive()) {
        return;
      }

      for (auto it = p_Element.get_components().begin();
           it != p_Element.get_components().end(); ++it) {
        add_section(it->second);
      }
    }

    UiWidgetEditor::BindingContext
        UiWidgetEditor::ms_CurrentBindingContext;

    Core::UI::WidgetAsset
    UiWidgetEditor::resolve_widget_asset(Util::Handle p_Handle)
    {
      if (!Util::Handle::is_registered_type(p_Handle.get_type())) {
        return Util::Handle::DEAD;
      }

      Util::RTTI::TypeInfo &l_TypeInfo =
          Util::Handle::get_type_info(p_Handle.get_type());

      auto l_ElemPropPos = l_TypeInfo.properties.find(N(element));
      if (l_ElemPropPos == l_TypeInfo.properties.end()) {
        return Util::Handle::DEAD;
      }

      Core::UI::Element l_Element =
          *(Core::UI::Element *)l_ElemPropPos->second.get_return(
              p_Handle);
      if (!l_Element.is_alive()) {
        return Util::Handle::DEAD;
      }

      Core::UI::WidgetInstance l_WidgetInstance =
          l_Element.get_widget_instance();
      if (!l_WidgetInstance.is_alive()) {
        return Util::Handle::DEAD;
      }

      return l_WidgetInstance.get_asset();
    }

    bool UiWidgetEditor::has_active_binding(Util::Handle p_Handle,
                                            Util::Name p_PropertyName)
    {
      Core::UI::WidgetAsset l_Asset = resolve_widget_asset(p_Handle);
      if (!l_Asset.is_alive()) {
        return false;
      }
      return l_Asset.has_binding(p_Handle, p_PropertyName);
    }

    void UiWidgetEditor::open_binding_popup(Util::Handle p_Handle,
                                            Util::Name p_PropertyName)
    {
      if (ms_CurrentBindingContext.active) {
        LOW_LOG_WARN << "Cannot open binding popup with binding "
                        "already in process."
                     << LOW_LOG_END;
        return;
      }
      if (!Util::Handle::is_registered_type(p_Handle.get_type())) {
        LOW_LOG_WARN << "Cannot bind dead handle." << LOW_LOG_END;
        return;
      }

      ms_CurrentBindingContext.property_name = p_PropertyName;
      ms_CurrentBindingContext.handle = p_Handle;

      Util::RTTI::TypeInfo &l_TypeInfo =
          Util::Handle::get_type_info(p_Handle.get_type());

      auto l_PropPos = l_TypeInfo.properties.find(p_PropertyName);

      if (l_PropPos == l_TypeInfo.properties.end()) {
        LOW_LOG_WARN
            << "Cannot bind handle with property that does not exist."
            << LOW_LOG_END;
        return;
      }

      auto l_ElemPropPos = l_TypeInfo.properties.find(N(element));

      if (l_ElemPropPos == l_TypeInfo.properties.end()) {
        LOW_LOG_WARN
            << "Cannot bind handle that is not a ui component."
            << LOW_LOG_END;
        return;
      }

      Core::UI::Element l_Element =
          *(Core::UI::Element *)l_ElemPropPos->second.get_return(
              p_Handle);

      if (!l_Element.is_alive()) {
        LOW_LOG_WARN << "Cannot bind with dead element."
                     << LOW_LOG_END;
        return;
      }

      Core::UI::WidgetInstance l_WidgetInstance =
          l_Element.get_widget_instance();
      LOW_ASSERT_ERROR_RETURN(
          l_WidgetInstance.is_alive(),
          "Cannot bind based on dead widget instance.");
      Core::UI::WidgetAsset l_WidgetAsset =
          l_WidgetInstance.get_asset();
      LOW_ASSERT_ERROR_RETURN(
          l_WidgetAsset.is_alive(),
          "Cannot bind based on dead widget asset.");

      Core::UI::Controller l_Controller =
          l_WidgetAsset.get_controller();
      LOW_ASSERT_ERROR_RETURN(
          l_Controller.is_alive(),
          "Cannot bind based on dead UI controller.");

      ms_CurrentBindingContext.local_id = l_Element.get_local_id();
      ms_CurrentBindingContext.controller = l_Controller;
      ms_CurrentBindingContext.asset = l_WidgetAsset;
      ms_CurrentBindingContext.property_info = l_PropPos->second;

      ms_CurrentBindingContext.active = true;
      ms_CurrentBindingContext.pending = true;

      l_Controller.fill_binding_options(
          ms_CurrentBindingContext.binding_options);
    }

    static bool
    types_compatible(const u32 p_PropertyType,
                     const Core::UI::BindingOption &p_Option)
    {

      if (p_PropertyType == Util::RTTI::PropertyType::COLOR &&
          p_Option.property_type ==
              Util::RTTI::PropertyType::VECTOR4) {
        return true;
      }
      if (p_PropertyType == Util::RTTI::PropertyType::COLORRGB &&
          p_Option.property_type ==
              Util::RTTI::PropertyType::VECTOR3) {
        return true;
      }

      return p_PropertyType == p_Option.property_type;
    }

    void UiWidgetEditor::render_binding_popup(const float p_Delta)
    {
      if (!ms_CurrentBindingContext.active ||
          ms_CurrentBindingContext.asset != m_Handle) {
        return;
      }

      static const char *l_PopupId = "Bind to Controller Variable";
      static char l_SearchBuffer[128];

      if (ms_CurrentBindingContext.pending) {
        ImGui::OpenPopup(l_PopupId);
        ms_CurrentBindingContext.pending = false;
        l_SearchBuffer[0] = '\0';
      }

      const Gui::Theme &l_Theme = Gui::theme_get_current();

      ImGui::SetNextWindowSize(ImVec2(520.0f, 480.0f),
                               ImGuiCond_FirstUseEver);
      if (ImGui::BeginPopupModal(l_PopupId)) {
        Gui::Heading2(LOW_GUI_ICON_CONTROLLER
                      " Bind to Controller Variable");

        ImGui::Dummy({0.0f, 2.0f});

        ImGui::TextColored(Gui::color_to_imvec4(l_Theme.subtext),
                           "Property");
        ImGui::SameLine();
        ImGui::TextUnformatted(
            ms_CurrentBindingContext.property_name.c_str());

        ImGui::TextColored(Gui::color_to_imvec4(l_Theme.subtext),
                           "Controller");
        ImGui::SameLine();
        if (ms_CurrentBindingContext.controller
                .is_script_controller() &&
            ms_CurrentBindingContext.asset.has_custom_controller()) {
          ImGui::Text(
              "Custom for %s",
              ms_CurrentBindingContext.asset.get_name().c_str());
        } else {
          ImGui::TextUnformatted(
              ms_CurrentBindingContext.controller.get_name().c_str());
        }

        ImGui::Dummy({0.0f, LOW_EDITOR_SPACING});
        ImGui::Separator();
        ImGui::Dummy({0.0f, LOW_EDITOR_SPACING});

        Gui::SearchField("##binding_search", l_SearchBuffer, 128);

        ImGui::Dummy({0.0f, 4.0f});

        ImGui::BeginChild(
            "##binding_options",
            ImVec2(0.0f, ImGui::GetContentRegionAvail().y - 34.0f),
            true);

        const Util::String l_Search = l_SearchBuffer;
        bool l_AnyVisible = false;
        if (ImGui::BeginTable(
                "##binding_options_table", 2,
                ImGuiTableFlags_RowBg |
                    ImGuiTableFlags_SizingStretchProp)) {
          ImGui::TableSetupColumn("Name",
                                  ImGuiTableColumnFlags_WidthStretch);
          ImGui::TableSetupColumn(
              "##bind", ImGuiTableColumnFlags_WidthFixed, 70.0f);

          for (const Core::UI::BindingOption &i_Option :
               ms_CurrentBindingContext.binding_options) {
            if (!types_compatible(
                    ms_CurrentBindingContext.property_info.type,
                    i_Option)) {
              continue;
            }
            const Util::String l_Name = i_Option.name.c_str();
            if (!l_Search.empty() &&
                l_Name.find(l_Search) == Util::String::npos) {
              continue;
            }
            l_AnyVisible = true;

            ImGui::PushID(i_Option.name.c_str());
            ImGui::TableNextRow();

            ImGui::TableSetColumnIndex(0);
            ImGui::AlignTextToFramePadding();
            ImGui::Text(ICON_LC_LINK " %s", l_Name.c_str());

            ImGui::TableSetColumnIndex(1);
            if (ms_CurrentBindingContext.asset.has_binding(
                    ms_CurrentBindingContext.handle,
                    ms_CurrentBindingContext.property_name)) {
              if (Gui::Button("Unbind", false, LOW_GUI_ICON_DELETE,
                              l_Theme.error)) {
                ms_CurrentBindingContext.asset.clear_bindings(
                    ms_CurrentBindingContext.handle,
                    ms_CurrentBindingContext.property_name);
                ms_CurrentBindingContext.active = false;
                ImGui::CloseCurrentPopup();
              }
            } else {
              if (Gui::Button("Bind", false, nullptr,
                              l_Theme.controller)) {
                ms_CurrentBindingContext.asset.create_binding(
                    i_Option.name, ms_CurrentBindingContext.handle,
                    ms_CurrentBindingContext.property_name);
                ms_CurrentBindingContext.active = false;
                ImGui::CloseCurrentPopup();
              }
            }

            ImGui::PopID();
          }

          ImGui::EndTable();
        }

        if (!l_AnyVisible) {
          const char *l_EmptyMessage =
              ms_CurrentBindingContext.binding_options.empty()
                  ? "No bindable controller variables found."
                  : "No results match your search.";
          ImGui::TextColored(
              Gui::color_to_imvec4(l_Theme.textDisabled), "%s",
              l_EmptyMessage);
        }

        ImGui::EndChild();

        ImGui::Dummy({0.0f, 4.0f});

        if (Gui::Button("Cancel")) {
          ms_CurrentBindingContext.active = false;
          ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
      }
    }
  } // namespace Editor
} // namespace Low
