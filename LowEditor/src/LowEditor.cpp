#include "LowEditor.h"

#include "LowCoreConvexHullCollider.h"
#include "LowCoreDirectionalLight.h"
#include "LowCoreScriptAssetGenerator.h"
#include "LowEditorInternal.h"
#include "LowEditorMetadata.h"
#include "LowEditorVisualScripting.h"
#include "LowRendererEditorImage.h"
#include "LowRendererMesh.h"
#include "LowRendererMeshResource.h"
#include "LowRendererFont.h"
#include "LowRendererFontResource.h"
#include "LowRendererResourceImporter.h"
#include "LowRendererResourceManager.h"
#include "LowRendererTexture.h"
#include "LowRendererTextureResource.h"

#include "LowUtilAssert.h"
#include "LowUtilAssetManager.h"
#include "LowUtilHandle.h"
#include "LowUtilJobManager.h"
#include "LowUtil.h"
#include "LowUtilProfiler.h"
#include "LowUtilFileIO.h"
#include "LowUtilLogger.h"
#include "LowUtilFileSystem.h"
#include "LowUtilSerialization.h"

#include "LowCorePrefabInstance.h"
#include "LowCoreBoxCollider.h"
#include "LowCoreCharacterController.h"
#include "LowCoreDebugGeometry.h"
#include "LowCoreMeshRenderer.h"
#include "LowCoreNavmeshAgent.h"
#include "LowCorePointLight.h"
#include "LowCoreScriptAsset.h"
#include "LowCoreScripting.h"
#include "LowCoreScriptModule.h"
#include "LowCoreSphereCollider.h"
#include "LowCoreTransform.h"
#include "LowCoreUiWidgetAsset.h"
#include "LowCoreUiText.h"
#include "LowCoreUiImage.h"
#include "LowCoreCamera.h"
#include "LowCoreConvexHullCollider.h"
#include "LowCoreGameMode.h"

#include "LowGuiThemes.h"
#include "LowGuiIcons.h"
#include "LowGuiFonts.h"

#include "LowEditorMainWindow.h"
#include "LowEditorCommonOperations.h"
#include "LowEditorAssetCreation.h"
#include "LowEditorDetailsWidget.h"
#include "LowEditorEditingWidget.h"
#include "LowEditorTypeEditor.h"
#include "LowEditorNotifications.h"
#include "LowEditorScriptWidget.h"
#include "LowEditorSimpleAssetEditors.h"
#include "LowEditorUiWidgetEditor.h"
#include "LowEditorViewportRendering.h"
#include "LowEditorVisualScriptAssetBuilder.h"
#include "LowEditorVisualScriptEditor.h"
#include "LowEditorConvexHullColliderTypeEditor.h"
#include "LowEditorEditingLayerHelpers.h"
#include "LowEditorGameModeTypeEditor.h"

#include "imgui.h"
#include "imgui_internal.h"

#include <corecrt_io.h>
#include <filesystem>

void register_loweditor();

namespace Low {
  namespace Editor {
    float g_DirectoryUpdateTimer = 2.0f;

    ChangeList g_ChangeList;

    Util::Map<uint16_t, TypeMetadata> g_TypeMetadata;
    Util::List<EnumMetadata> g_EnumMetadata;

    Util::Map<Util::Name, Util::Variant> g_UserSettings;

    // LEGACY: enum based lookups, remove with the asset widget
    // migration
    Util::Map<AssetType, Math::Color> g_AssetTypeColor;
    Util::Map<AssetType, Util::String> g_AssetTypeName;
    Util::Map<AssetType, Renderer::EditorImage>
        g_AssetTypeEditorImage;

    Math::Color get_color_for_asset_type(
        const Util::Identifier p_AssetTypeIdentifier)
    {

      const AssetTypeMetadata *l_AssetType =
          find_asset_type(p_AssetTypeIdentifier);

      if (l_AssetType) {
        return l_AssetType->get_color();
      } else {
        return Math::Color(.2, .2, .2, 1);
      }
    }
    Util::String
    get_asset_type_name(const Util::Identifier p_AssetTypeIdentifier)
    {
      const AssetTypeMetadata *l_AssetType =
          find_asset_type(p_AssetTypeIdentifier);

      if (l_AssetType) {
        return l_AssetType->get_display_name();
      } else {
        return "Unknown asset type";
      }
    }
    Renderer::EditorImage get_editor_image_for_asset_type(
        const Util::Identifier p_AssetTypeIdentifier)
    {
      const AssetTypeMetadata *l_AssetType =
          find_asset_type(p_AssetTypeIdentifier);

      if (l_AssetType) {
        return l_AssetType->get_editor_image_for_handle(
            Util::Handle::DEAD);
      } else {
        // PERF: cache this and not search it every frame
        return Renderer::EditorImage::find_by_name(N(filetype_file));
      }
    }

    Util::List<Util::Handle> g_SelectedHandles;

    static Util::String g_LayoutPath = "";

    struct EditorJob
    {
      Util::String title;
      Util::Future<void> future;
      bool submitted;
      std::function<void()> func;

      bool is_ready()
      {
        return future.wait_for(std::chrono::seconds(0)) ==
               std::future_status::ready;
      }

      EditorJob(Util::String p_String, std::function<void()> p_Func)
          : title(p_String), submitted(false), func(p_Func)
      {
      }
    };

    static void register_handle_viewport_renderers()
    {
      const float l_BillboardSize = 0.5f;

      {
        ViewportHandleRenderer l_Renderer;
        l_Renderer.render =
            [](const ViewportHandleRenderContext &p_Context) {
              Core::Entity l_Entity = p_Context.handle.get_id();
              if (!l_Entity.is_alive()) {
                return;
              }

              ViewportEntityRenderer::show(p_Context.render_view,
                                           l_Entity,
                                           p_Context.selected);
            };

        ViewportHandleRenderer::register_renderer<Core::Entity>(
            100, l_Renderer);
      }

      {
        ViewportEntityRenderer l_Renderer;
        l_Renderer.render =
            [](const ViewportHandleRenderContext &p_Context) {};

        ViewportEntityRenderer::register_component_renderer<
            Core::Component::MeshRenderer>(1000, l_Renderer);
      }

      {
        ViewportEntityRenderer l_Renderer;
        l_Renderer.render =
            [l_BillboardSize](
                const ViewportHandleRenderContext &p_Context) {
              Core::Component::Transform l_Transform =
                  p_Context.handle.get_id();
              if (!l_Transform.is_alive()) {
                return;
              }

              static Renderer::EditorImage l_EntityIcon =
                  Util::Handle::DEAD;
              if (!l_EntityIcon.is_alive()) {
                l_EntityIcon =
                    Renderer::EditorImage::find_by_name(N(entity));
              }

              const float l_ScreenSpaceAdjustment =
                  Core::DebugGeometry::screen_space_multiplier(
                      p_Context.render_view,
                      l_Transform.get_world_position());

              Core::DebugGeometry::render_spherical_billboard(
                  l_Transform.get_world_position(),
                  l_BillboardSize * l_ScreenSpaceAdjustment,
                  l_EntityIcon, p_Context.entity);
            };

        ViewportEntityRenderer::register_component_renderer<
            Core::Component::Transform>(0, l_Renderer);
      }

      {
        ViewportEntityRenderer l_Renderer;
        l_Renderer.render =
            [l_BillboardSize](
                const ViewportHandleRenderContext &p_Context) {
              Core::Component::Transform l_Transform =
                  p_Context.entity.get_transform();
              if (!l_Transform.is_alive()) {
                return;
              }

              static Renderer::EditorImage l_Icon =
                  Util::Handle::DEAD;
              if (!l_Icon.is_alive()) {
                l_Icon =
                    Renderer::EditorImage::find_by_name(N(camera));
              }

              const float l_ScreenSpaceAdjustment =
                  Core::DebugGeometry::screen_space_multiplier(
                      p_Context.render_view,
                      l_Transform.get_world_position());

              Core::DebugGeometry::render_spherical_billboard(
                  l_Transform.get_world_position(),
                  l_BillboardSize * l_ScreenSpaceAdjustment, l_Icon,
                  p_Context.entity);
            };
        l_Renderer.render_selected =
            [](const ViewportHandleRenderContext &p_Context) {};

        ViewportEntityRenderer::register_component_renderer<
            Core::Component::Camera>(100, l_Renderer);
      }

      {
        ViewportEntityRenderer l_Renderer;
        l_Renderer.render =
            [l_BillboardSize](
                const ViewportHandleRenderContext &p_Context) {
              Core::Component::Transform l_Transform =
                  p_Context.entity.get_transform();
              if (!l_Transform.is_alive()) {
                return;
              }

              static Renderer::EditorImage l_Icon =
                  Util::Handle::DEAD;
              if (!l_Icon.is_alive()) {
                l_Icon = Renderer::EditorImage::find_by_name(N(sun));
              }

              const float l_ScreenSpaceAdjustment =
                  Core::DebugGeometry::screen_space_multiplier(
                      p_Context.render_view,
                      l_Transform.get_world_position());

              Core::DebugGeometry::render_spherical_billboard(
                  l_Transform.get_world_position(),
                  l_BillboardSize * l_ScreenSpaceAdjustment, l_Icon,
                  p_Context.entity);
            };
        l_Renderer.render_selected =
            [](const ViewportHandleRenderContext &p_Context) {};

        ViewportEntityRenderer::register_component_renderer<
            Core::Component::DirectionalLight>(100, l_Renderer);
      }

      {
        ViewportEntityRenderer l_Renderer;
        l_Renderer.render =
            [l_BillboardSize](
                const ViewportHandleRenderContext &p_Context) {
              Core::Component::Transform l_Transform =
                  p_Context.entity.get_transform();
              if (!l_Transform.is_alive()) {
                return;
              }

              static Renderer::EditorImage l_PointLightIcon =
                  Util::Handle::DEAD;
              if (!l_PointLightIcon.is_alive()) {
                l_PointLightIcon =
                    Renderer::EditorImage::find_by_name(
                        N(point_light));
              }

              const float l_ScreenSpaceAdjustment =
                  Core::DebugGeometry::screen_space_multiplier(
                      p_Context.render_view,
                      l_Transform.get_world_position());

              Core::DebugGeometry::render_spherical_billboard(
                  l_Transform.get_world_position(),
                  l_BillboardSize * l_ScreenSpaceAdjustment,
                  l_PointLightIcon, p_Context.entity);
            };
        l_Renderer.render_selected =
            [](const ViewportHandleRenderContext &p_Context) {
              Core::Component::Transform l_Transform =
                  p_Context.entity.get_transform();
              Core::Component::PointLight l_PointLight =
                  p_Context.handle.get_id();
              if (!l_Transform.is_alive() ||
                  !l_PointLight.is_alive()) {
                return;
              }

              Math::Sphere l_Sphere;
              l_Sphere.position = l_Transform.get_world_position();
              l_Sphere.radius = l_PointLight.get_range();

              Core::DebugGeometry::render_sphere(
                  l_Sphere, Math::Color(1.0f, 1.0f, 0.0f, 1.0f),
                  false, true);
            };

        ViewportEntityRenderer::register_component_renderer<
            Core::Component::PointLight>(100, l_Renderer);
      }

      {
        ViewportEntityRenderer l_Renderer;
        l_Renderer.render_selected =
            [](const ViewportHandleRenderContext &p_Context) {
              Core::Component::Transform l_Transform =
                  p_Context.entity.get_transform();
              Core::Component::BoxCollider l_BoxCollider =
                  p_Context.handle.get_id();
              if (!l_Transform.is_alive() ||
                  !l_BoxCollider.is_alive()) {
                return;
              }

              Math::Box l_Box;
              Math::Vector3 l_WorldScale =
                  l_Transform.get_world_scale();
              l_Box.position =
                  l_Transform.get_world_position() +
                  (l_Transform.get_world_rotation() *
                   (l_BoxCollider.get_center() * l_WorldScale));
              l_Box.rotation = l_Transform.get_world_rotation() *
                               l_BoxCollider.get_rotation();
              l_Box.halfExtents =
                  l_BoxCollider.get_half_extents() * l_WorldScale;

              Core::DebugGeometry::render_box(
                  l_Box, Math::Color(0.0f, 1.0f, 0.0f, 1.0f), false,
                  true);
            };

        ViewportEntityRenderer::register_component_renderer<
            Core::Component::BoxCollider>(10, l_Renderer);
      }

      {
        ViewportEntityRenderer l_Renderer;
        l_Renderer.render_selected =
            [](const ViewportHandleRenderContext &p_Context) {
              Core::Component::Transform l_Transform =
                  p_Context.entity.get_transform();
              Core::Component::SphereCollider l_SphereCollider =
                  p_Context.handle.get_id();
              if (!l_Transform.is_alive() ||
                  !l_SphereCollider.is_alive()) {
                return;
              }

              Math::Sphere l_Sphere;
              l_Sphere.position = l_Transform.get_world_position() +
                                  (l_Transform.get_world_rotation() *
                                   l_SphereCollider.get_center());
              l_Sphere.radius = l_SphereCollider.get_radius();

              Core::DebugGeometry::render_sphere(
                  l_Sphere, Math::Color(0.0f, 1.0f, 0.0f, 1.0f),
                  false, true);
            };

        ViewportEntityRenderer::register_component_renderer<
            Core::Component::SphereCollider>(10, l_Renderer);
      }

      {
        ViewportEntityRenderer l_Renderer;
        l_Renderer.render_selected =
            [](const ViewportHandleRenderContext &p_Context) {
              Core::Component::Transform l_Transform =
                  p_Context.entity.get_transform();
              Core::Component::CharacterController
                  l_CharacterController = p_Context.handle.get_id();
              if (!l_Transform.is_alive() ||
                  !l_CharacterController.is_alive()) {
                return;
              }

              Math::Cylinder l_Capsule;
              l_Capsule.position =
                  l_Transform.get_world_position() +
                  (l_Transform.get_world_rotation() *
                   l_CharacterController.get_center());
              l_Capsule.rotation = l_Transform.get_world_rotation();
              l_Capsule.radius = l_CharacterController.get_radius();
              l_Capsule.height = l_CharacterController.get_height();

              Core::DebugGeometry::render_capsule(
                  l_Capsule, Math::Color(0.0f, 0.75f, 1.0f, 1.0f),
                  false, true);
            };

        ViewportEntityRenderer::register_component_renderer<
            Core::Component::CharacterController>(10, l_Renderer);
      }

      {
        ViewportEntityRenderer l_Renderer;
        l_Renderer.render_selected =
            [](const ViewportHandleRenderContext &p_Context) {
              Core::Component::Transform l_Transform =
                  p_Context.entity.get_transform();
              Core::Component::NavmeshAgent l_NavmeshAgent =
                  p_Context.handle.get_id();
              if (!l_Transform.is_alive() ||
                  !l_NavmeshAgent.is_alive()) {
                return;
              }

              Math::Cylinder l_Cylinder;
              l_Cylinder.height = l_NavmeshAgent.get_height();
              l_Cylinder.radius = l_NavmeshAgent.get_radius();
              l_Cylinder.position = l_Transform.get_world_position();
              l_Cylinder.position += l_NavmeshAgent.get_offset();
              l_Cylinder.position.y += l_Cylinder.height / 2.0f;
              l_Cylinder.rotation =
                  Math::Quaternion(1.0f, 0.0f, 0.0f, 0.0f);

              Core::DebugGeometry::render_cylinder(
                  l_Cylinder, Math::Color(1.0f, 0.0f, 1.0f, 1.0f),
                  false, true);
            };

        ViewportEntityRenderer::register_component_renderer<
            Core::Component::NavmeshAgent>(10, l_Renderer);
      }

      {
        ViewportHandleRenderer l_Renderer;
        l_Renderer.render =
            [l_BillboardSize](
                const ViewportHandleRenderContext &p_Context) {
              if (!p_Context.selected) {
                return;
              }

              Core::Region l_Region = p_Context.handle.get_id();
              if (!l_Region.is_alive() ||
                  !l_Region.is_streaming_enabled()) {
                return;
              }

              Math::Cylinder l_StreamingCylinder;
              l_StreamingCylinder.position =
                  l_Region.get_streaming_position();
              l_StreamingCylinder.radius =
                  l_Region.get_streaming_radius();
              l_StreamingCylinder.height = 75.0f;
              l_StreamingCylinder.rotation =
                  Math::Quaternion(1.0f, 0.0f, 0.0f, 0.0f);

              Core::DebugGeometry::render_cylinder(
                  l_StreamingCylinder,
                  Math::Color(1.0f, 1.0f, 0.0f, 1.0f), true, true);
              Core::DebugGeometry::render_cylinder(
                  l_StreamingCylinder,
                  Math::Color(1.0f, 1.0f, 0.0f, 0.1f), true, false);

              const float l_ScreenSpaceAdjustment =
                  Core::DebugGeometry::screen_space_multiplier(
                      p_Context.render_view,
                      l_Region.get_streaming_position());

              Core::DebugGeometry::render_spherical_billboard(
                  l_Region.get_streaming_position(),
                  l_BillboardSize * l_ScreenSpaceAdjustment,
                  Util::Handle::DEAD, Util::Handle::DEAD);
            };

        ViewportHandleRenderer::register_renderer<Core::Region>(
            100, l_Renderer);
      }
    }

    Util::Queue<EditorJob> g_EditorJobQueue;

    static bool regenerate_visual_script_source(
        const Util::AssetManager::BundleFileDesc &p_File,
        Util::Handle p_Handle)
    {
      Core::ScriptAsset l_Script = p_Handle;

      if (!l_Script.is_alive()) {
        return false;
      }

      if (l_Script.get_generator() !=
          Core::Scripting::AssetGenerator::VISUALSCRIPT) {
        return false;
      }

      const u64 l_Uid =
          VisualScript::Registry::find_unique_id_by_script(l_Script);

      if (l_Uid == 0) {
        return false;
      }

      VisualScript::Registry::add_pending(l_Uid);
    }

    static Util::String import_mesh_asset(const Util::String &p_Path)
    {
      std::filesystem::path l_FilePath(p_Path.c_str());
      const Util::String l_Output =
          l_FilePath.replace_extension("").string().c_str();
      if (!Renderer::ResourceImporter::import_mesh(p_Path,
                                                   l_Output)) {
        LOW_LOG_ERROR << "Failed to import mesh." << LOW_LOG_END;
        return "";
      }

      return l_Output + ".meshresource.yaml";
    }

    static bool regenerate_mesh_file(
        const Util::AssetManager::BundleFileDesc &p_File,
        Util::Handle p_Handle)
    {
      Renderer::Mesh l_Mesh = p_Handle.get_id();
      if (!l_Mesh.is_alive()) {
        return false;
      }

      Renderer::MeshResource l_Resource = l_Mesh.get_resource();
      if (!l_Resource.is_alive() ||
          !Util::FileIO::file_exists_sync(
              l_Resource.get_source_file().c_str())) {
        return false;
      }

      import_mesh_asset(l_Resource.get_source_file());
      return true;
    }

    static Util::String
    import_texture_asset(const Util::String &p_Path)
    {
      std::filesystem::path l_FilePath(p_Path.c_str());

      if (Util::FileSystem::is_file_in_directory(
              l_FilePath,
              std::filesystem::path(
                  Util::get_project().editorImagesPath.c_str()),
              true)) {
        return "";
      }

      const Util::String l_Output =
          l_FilePath.replace_extension("").string().c_str();
      if (!Renderer::ResourceImporter::import_texture(p_Path,
                                                      l_Output)) {
        LOW_LOG_ERROR << "Failed to import texture." << LOW_LOG_END;
        return "";
      }

      return l_Output + ".texresource.yaml";
    }

    static bool regenerate_texture_file(
        const Util::AssetManager::BundleFileDesc &p_File,
        Util::Handle p_Handle)
    {
      Renderer::Texture l_Texture = p_Handle.get_id();
      if (!l_Texture.is_alive()) {
        return false;
      }

      Renderer::TextureResource l_Resource = l_Texture.get_resource();
      if (!l_Resource.is_alive() ||
          !Util::FileIO::file_exists_sync(
              l_Resource.get_source_file().c_str())) {
        return false;
      }

      import_texture_asset(l_Resource.get_source_file());
      return true;
    }

    static Util::String import_font_asset(const Util::String &p_Path)
    {
      std::filesystem::path l_FilePath(p_Path.c_str());
      const Util::String l_Output =
          l_FilePath.replace_extension("").string().c_str();
      if (!Renderer::ResourceImporter::import_font(p_Path,
                                                   l_Output)) {
        LOW_LOG_ERROR << "Failed to import font." << LOW_LOG_END;
        return "";
      }

      return l_Output + ".fontresource.yaml";
    }

    static bool regenerate_font_file(
        const Util::AssetManager::BundleFileDesc &p_File,
        Util::Handle p_Handle)
    {
      Renderer::Font l_Font = p_Handle.get_id();
      if (!l_Font.is_alive()) {
        return false;
      }

      Renderer::FontResource l_Resource = l_Font.get_resource();
      if (!l_Resource.is_alive() ||
          !Util::FileIO::file_exists_sync(
              l_Resource.get_source_file().c_str())) {
        return false;
      }

      return !import_font_asset(l_Resource.get_source_file()).empty();
    }

    static Util::String
    get_script_sidecar_path(Core::ScriptAsset p_Asset)
    {
      Util::String l_SidecarPath = Util::get_project().assetCachePath;
      l_SidecarPath += "/" +
                       Util::hash_to_string(p_Asset.get_unique_id()) +
                       ".script.yaml";
      return l_SidecarPath;
    }

    static void
    register_script_bundle(Core::ScriptAsset p_Asset,
                           const Util::String p_SourcePath)
    {
      Util::AssetManager::register_bundle(
          Util::AssetManager::BundleBuilder(p_Asset.get_id())
              .file(p_SourcePath, N(source),
                    Util::AssetManager::OnMissingPolicy::DeleteBundle)
              .file(get_script_sidecar_path(p_Asset), N(sidecar),
                    Util::AssetManager::OnMissingPolicy::Regenerate)
              .build());
    }

    static Util::String
    import_script_asset(const Util::String &p_Path)
    {
      Core::ScriptAsset l_Asset =
          Util::AssetManager::find_by_path<Core::ScriptAsset>(p_Path);
      const bool l_Reimport = l_Asset.is_alive();

      if (l_Reimport &&
          l_Asset.get_generator() ==
              Core::Scripting::AssetGenerator::VISUALSCRIPT) {
        return get_script_sidecar_path(l_Asset);
      }

      const Util::String l_FileName =
          Util::PathHelper::get_base_name_no_ext(p_Path);
      if (!l_Asset.is_alive()) {
        l_Asset =
            Core::ScriptAsset::make(LOW_NAME(l_FileName.c_str()));
        l_Asset.set_generator(
            Core::Scripting::AssetGenerator::USERAUTHORED);
      }

      const Util::String l_SidecarPath =
          get_script_sidecar_path(l_Asset);

      const Util::String l_StoragePath =
          Util::to_project_relative_path(p_Path);

      if (l_Reimport) {
        const bool l_NeedsRewrite =
            l_Asset.get_source_path() != l_StoragePath ||
            !Util::FileIO::file_exists_sync(l_SidecarPath.c_str());
        if (l_NeedsRewrite) {
          l_Asset.set_source_path(l_StoragePath);

          Util::Serial::Node l_OutNode;
          l_Asset.serialize(l_OutNode);
          Util::Serial::write_yaml_file(l_SidecarPath.c_str(),
                                        l_OutNode);
        }
      } else {
        l_Asset.set_source_path(l_StoragePath);
        l_Asset.set_module(
            Core::Scripting::Module::find_by_name(N(low.misc)));

        Util::Serial::Node l_OutNode;
        l_Asset.serialize(l_OutNode);
        Util::Serial::write_yaml_file(l_SidecarPath.c_str(),
                                      l_OutNode);
      }

      register_script_bundle(l_Asset, p_Path);
      Core::Scripting::build_module(l_Asset.get_module());

      return l_SidecarPath;
    }

    static bool regenerate_script_sidecar(
        const Util::AssetManager::BundleFileDesc &p_File,
        Util::Handle p_Handle)
    {
      Core::ScriptAsset l_Asset = p_Handle.get_id();
      if (!l_Asset.is_alive() ||
          !Util::FileIO::file_exists_sync(
              l_Asset.get_full_path().c_str())) {
        return false;
      }

      import_script_asset(l_Asset.get_full_path());
      return true;
    }

    static bool g_ScriptAssetImportersRegistered = false;

    static void register_core_asset_importers()
    {
      Util::AssetManager::AssetImporterBuilder l_MeshBuilder(
          N(Mesh), Renderer::Mesh::IDENTIFIER);
      l_MeshBuilder.add_raw_suffix(".obj")
          .add_raw_suffix(".glb")
          .add_raw_suffix(".fbx")
          .add_import_directory(Util::get_project().dataPath, true,
                                true)
          .importer(import_mesh_asset);

      Util::AssetManager::register_asset_importer(
          l_MeshBuilder.build());

      Util::AssetManager::register_regenerator(
          Renderer::Mesh::type_id(), N(manifest),
          regenerate_mesh_file);
      Util::AssetManager::register_regenerator(
          Renderer::Mesh::type_id(), N(sidecar),
          regenerate_mesh_file);
      Util::AssetManager::register_regenerator(
          Renderer::Mesh::type_id(), N(mesh), regenerate_mesh_file);

      Util::AssetManager::AssetImporterBuilder l_TextureBuilder(
          N(Texture), Renderer::Texture::IDENTIFIER);
      l_TextureBuilder.add_raw_suffix(".png")
          .add_import_directory(Util::get_project().dataPath, true,
                                true)
          .importer(import_texture_asset);

      Util::AssetManager::register_asset_importer(
          l_TextureBuilder.build());

      Util::AssetManager::register_regenerator(
          Renderer::Texture::type_id(), N(manifest),
          regenerate_texture_file);
      Util::AssetManager::register_regenerator(
          Renderer::Texture::type_id(), N(sidecar),
          regenerate_texture_file);
      Util::AssetManager::register_regenerator(
          Renderer::Texture::type_id(), N(texture),
          regenerate_texture_file);

      Util::AssetManager::AssetImporterBuilder l_FontBuilder(
          N(Font), Renderer::Font::IDENTIFIER);
      l_FontBuilder.add_raw_suffix(".ttf")
          .add_raw_suffix(".otf")
          .add_import_directory(Util::get_project().dataPath, true,
                                true)
          .importer(import_font_asset);

      Util::AssetManager::register_asset_importer(
          l_FontBuilder.build());

      Util::AssetManager::register_regenerator(
          Renderer::Font::type_id(), N(manifest),
          regenerate_font_file);
      Util::AssetManager::register_regenerator(
          Renderer::Font::type_id(), N(sidecar),
          regenerate_font_file);
      Util::AssetManager::register_regenerator(
          Renderer::Font::type_id(), N(font), regenerate_font_file);
    }

    static void register_script_asset_importers()
    {
      if (g_ScriptAssetImportersRegistered) {
        return;
      }

      Util::AssetManager::AssetImporterBuilder l_ScriptBuilder(
          N(Script), Core::ScriptAsset::IDENTIFIER);
      l_ScriptBuilder.add_raw_suffix(".as")
          .add_import_directory(Util::get_project().dataPath, true,
                                true)
          .importer(import_script_asset);

      Util::AssetManager::register_asset_importer(
          l_ScriptBuilder.build());

      Util::AssetManager::register_regenerator(
          Core::ScriptAsset::type_id(), N(sidecar),
          regenerate_script_sidecar);

      g_ScriptAssetImportersRegistered = true;
    }

    static void tick_editor_jobs(float p_Delta)
    {
      if (g_EditorJobQueue.empty()) {
        return;
      }

      if (g_EditorJobQueue.front().submitted) {
        if (!g_EditorJobQueue.front().is_ready()) {
          return;
        }

        g_EditorJobQueue.pop();
        return;
      }

      if (!g_EditorJobQueue.front().submitted) {
        g_EditorJobQueue.front().submitted = true;
        g_EditorJobQueue.front().future =
            std::move(Util::JobManager::default_pool().enqueue(
                g_EditorJobQueue.front().func));
      }
    }

    void close_widget(Widget *p_Widget)
    {
      close_editor_widget(p_Widget);
    }

    TypeMetadata &get_type_metadata(uint16_t p_TypeId)
    {
      auto l_Pos = g_TypeMetadata.find(p_TypeId);
      LOW_ASSERT(l_Pos != g_TypeMetadata.end(),
                 "Could not find type metadata");
      return l_Pos->second;
    }

    EnumMetadata &get_enum_metadata(u16 p_EnumId)
    {
      for (EnumMetadata &i_Metadata : g_EnumMetadata) {
        if (i_Metadata.enumId == p_EnumId) {
          return i_Metadata;
        }
      }

      LOW_ASSERT(false, "Could not find enum metadata");
      return g_EnumMetadata[0];
    }

    EnumMetadata &get_enum_metadata(Util::Name p_EnumTypeName)
    {
      for (EnumMetadata &i_Metadata : g_EnumMetadata) {
        if (i_Metadata.name == p_EnumTypeName) {
          return i_Metadata;
        }
      }

      LOW_ASSERT(false, "Could not find enum metadata");
      return g_EnumMetadata[0];
    }

    Util::Map<u16, TypeMetadata> &get_type_metadata()
    {
      return g_TypeMetadata;
    }

    bool is_selected(Util::Handle p_Handle)
    {
      for (Util::Handle i_Handle : g_SelectedHandles) {
        if (i_Handle.get_id() == p_Handle.get_id()) {
          return true;
        }
      }

      return false;
    }

    const Util::List<Util::Handle> &get_selected_handles()
    {
      return g_SelectedHandles;
    }

    bool is_entity_selected(Core::Entity p_Entity)
    {
      return is_selected(p_Entity.get_id());
    }

    void register_editor_job(Util::String p_Title,
                             std::function<void()> p_Func)
    {
      g_EditorJobQueue.emplace(p_Title, p_Func);
    }

    static void update_details_widget()
    {
      if (g_SelectedHandles.empty()) {
        get_details_widget()->clear();
        return;
      }
      if (g_SelectedHandles.size() > 1) {
        get_details_widget()->clear();
        return;
      }

      Util::Handle l_Handle = g_SelectedHandles[0];

      if (l_Handle == get_details_widget()->m_DisplayedHandle) {
        return;
      }
      get_details_widget()->clear();
      get_details_widget()->m_DisplayedHandle = l_Handle;

      if (Util::Handle::is_registered_type(l_Handle.get_type())) {
        Util::RTTI::TypeInfo &l_Info =
            Util::Handle::get_type_info(l_Handle.get_type());
      }

      get_details_widget()->clear();

      {
        Core::UI::Element l_Element = l_Handle.get_id();
        if (l_Element.is_alive()) {
          for (auto it = l_Element.get_components().begin();
               it != l_Element.get_components().end(); ++it) {
            get_details_widget()->add_section(it->second);
          }
        }
      }

      Core::Entity l_Entity = l_Handle.get_id();

      if (l_Entity.is_alive()) {
        {
          HandlePropertiesSection l_Section(l_Entity, true);
          l_Section.render_footer = nullptr;
          get_details_widget()->add_section(l_Section);
        }

        for (auto it = l_Entity.get_components().begin();
             it != l_Entity.get_components().end(); ++it) {
          if (it->first ==
              Core::Component::PrefabInstance::type_id()) {
            continue;
          }
          get_details_widget()->add_section(it->second);
        }
      }
    }

    void add_selection(Util::Handle p_Handle, const bool p_AllowMix)
    {
      if (g_SelectedHandles.empty()) {
        set_selected_handle(p_Handle);
        return;
      }
      if (!p_Handle.is_registered_type()) {
        return;
      }

      Util::RTTI::TypeInfo &l_TypeInfo =
          Util::Handle::get_type_info(p_Handle.get_type());
      if (!l_TypeInfo.is_alive(p_Handle)) {
        return;
      }

      if (p_AllowMix) {
        g_SelectedHandles.push_back(p_Handle);
        update_details_widget();
        return;
      }

      bool l_Same = true;
      for (Util::Handle i_Handle : g_SelectedHandles) {
        if (i_Handle.get_type() != p_Handle.get_type()) {
          l_Same = false;
          break;
        }
      }

      if (!l_Same) {
        set_selected_handle(p_Handle);
        return;
      }

      g_SelectedHandles.push_back(p_Handle);
      update_details_widget();
    }

    void add_entity_selection(Core::Entity p_Entity,
                              const bool p_AllowMix)
    {
      if (p_Entity.is_alive()) {
        add_selection(p_Entity, p_AllowMix);
      }
    }

    void deselect_everything()
    {
      g_SelectedHandles.clear();
      update_details_widget();
    }

    void set_selected_handle(Util::Handle p_Handle)
    {
      deselect_everything();

      if (!p_Handle.is_registered_type()) {
        return;
      }
      Util::RTTI::TypeInfo &l_TypeInfo =
          Util::Handle::get_type_info(p_Handle.get_type());
      if (l_TypeInfo.is_alive(p_Handle)) {
        g_SelectedHandles.push_back(p_Handle);
      }

      update_details_widget();
    }

    void set_selected_entity(Core::Entity p_Entity)
    {
      if (!p_Entity.is_alive()) {
        deselect_everything();
        return;
      }
      set_selected_handle(p_Entity);
    }

    void load_user_settings()
    {
      Util::String l_Path =
          Util::get_project().userPath + "/user.yaml";

      Util::Serial::Node l_Root;

      if (Util::FileIO::file_exists_sync(l_Path.c_str())) {
        l_Root = Util::Serial::load_yaml_file(l_Path.c_str());
      }

      Low::Core::Scene l_Scene =
          Low::Core::Scene::find_by_name(N(TestScene));
      if (l_Root["loaded_scene"]) {
        Core::Scene l_LocalScene = Core::Scene::find_by_name(
            l_Root["loaded_scene"].as<Util::Name>());
        if (l_LocalScene.is_alive()) {
          l_Scene = l_LocalScene;
        }
      }

      if (!l_Scene.is_alive()) {
        l_Scene = Core::Scene::make(N(Default Scene));
      }

      l_Scene.load();

      if (l_Root["widgets"]) {
        for (uint32_t i = 0; i < l_Root["widgets"].size(); ++i) {
          if (l_Root["widgets"][i]["path"]) {
            set_widget_open(
                l_Root["widgets"][i]["path"].as<Util::String>(),
                l_Root["widgets"][i]["open"].as<bool>());
          }
        }
      }

      if (l_Root["theme"]) {
        Gui::theme_apply(l_Root["theme"].as<Util::Name>());
      } else if (Gui::theme_exists(N(dracula))) {
        Gui::theme_apply(N(dracula));
      }

      g_UserSettings[N(theme)] = Gui::theme_get_current_name();
      g_UserSettings[N(loaded_scene)] = l_Scene.get_name();

      if (l_Root["stored"]) {
        Util::user_settings().deserialize(l_Root["stored"]);
      }
    }

    ChangeList &get_global_changelist()
    {
      return g_ChangeList;
    }

    static void
    parse_editor_type_metadata(TypeEditorMetadata &p_Metadata,
                               Util::Serial::Node p_Node)
    {
      p_Metadata.manager = false;
      if (p_Node["manager"]) {
        p_Metadata.manager = p_Node["manager"].as<bool>();
      }
      if (p_Node["saveable"]) {
        p_Metadata.saveable = p_Node["saveable"].as<bool>();
      }
      if (p_Node["no_asset_delete"]) {
        p_Metadata.no_asset_delete =
            p_Node["no_asset_delete"].as<bool>();
      }
      p_Metadata.hasIcon = false;
      if (p_Node["icon"]) {
        p_Metadata.hasIcon = true;
        p_Metadata.iconName = p_Node["icon"].as<Util::Name>();
        p_Metadata.icon = Gui::get_icon_by_name(p_Metadata.iconName);
      }
      p_Metadata.managerWidgetPath = "";
      if (p_Node["manager_widget_path"]) {
        p_Metadata.managerWidgetPath =
            p_Node["manager_widget_path"].as<Util::String>();
      }
    }

    static void parse_property_metadata(PropertyMetadata &p_Metadata,
                                        Util::Serial::Node &p_Node)
    {
      if (p_Node["multiline"]) {
        p_Metadata.multiline = p_Node["multiline"].as<bool>();
      }
    }

    static void parse_type_metadata(TypeMetadata &p_Metadata,
                                    Util::Serial::Node &p_Node)
    {
      if (Util::Handle::is_registered_type(p_Metadata.identifier)) {
        p_Metadata.hasTypeInfo = true;
        p_Metadata.typeInfo =
            Util::Handle::get_type_info(p_Metadata.typeId);
      } else {
        p_Metadata.hasTypeInfo = false;
        LOW_LOG_WARN << "Could not find type info for type "
                     << p_Metadata.name << " ("
                     << (Util::String)p_Metadata.identifier << ")"
                     << LOW_LOG_END;
      }

      {
        // Initializing the editor part of the metadata
        p_Metadata.editor.manager = false;
        p_Metadata.editor.saveable = false;
        p_Metadata.editor.hasIcon = false;
      }

      if (p_Node["editor"]) {
        const char *t = p_Metadata.name.c_str();
        parse_editor_type_metadata(p_Metadata.editor,
                                   p_Node["editor"]);
      }

      const char *l_PropertiesName = "properties";
      const char *l_VirtualPropertiesName = "virtual_properties";

      p_Metadata.hasUniqueId = false;
      if (p_Node["unique_id"]) {
        p_Metadata.hasUniqueId = p_Node["unique_id"].as<bool>();
      }

      if (p_Node["unique_id"]) {
        PropertyMetadata l_Metadata;
        l_Metadata.name = N(unique_id);
        l_Metadata.friendlyName = prettify_name(l_Metadata.name);
        l_Metadata.editor = false;
        l_Metadata.scriptingExpose = true;
        l_Metadata.hideFlode = false;
        l_Metadata.hideGetterFlode = false;
        l_Metadata.hideSetterFlode = false;
        l_Metadata.enumType = false;
        l_Metadata.getterName = "get_unique_id";
        l_Metadata.setterName = "set_unqiue_id";
        l_Metadata.propInfo =
            p_Metadata.typeInfo.properties[l_Metadata.name];
        l_Metadata.propInfoBase = l_Metadata.propInfo;

        p_Metadata.properties.push_back(l_Metadata);
      }

      if (p_Node[l_PropertiesName]) {
        if (!p_Node["component"]) {
          PropertyMetadata l_Metadata;
          l_Metadata.name = N(name);
          l_Metadata.friendlyName = prettify_name(l_Metadata.name);
          l_Metadata.editor = false;
          l_Metadata.scriptingExpose = true;
          l_Metadata.hideFlode = false;
          l_Metadata.hideGetterFlode = false;
          l_Metadata.hideSetterFlode = false;
          l_Metadata.enumType = false;
          l_Metadata.getterName = "get_name";
          l_Metadata.setterName = "set_name";
          if (p_Node["name_editable"]) {
            l_Metadata.editor = true;
          }
          l_Metadata.propInfo =
              p_Metadata.typeInfo.properties[l_Metadata.name];
          l_Metadata.propInfoBase = l_Metadata.propInfo;

          p_Metadata.properties.push_back(l_Metadata);
        }
        if (p_Metadata.typeInfo.component &&
            !p_Node[l_PropertiesName]["entity"] &&
            p_Metadata.typeInfo.properties.find(N(entity)) !=
                p_Metadata.typeInfo.properties.end()) {
          PropertyMetadata l_Metadata;
          l_Metadata.name = N(entity);
          l_Metadata.friendlyName = prettify_name(l_Metadata.name);
          l_Metadata.editor = false;
          l_Metadata.scriptingExpose = true;
          l_Metadata.hideFlode = false;
          l_Metadata.hideGetterFlode = false;
          l_Metadata.hideSetterFlode = false;
          l_Metadata.enumType = false;
          l_Metadata.getterName = "get_entity";
          l_Metadata.setterName = "set_entity";
          l_Metadata.propInfo =
              p_Metadata.typeInfo.properties[l_Metadata.name];
          l_Metadata.propInfoBase = l_Metadata.propInfo;

          p_Metadata.properties.push_back(l_Metadata);
        }
        for (auto [i_PropName, i_Prop] : p_Node[l_PropertiesName]) {
          PropertyMetadata i_Metadata;
          i_Metadata.name = LOW_NAME(i_PropName->c_str());
          i_Metadata.friendlyName = prettify_name(i_Metadata.name);
          i_Metadata.editor = false;
          if (i_Prop["editor_editable"]) {
            i_Metadata.editor = i_Prop["editor_editable"].as<bool>();
          }
          i_Metadata.scriptingExpose = false;
          if (i_Prop["expose_scripting"]) {
            i_Metadata.scriptingExpose =
                i_Prop["expose_scripting"].as<bool>();
          }
          i_Metadata.enumType = false;
          if (i_Prop["enum"]) {
            i_Metadata.enumType = i_Prop["enum"].as<bool>();
          }
          i_Metadata.propInfo =
              p_Metadata.typeInfo.properties[i_Metadata.name];

          {
            i_Metadata.multiline = false;
          }
          if (i_Prop["metadata"]) {
            parse_property_metadata(i_Metadata, i_Prop["metadata"]);
          }

          {
            i_Metadata.hideFlode = false;

            if (i_Prop["flode_hide"]) {
              i_Metadata.hideFlode = i_Prop["flode_hide"].as<bool>();
            }
            i_Metadata.hideGetterFlode = i_Metadata.hideFlode;
            i_Metadata.hideSetterFlode = i_Metadata.hideFlode;

            if (!i_Metadata.hideFlode) {
              if (i_Prop["flode_hide_setter"]) {
                i_Metadata.hideSetterFlode =
                    i_Prop["flode_hide_setter"].as<bool>();
              }
              if (i_Prop["flode_hide_getter"]) {
                i_Metadata.hideGetterFlode =
                    i_Prop["flode_hide_getter"].as<bool>();
              }
            }
          }

          i_Metadata.getterName = "get_";
          i_Metadata.getterName += i_Metadata.name.c_str();
          if (i_Prop["getter_name"]) {
            i_Metadata.getterName =
                i_Prop["getter_name"].as<Util::String>();
          }
          i_Metadata.setterName = "set_";
          i_Metadata.setterName += i_Metadata.name.c_str();
          if (i_Prop["setter_name"]) {
            i_Metadata.setterName =
                i_Prop["setter_name"].as<Util::String>();
          }

          i_Metadata.propInfoBase = i_Metadata.propInfo;

          p_Metadata.properties.push_back(i_Metadata);
        }
      }

      if (p_Node[l_VirtualPropertiesName]) {
        for (auto [i_VirtPropName, i_VirtProp] :
             p_Node[l_VirtualPropertiesName]) {
          VirtualPropertyMetadata i_Metadata;
          i_Metadata.name = LOW_NAME(i_VirtPropName->c_str());
          i_Metadata.friendlyName = prettify_name(i_Metadata.name);
          i_Metadata.editor = false;
          if (i_VirtProp["editor_editable"]) {
            i_Metadata.editor =
                i_VirtProp["editor_editable"].as<bool>();
          }
          i_Metadata.scriptingExpose = false;
          if (i_VirtProp["expose_scripting"]) {
            i_Metadata.scriptingExpose =
                i_VirtProp["expose_scripting"].as<bool>();
          }
          i_Metadata.enumType = false;
          if (i_VirtProp["enum"]) {
            i_Metadata.enumType = i_VirtProp["enum"].as<bool>();
          }
          i_Metadata.virtPropInfo =
              p_Metadata.typeInfo.virtualProperties[i_Metadata.name];

          {
            i_Metadata.multiline = false;
          }
          /*
          if (it->second["metadata"]) {
            parse_property_metadata(i_Metadata,
                                    it->second["metadata"]);
          }
          */

          i_Metadata.getterName = "get_";
          i_Metadata.getterName += i_Metadata.name.c_str();
          if (i_VirtProp["getter_name"]) {
            i_Metadata.getterName =
                i_VirtProp["getter_name"].as<Util::String>();
          }
          i_Metadata.setterName = "set_";
          i_Metadata.setterName += i_Metadata.name.c_str();
          if (i_VirtProp["setter_name"]) {
            i_Metadata.setterName =
                i_VirtProp["setter_name"].as<Util::String>();
          }

          i_Metadata.propInfoBase = i_Metadata.virtPropInfo;

          p_Metadata.virtualProperties.push_back(i_Metadata);
        }
      }
      {
        const char *l_FunctionsName = "functions";
        const char *l_ParametersName = "parameters";

        if (p_Node[l_FunctionsName]) {
          for (auto [i_FuncName, i_FuncNode] :
               p_Node[l_FunctionsName]) {
            FunctionMetadata i_Func;
            i_Func.name = LOW_NAME(i_FuncName->c_str());
            i_Func.friendlyName = prettify_name(i_Func.name);
            i_Func.functionInfo =
                p_Metadata.typeInfo.functions[i_Func.name];

            i_Func.scriptingExpose = false;
            if (i_FuncNode["expose_scripting"]) {
              i_Func.scriptingExpose =
                  i_FuncNode["expose_scripting"].as<bool>();
            }

            i_Func.hideFlode = false;
            if (i_FuncNode["flode_hide"]) {
              i_Func.hideFlode = i_FuncNode["flode_hide"].as<bool>();
            }

            i_Func.isStatic = false;
            if (i_FuncNode["static"]) {
              i_Func.isStatic = i_FuncNode["static"].as<bool>();
            }

            i_Func.hasReturnValue = i_Func.functionInfo.type !=
                                    Util::RTTI::PropertyType::VOID;

            if (i_FuncNode[l_ParametersName]) {
              int i = 0;
              for (auto [_, i_ParamNode] :
                   i_FuncNode[l_ParametersName]) {
                ParameterMetadata i_Param;
                i_Param.name = i_ParamNode["name"].as<Util::Name>();
                i_Param.friendlyName = prettify_name(i_Param.name);

                if (p_Metadata.hasTypeInfo) {
                  i_Param.paramInfo =
                      i_Func.functionInfo.parameters[i];
                }

                i_Func.parameters.push_back(i_Param);

                i++;
              }
            }

            p_Metadata.functions.push_back(i_Func);
          }
        }
      }
    }

    static inline void parse_metadata(Util::Serial::Node &p_Node)
    {
      Util::String l_ModuleString =
          p_Node["module"].as<Util::String>();

      Util::String l_NamespaceString;
      Util::List<Util::String> l_Namespaces;
      int i = 0;
      for (auto [_, i_Node] : p_Node["namespace"]) {
        Util::String i_Namespace = i_Node.as<Util::String>();
        l_Namespaces.push_back(i_Namespace);

        if (i) {
          l_NamespaceString += "::";
        }
        l_NamespaceString += i_Namespace;
        i++;
      }

      for (auto [i_TypeName, i_TypeNode] : p_Node["types"]) {
        Util::Name i_TypeIdentifierName =
            LOW_NAME(i_TypeName->c_str());
        if (i_TypeNode["identifier_name"]) {
          i_TypeIdentifierName =
              i_TypeNode["identifier_name"].as<Util::Name>();
        }
        const Util::TypeIdentifier i_TypeIdentifier(
            LOW_NAME(l_ModuleString.c_str()), i_TypeIdentifierName);
        TypeMetadata i_Metadata(i_TypeIdentifier);

        i_Metadata.name = LOW_NAME(i_TypeName->c_str());

        i_Metadata.friendlyName = prettify_name(i_Metadata.name);
        if (i_TypeNode["editor"] &&
            i_TypeNode["editor"]["display_name"]) {
          i_Metadata.friendlyName =
              i_TypeNode["editor"]["display_name"].as<Util::String>();
        }
        i_Metadata.module = l_ModuleString;
        if (Util::Handle::is_registered_type(i_Metadata.identifier)) {
          i_Metadata.typeId =
              Util::Handle::type_id(i_Metadata.identifier);
        }

        i_Metadata.isAsset = false;
        if (i_TypeNode["asset"]) {
          i_Metadata.isAsset = true;

          Util::Serial::Node &i_AssetNode = i_TypeNode["asset"];

          if (i_AssetNode["split"]) {
            i_Metadata.asset.split = i_AssetNode["split"].as<bool>();
          }
          if (i_AssetNode["suffix"]) {
            i_Metadata.asset.suffix =
                i_AssetNode["suffix"].as<Util::String>();
          }
          if (i_AssetNode["path"]) {
            i_Metadata.asset.path =
                i_AssetNode["path"].as<Util::String>();
          }
        }

        i_Metadata.namespaces = l_Namespaces;
        i_Metadata.namespaceString = l_NamespaceString;
        {
          // Construct full name out of namespace path + name of the
          // type. If there are namespaces we need to add an ::
          // between the namespaces and the name of the type
          i_Metadata.fullTypeString = l_NamespaceString;
          if (!i_Metadata.fullTypeString.empty()) {
            i_Metadata.fullTypeString += "::";
          }
          i_Metadata.fullTypeString += i_Metadata.name.c_str();
        }

        i_Metadata.scriptingName = i_Metadata.name.c_str();
        if (i_TypeNode["scripting_name"]) {
          i_Metadata.scriptingName =
              i_TypeNode["scripting_name"].as<Util::String>();
        }

        i_Metadata.scriptingNamespace = "";
        if (i_TypeNode["scripting_namespace"]) {
          if (i_TypeNode["scripting_namespace"].is_scalar()) {
            i_Metadata.scriptingNamespace =
                i_TypeNode["scripting_namespace"].as<Util::String>();
          } else {
            bool l_First = true;
            for (auto [_, i_ScriptingNamespaceNode] :
                 i_TypeNode["scripting_namespace"]) {
              if (!l_First) {
                i_Metadata.scriptingNamespace += "::";
              }
              i_Metadata.scriptingNamespace +=
                  i_ScriptingNamespaceNode.as<Util::String>();
              l_First = false;
            }
          }
        }

        i_Metadata.fullScriptingTypeString = i_Metadata.scriptingName;
        if (!i_Metadata.scriptingNamespace.empty()) {
          i_Metadata.fullScriptingTypeString =
              i_Metadata.scriptingNamespace +
              "::" + i_Metadata.scriptingName;
        }

        i_Metadata.scriptingExpose = false;
        if (i_TypeNode["scripting_expose"]) {
          i_Metadata.scriptingExpose =
              i_TypeNode["scripting_expose"].as<bool>();
        }

        parse_type_metadata(i_Metadata, i_TypeNode);

        g_TypeMetadata.insert(
            eastl::make_pair(i_Metadata.typeId, i_Metadata));
      }
    }

    static inline void
    parse_enum_metadata(Util::Serial::Node &p_Node,
                        Util::Serial::Node &p_EnumIdsNode)
    {
      Util::String l_ModuleString =
          p_Node["module"].as<Util::String>();

      Util::String l_NamespaceString;
      Util::List<Util::String> l_Namespaces;
      int i = 0;
      for (auto [_, i_Node] : p_Node["namespace"]) {
        Util::String i_Namespace = i_Node.as<Util::String>();
        l_Namespaces.push_back(i_Namespace);

        if (i) {
          l_NamespaceString += "::";
        }
        l_NamespaceString += i_Namespace;
        i++;
      }

      for (auto [i_EnumName, i_Enum] : p_Node["enums"]) {
        EnumMetadata i_Metadata;
        i_Metadata.name = LOW_NAME(i_EnumName->c_str());
        i_Metadata.module = l_ModuleString;

        i_Metadata.enumId =
            p_EnumIdsNode[l_ModuleString.c_str()][*i_EnumName]
                .as<uint16_t>();

        i_Metadata.namespaces = l_Namespaces;
        i_Metadata.namespaceString = l_NamespaceString;
        {
          // Construct full name out of namespace path + name of the
          // type. If there are namespaces we need to add an ::
          // between the namespaces and the name of the type
          i_Metadata.fullTypeString = l_NamespaceString;
          if (!i_Metadata.fullTypeString.empty()) {
            i_Metadata.fullTypeString += "::";
          }
          i_Metadata.fullTypeString += i_Metadata.name.c_str();
        }

        for (auto [_, i_Node] : i_Enum["options"]) {
          EnumEntryMetadata i_Entry;
          i_Entry.name = i_Node["name"].as<Util::Name>();

          i_Metadata.options.push_back(i_Entry);
        }

        g_EnumMetadata.push_back(i_Metadata);
      }
    }

    static inline void load_project_metadata()
    {
      Util::String l_TypeConfigPath =
          Util::get_project().dataPath + "/_internal/type_configs";

      Util::Serial::Node l_EnumIdsNode;
      if (Util::FileIO::file_exists_sync(
              (l_TypeConfigPath + "/enumids.yaml").c_str())) {
        l_EnumIdsNode = Util::Serial::load_yaml_file(
            (l_TypeConfigPath + "/enumids.yaml").c_str());
      }

      Util::List<Util::String> l_FilePaths;
      Util::FileIO::list_directory(l_TypeConfigPath.c_str(),
                                   l_FilePaths);

      for (auto it = l_FilePaths.begin(); it != l_FilePaths.end();
           ++it) {
        if (!Util::StringHelper::ends_with(*it, ".types.yaml")) {
          continue;
        }

        Util::Serial::Node i_Node =
            Util::Serial::load_yaml_file(it->c_str());
        parse_metadata(i_Node);
      }
      for (auto it = l_FilePaths.begin(); it != l_FilePaths.end();
           ++it) {
        if (!Util::StringHelper::ends_with(*it, ".enums.yaml")) {
          continue;
        }

        Util::Serial::Node i_Node =
            Util::Serial::load_yaml_file(it->c_str());
        parse_enum_metadata(i_Node, l_EnumIdsNode);
      }
    }

    static inline void load_low_metadata()
    {
      Util::String l_TypeConfigPath =
          Util::get_project().engineDataPath + "/type_configs";

      Util::List<Util::String> l_FilePaths;
      Util::FileIO::list_directory(l_TypeConfigPath.c_str(),
                                   l_FilePaths);

      for (auto it = l_FilePaths.begin(); it != l_FilePaths.end();
           ++it) {
        if (!Util::StringHelper::ends_with(*it, ".types.yaml")) {
          continue;
        }

        Util::Serial::Node i_Node =
            Util::Serial::load_yaml_file(it->c_str());
        parse_metadata(i_Node);
      }
    }

    static void
    register_ui_binding_option(const u16 p_TypeId,
                               const Util::Name p_PropertyName)
    {
      {
        TypeEditor::register_property_action(
            p_TypeId, p_PropertyName,
            PropertyAction{
                N(bind_to_controller_variable),
                "Bind to Controller Variable", ICON_LC_LINK,
                PropertyActionFlags::ContextMenu, 100, nullptr,
                nullptr, [](const PropertyActionContext &p_Context) {
                  UiWidgetEditor::open_binding_popup(
                      p_Context.handle, p_Context.propertyName);
                }});
      }
      {
        TypeEditor::register_property_action(
            p_TypeId, p_PropertyName,
            PropertyAction{
                N(break_controller_variable_binding), "Break Binding",
                ICON_LC_LINK_2_OFF, PropertyActionFlags::ContextMenu,
                110,
                [](const PropertyActionContext &p_Context) -> bool {
                  return UiWidgetEditor::has_active_binding(
                      p_Context.handle, p_Context.propertyName);
                },
                nullptr,
                [](const PropertyActionContext &p_Context) {
                  Core::UI::WidgetAsset l_Asset =
                      UiWidgetEditor::resolve_widget_asset(
                          p_Context.handle);
                  if (!l_Asset.is_alive()) {
                    return;
                  }
                  l_Asset.clear_bindings(p_Context.handle,
                                         p_Context.propertyName);
                }});
      }
      {
        TypeEditor::register_property_action(
            p_TypeId, p_PropertyName,
            PropertyAction{
                N(controller_variable_bound_indicator), "",
                ICON_LC_LINK, PropertyActionFlags::RowIndicator, 90,
                [](const PropertyActionContext &p_Context) -> bool {
                  return UiWidgetEditor::has_active_binding(
                      p_Context.handle, p_Context.propertyName);
                },
                nullptr, nullptr});
      }
    }

    void initialize()
    {

      register_loweditor();

      g_LayoutPath = Util::get_project().userPath + "/loweditor.ini";

      ImGui::GetIO().IniFilename = g_LayoutPath.c_str();

      const Util::String l_DefaultLayoutPath =
          Util::get_project().engineDataPath +
          "/editor/default_layout.ini";

      if (!Util::FileIO::file_exists_sync(g_LayoutPath.c_str()) &&
          Util::FileIO::file_exists_sync(
              l_DefaultLayoutPath.c_str())) {
        ImGui::LoadIniSettingsFromDisk(l_DefaultLayoutPath.c_str());
      }

      load_low_metadata();
      load_project_metadata();
      register_core_asset_importers();

      Util::String l_DataPath = Util::get_project().dataPath;

      {
        // During engine/editor init:
        Gui::Fonts::set_default_paths(
            Util::get_project().engineDataPath);

        Gui::Fonts::set_preset_sizes(
            {12, 14, 17, 19, 25, 28, 33, 40}); // whatever you like
                                               //
        float l_Dpi = ImGui::GetMainViewport()->DpiScale;

        Gui::Fonts::initialize(l_Dpi);

        ImGui::GetIO().FontDefault = Gui::Fonts::UI(17);
      }

      initialize_main_window();

      // Load editor images
      {
        Renderer::ResourceManager::load_editor_image(
            Renderer::EditorImage::find_by_name(N(point_light)));
      }

      register_handle_viewport_renderers();

      {
        g_AssetTypeColor[AssetType::Script] =
            Gui::color_from_hex("#41bf5c");
        g_AssetTypeColor[AssetType::Material] =
            Gui::color_from_hex("#7c40c1");
        g_AssetTypeColor[AssetType::Texture] =
            Gui::color_from_hex("#bf5641");
        g_AssetTypeColor[AssetType::Font] =
            Gui::color_from_hex("#b744ac");
        g_AssetTypeColor[AssetType::Mesh] =
            Gui::color_from_hex("#baa343");
        g_AssetTypeColor[AssetType::Flode] =
            Gui::color_from_hex("#c47a32");
        g_AssetTypeColor[AssetType::File] =
            Gui::color_from_hex("#b2b2b2");
        g_AssetTypeColor[AssetType::UiWidget] =
            Gui::color_from_hex("#4bb3bb");
        g_AssetTypeColor[AssetType::Skeleton] =
            Gui::color_from_hex("#212fac");
        g_AssetTypeColor[AssetType::AnimClip] =
            Gui::color_from_hex("#AC212F");

        g_AssetTypeName[AssetType::File] = "File";
        g_AssetTypeName[AssetType::Texture] = "Texture";
        g_AssetTypeName[AssetType::Material] = "Material";
        g_AssetTypeName[AssetType::Script] = "Script";
        g_AssetTypeName[AssetType::Font] = "Font";
        g_AssetTypeName[AssetType::Flode] = "Flode";
        g_AssetTypeName[AssetType::Mesh] = "Mesh";
        g_AssetTypeName[AssetType::Model] = "Model";
        g_AssetTypeName[AssetType::UiWidget] = "UI-Widget";
        g_AssetTypeName[AssetType::Skeleton] = "Skeleton";
        g_AssetTypeName[AssetType::AnimClip] = "Animation Clip";

        g_AssetTypeEditorImage[AssetType::File] =
            Renderer::EditorImage::find_by_name(N(filetype_file));
        g_AssetTypeEditorImage[AssetType::Texture] =
            Renderer::EditorImage::find_by_name(N(filetype_texture));
        g_AssetTypeEditorImage[AssetType::Mesh] =
            Renderer::EditorImage::find_by_name(N(filetype_mesh));
        g_AssetTypeEditorImage[AssetType::Material] =
            Renderer::EditorImage::find_by_name(N(filetype_material));
        g_AssetTypeEditorImage[AssetType::Script] =
            Renderer::EditorImage::find_by_name(N(filetype_script));
        g_AssetTypeEditorImage[AssetType::UiWidget] =
            Renderer::EditorImage::find_by_name(N(filetype_uiwidget));
        g_AssetTypeEditorImage[AssetType::Font] =
            Renderer::EditorImage::find_by_name(N(filetype_font));
        g_AssetTypeEditorImage[AssetType::AnimClip] =
            Renderer::EditorImage::find_by_name(N(filetype_animclip));
        g_AssetTypeEditorImage[AssetType::Flode] =
            Renderer::EditorImage::find_by_name(N(filetype_flode));
        g_AssetTypeEditorImage[AssetType::Skeleton] =
            Renderer::EditorImage::find_by_name(N(filetype_skeleton));

        // Load all of them
        for (auto it = g_AssetTypeEditorImage.begin();
             it != g_AssetTypeEditorImage.end(); ++it) {
          Renderer::ResourceManager::load_editor_image(it->second);
        }
      }

      {
        TypeEditor::register_type<MeshAssetEditor>(
            Renderer::Mesh::type_id());
        TypeEditor::register_type<MaterialAssetEditor>(
            Renderer::Material::type_id());
        TypeEditor::register_type<TextureAssetEditor>(
            Renderer::Texture::type_id());
        TypeEditor::register_type<FontAssetEditor>(
            Renderer::Font::type_id());
        TypeEditor::register_type<SkeletonAssetEditor>(
            Renderer::Skeleton::type_id());
        TypeEditor::register_type<UiWidgetEditor>(
            Core::UI::WidgetAsset::type_id());
        TypeEditor::register_type<GameModeTypeEditor>(
            Core::GameMode::type_id());
        TypeEditor::register_type<ConvexHullColliderTypeEditor>(
            Core::Component::ConvexHullCollider::type_id());
      }
      {
        AssetCreation::register_default<Core::UI::WidgetAsset>(
            "New UI-Widget", N(Widget), N(UI),
            Util::Identifier(N(Low), N(UiWidget)));
        AssetCreation::register_default<Renderer::Material>(
            "New Material", N(Material), N(Rendering),
            Util::Identifier(N(Low), N(Material)));

        {
          AssetCreation::Action l_Action;
          l_Action.id = N(new_gameplay_system);
          l_Action.label = "New Gameplay System";
          l_Action.assetTypeIdentifier =
              Util::Identifier(N(Low), N(Flode));
          l_Action.category = N(Gameplay), l_Action.priority = 90;
          l_Action.defaultName = N(GameplaySystem);
          l_Action.create =
              [](const AssetCreation::Context &p_Context,
                 Util::Name p_Name) -> Util::Handle {
            using namespace VisualScript;

            ScriptAssetBuilder l_Builder(
                N(vs_context_gameplay_system));

            const Util::String l_Name = p_Name.c_str();
            const Util::String l_Path = p_Context.directoryPath +
                                        "/" + l_Name + ".flode.yaml";

            const Util::String l_UniqueId =
                Util::hash_to_string(Util::generate_unique_id());
            const Util::String l_ClassName =
                l_Name + "_" + l_UniqueId;

            l_Builder.get_document().output_path =
                Util::project_visual_script_out_path(l_ClassName +
                                                     ".as");

            if (GameplaySystemCompileProfileSettings *l_Settings =
                    l_Builder.get_compile_settings<
                        GameplaySystemCompileProfileSettings>()) {
              l_Settings->class_name = l_ClassName;
            }

            l_Builder.build_default_template();

            Core::Scripting::Module l_Module =
                Core::Scripting::Module::find_by_name(
                    N(gameplay.system));
            if (l_Module.is_alive()) {
              l_Builder.create_script_asset(
                  p_Name, l_Module,
                  l_Builder.get_document().output_path);
            }

            l_Builder.save_compile_and_build_module(l_Path);

            return Util::Handle();
          };
          AssetCreation::register_action(l_Action);
        }
      }
      {
        /*
        TypeEditor::register_action(
            Renderer::Skeleton::type_id(),
            TypeAction{
                N(skeleton_rename), "Rename",
                LOW_EDITOR_ICON_FILE_LOCKED,
                TypeActionFlags::ContextMenu, 100, nullptr, nullptr,
                [](const TypeActionContext &p_Context) {
                  Renderer::Skeleton l_Skeleton = p_Context.handle;
                }});
                */
      }

      register_ui_binding_option(Core::UI::Component::Text::type_id(),
                                 N(text));
      register_ui_binding_option(Core::UI::Component::Text::type_id(),
                                 N(color));
      register_ui_binding_option(
          Core::UI::Component::Image::type_id(), N(texture));
      register_ui_binding_option(
          Core::UI::Component::Display::type_id(), N(pixel_position));
      register_ui_binding_option(
          Core::UI::Component::Display::type_id(), N(pixel_scale));

      Util::user_settings().register_setting_struct<UserCodeSettings>(
          N(low_editor_user_code_settings), "Code Settings",
          N(Preferences));

      register_asset_type_metadata();
    }

    void cleanup()
    {
      cleanup_asset_metadata();
    }

    static void boot()
    {
      start_asset_watcher();
    }

    void tick(float p_Delta, Util::EngineState p_State)
    {
      LOW_PROFILE_CPU("Editor", "TICK");

      static int l_Run = 0;

      if (l_Run <= 5) {
        l_Run++;

        if (l_Run == 5) {
          VisualScript::Registry::initialize();

          Util::AssetManager::validate_bundles();

          boot();
        }
      }

      // Must run before any widgets so pending edit gestures get
      // flushed once their widget is no longer active
      get_global_changelist().begin_frame(ImGui::GetActiveID());

      render_main_window(p_Delta, p_State);

      register_script_asset_importers();

      tick_editor_jobs(p_Delta);

      render_notifications(p_Delta);

      {
        TransformSphere::tick_all();
      }

      VisualScript::Registry::tick();

      tick_assets();
    }

    Util::String prettify_name(Util::String p_String)
    {
      return Util::StringHelper::prettify_name(p_String);
    }

    Util::String prettify_name(Util::Name p_Name)
    {
      return prettify_name(Util::String(p_Name.c_str()));
    }

    Util::String technify_string(Util::String p_String)
    {
      return Util::StringHelper::technify_string(p_String);
    }

    Util::Name get_unique_entity_name(Util::String p_Name)
    {
      if (!Core::Entity::find_by_name(LOW_NAME(p_Name.c_str()))
               .is_alive()) {
        return LOW_NAME(p_Name.c_str());
      }

      Util::String l_BaseName = p_Name;
      u32 l_Suffix = 1;
      u32 l_SuffixStart = p_Name.size();

      while (l_SuffixStart > 0 && p_Name[l_SuffixStart - 1] >= '0' &&
             p_Name[l_SuffixStart - 1] <= '9') {
        l_SuffixStart--;
      }

      if (l_SuffixStart < p_Name.size()) {
        l_BaseName = p_Name.substr(0, l_SuffixStart);
        l_Suffix = 0;
        for (u32 i = l_SuffixStart; i < p_Name.size(); ++i) {
          l_Suffix = (l_Suffix * 10) + (u32)(p_Name[i] - '0');
        }
      }

      u32 i = l_Suffix + 1;
      while (true) {
        Util::String i_Name = l_BaseName + LOW_TO_STRING(i);
        if (!Core::Entity::find_by_name(LOW_NAME(i_Name.c_str()))
                 .is_alive()) {
          return LOW_NAME(i_Name.c_str());
        }
        i++;
      }
    }

    Util::Name get_unique_entity_name(const char *p_Name)
    {
      return get_unique_entity_name(Util::String(p_Name));
    }

    Util::Name get_unique_entity_name(Util::Name p_Name)
    {
      return get_unique_entity_name(Util::String(p_Name.c_str()));
    }

    static Core::Entity duplicate_entity(Core::Entity p_Entity)
    {
      Util::Serial::Node l_Node;
      p_Entity.serialize(l_Node);
      l_Node.remove("unique_id");
      l_Node.remove("_unique_id");
      Util::String l_NameString = l_Node["name"].as<Util::String>();
      l_NameString += " Clone";
      l_Node["name"] = l_NameString.c_str();

      Util::Serial::Node &l_ComponentsNode = l_Node["components"];
      for (int i = 0; i < l_ComponentsNode.size(); ++i) {
        Util::Serial::Node &i_ComponentNode = l_ComponentsNode[i];
        i_ComponentNode["properties"].remove("_unique_id");
        i_ComponentNode["properties"].remove("unique_id");
      }

      return Core::Entity::deserialize(l_Node, p_Entity.get_region())
          .get_id();
    }

    static Util::Handle duplicate_handle(Util::Handle p_Handle)
    {
      Util::Handle l_Handle = 0;

      if (p_Handle.get_type() == Core::Entity::type_id()) {
        l_Handle = duplicate_entity(p_Handle.get_id());
      }

      return l_Handle;
    }

    void duplicate(Util::List<Util::Handle> p_Handles)
    {
      Transaction l_Transaction("Duplicate objects");

      Util::List<Util::Handle> l_NewHandles;
      for (Util::Handle i_Handle : p_Handles) {
        Util::Handle i_NewHandle = duplicate_handle(i_Handle);
        l_Transaction.add_operation(
            Util::make_unique<
                CommonOperations::HandleCreateOperation>(
                i_NewHandle));
        l_NewHandles.push_back(i_NewHandle);
      }

      if (l_NewHandles.size() == 1) {
        set_selected_handle(l_NewHandles[0]);
      }

      get_global_changelist().add_entry(std::move(l_Transaction));
    }

    bool is_editor_job_in_progress()
    {
      return !g_EditorJobQueue.empty() &&
             g_EditorJobQueue.front().submitted;
    }

    void register_widget(Low::Util::String p_Path, Widget *p_Widget,
                         bool p_DefaultOpen)
    {
      register_editor_widget(p_Path, p_Widget, p_DefaultOpen);
    }

    Util::String get_active_editor_job_name()
    {
      if (!is_editor_job_in_progress()) {
        return "";
      }
      return g_EditorJobQueue.front().title;
    }

    void open_widget_for_handle(Util::Handle p_Handle)
    {
      _open_widget_for_handle(p_Handle);
    }

    void open_file_in_code_editor(Util::String p_Path)
    {
      get_script_widget()->show(0.0f);
      get_script_widget()->load_file(p_Path);
      open_editor_widget(get_script_widget());
      ImGui::SetWindowFocus(ICON_LC_BRACES " Code Editor");
    }

    void open_vs_file(const Util::String &p_Path)
    {
      _open_vs_file(p_Path);
    }

    void delete_file_if_exists(Low::Util::String p_Path)
    {
      if (Low::Util::FileIO::file_exists_sync(p_Path.c_str())) {
        Low::Util::FileIO::delete_sync(p_Path.c_str());
      }
    }

    void set_user_setting(Util::Name p_Name, Util::Variant p_Variant)
    {
      g_UserSettings[p_Name] = p_Variant;
      save_user_settings();
    }

    Util::Variant get_user_setting(Util::Name p_Name)
    {
      return g_UserSettings[p_Name];
    }

    void save_user_settings()
    {
      Util::Serial::Node l_Config;
      l_Config["loaded_scene"] =
          Core::Scene::get_loaded_scene().get_name().c_str();

      Util::Map<Util::String, EditorWidget> &l_Widgets =
          get_editor_widgets();

      for (auto it = l_Widgets.begin(); it != l_Widgets.end(); ++it) {
        Util::Serial::Node i_Widget;
        i_Widget["path"] = it->first.c_str();
        i_Widget["open"] = it->second.open;

        l_Config["widgets"].push_back(i_Widget);
      }
      l_Config["theme"] = Gui::theme_get_current_name().c_str();

      Util::user_settings().serialize(l_Config["stored"]);

      const Util::String l_Path =
          Util::get_project().userPath + "/user.yaml";

      // Only overwrite the editor's keys so others (e.g.
      // engine_override) survive
      Util::Yaml::Node l_UserConfig;
      if (Util::FileIO::file_exists_sync(l_Path.c_str())) {
        l_UserConfig = Util::Yaml::load_file(l_Path.c_str());
      }
      for (auto [i_Key, i_Value] : l_Config) {
        l_UserConfig[i_Key->c_str()] = i_Value;
      }

      Util::Yaml::write_file(l_Path.c_str(), l_UserConfig);
    }

    void set_focused_widget(Widget *p_Widget)
    {
      _set_focused_widget(p_Widget);
    }

    namespace History {
      Transaction create_handle_transaction(Util::Handle p_Handle)
      {
        Transaction l_Transaction("Create objects");

        l_Transaction.add_operation(
            Util::make_unique<
                CommonOperations::HandleCreateOperation>(p_Handle));

        return l_Transaction;
      }

      Transaction destroy_handle_transaction(Util::Handle p_Handle)
      {
        Transaction l_Transaction("Delete objects");

        l_Transaction.add_operation(
            Util::make_unique<
                CommonOperations::HandleDestroyOperation>(p_Handle));

        return l_Transaction;
      }
    } // namespace History

  } // namespace Editor
} // namespace Low
