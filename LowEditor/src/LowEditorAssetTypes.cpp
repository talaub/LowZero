#include "LowCoreScriptAsset.h"
#include "LowCoreUiWidgetAsset.h"
#include "LowEditorInternal.h"

#include "LowEditorMetadata.h"
#include "LowEditorAssets.h"
#include "LowEditor.h"

#include "LowGuiThemes.h"
#include "LowRendererSkeleton.h"
#include "LowUtilAssetManager.h"

#include "LowRendererEditorImage.h"
#include "LowRendererMesh.h"
#include "LowRendererTexture.h"
#include "LowRendererMaterial.h"
#include "LowRendererFont.h"
#include "LowRendererAnimationClip.h"

#include "LowUtilHandle.h"
#include "LowUtilLogger.h"

namespace Low {
  namespace Editor {
    struct MeshAssetTypeMetadata : public AssetTypeMetadata
    {
      MeshAssetTypeMetadata()
          : AssetTypeMetadata(Util::Identifier(N(Low), N(Mesh)))
      {
      }

      virtual Math::Color get_color() const override
      {
        static Math::Color l_Color = Gui::color_from_hex("#baa343");
        return l_Color;
      }

      virtual Util::String get_display_name() const override
      {
        return "Mesh";
      }

      virtual Renderer::EditorImage get_editor_image_for_handle(
          Util::Handle p_Handle) const override
      {
        Renderer::Mesh l_Mesh = p_Handle;

        if (!l_Mesh.is_alive()) {
          return Renderer::EditorImage::find_by_name(
              N(filetype_mesh));
        }

        if (!l_Mesh.get_editor_image().is_alive()) {
          return Renderer::EditorImage::find_by_name(
              N(filetype_mesh));
        }

        return l_Mesh.get_editor_image();
      }

      virtual bool belongs_to(const u16 p_TypeId) const override
      {
        return p_TypeId == Renderer::Mesh::type_id();
      }

      virtual bool
      matches(const Util::FilePathDescriptor &p_FilePathDescriptor,
              const Util::AssetManager::BundleId p_BundleId,
              const Util::Name p_BundleFileRole) const override
      {
        const Util::Name l_ManifestRoleName = N(manifest);
        Util::AssetManager::Bundle l_Bundle;
        const bool l_Found = Util::AssetManager::find_bundle_by_id(
            p_BundleId, l_Bundle);

        if (!l_Found) {
          return false;
        }

        Renderer::Mesh l_Mesh = l_Bundle.handle;
        if (l_Mesh.is_alive()) {
          if (p_BundleFileRole == l_ManifestRoleName) {
            return true;
          }
        }

        return false;
      }
    };

    struct TextureAssetTypeMetadata : public AssetTypeMetadata
    {
      TextureAssetTypeMetadata()
          : AssetTypeMetadata(Util::Identifier(N(Low), N(Texture)))
      {
      }

      virtual Util::String get_display_name() const override
      {
        return "Texture";
      }

      virtual Math::Color get_color() const override
      {
        static Math::Color l_Color = Gui::color_from_hex("#bf5641");
        return l_Color;
      }

      virtual bool belongs_to(const u16 p_TypeId) const override
      {
        return p_TypeId == Renderer::Texture::type_id();
      }

      virtual Renderer::EditorImage get_editor_image_for_handle(
          Util::Handle p_Handle) const override
      {
        Renderer::Texture l_Texture = p_Handle;

        if (!l_Texture.is_alive()) {
          return Renderer::EditorImage::find_by_name(
              N(filetype_texture));
        }

        if (!l_Texture.get_editor_image().is_alive()) {
          return Renderer::EditorImage::find_by_name(
              N(filetype_texture));
        }

        return l_Texture.get_editor_image();
      }

      virtual bool
      matches(const Util::FilePathDescriptor &p_FilePathDescriptor,
              const Util::AssetManager::BundleId p_BundleId,
              const Util::Name p_BundleFileRole) const override
      {
        const Util::Name l_ManifestRoleName = N(manifest);
        Util::AssetManager::Bundle l_Bundle;
        const bool l_Found = Util::AssetManager::find_bundle_by_id(
            p_BundleId, l_Bundle);

        if (!l_Found) {
          return false;
        }

        Renderer::Texture l_Texture = l_Bundle.handle;
        if (l_Texture.is_alive()) {
          if (p_BundleFileRole == l_ManifestRoleName) {
            return true;
          }
        }

        return false;
      }
    };

    struct MaterialAssetTypeMetadata : public AssetTypeMetadata
    {
      MaterialAssetTypeMetadata()
          : AssetTypeMetadata(Util::Identifier(N(Low), N(Material)))
      {
      }

      virtual Util::String get_display_name() const override
      {
        return "Material";
      }

      virtual Math::Color get_color() const override
      {
        static Math::Color l_Color = Gui::color_from_hex("#7c40c1");
        return l_Color;
      }

      virtual bool belongs_to(const u16 p_TypeId) const override
      {
        return p_TypeId == Renderer::Material::type_id();
      }

      virtual Renderer::EditorImage get_editor_image_for_handle(
          Util::Handle p_Handle) const override
      {
        return Renderer::EditorImage::find_by_name(
            N(filetype_material));
      }

      virtual bool
      matches(const Util::FilePathDescriptor &p_FilePathDescriptor,
              const Util::AssetManager::BundleId p_BundleId,
              const Util::Name p_BundleFileRole) const override
      {
        const Util::Name l_ManifestRoleName = N(manifest);
        Util::AssetManager::Bundle l_Bundle;
        const bool l_Found = Util::AssetManager::find_bundle_by_id(
            p_BundleId, l_Bundle);

        if (!l_Found) {
          return false;
        }

        Renderer::Material l_Material = l_Bundle.handle;
        if (l_Material.is_alive()) {
          if (p_BundleFileRole == l_ManifestRoleName) {
            return true;
          }
        }

        return false;
      }
    };

    struct FontAssetTypeMetadata : public AssetTypeMetadata
    {
      FontAssetTypeMetadata()
          : AssetTypeMetadata(Util::Identifier(N(Low), N(Font)))
      {
      }

      virtual Util::String get_display_name() const override
      {
        return "Font";
      }

      virtual Math::Color get_color() const override
      {
        static Math::Color l_Color = Gui::color_from_hex("#b744ac");
        return l_Color;
      }

      virtual bool belongs_to(const u16 p_TypeId) const override
      {
        return p_TypeId == Renderer::Font::type_id();
      }

      virtual Renderer::EditorImage get_editor_image_for_handle(
          Util::Handle p_Handle) const override
      {
        return Renderer::EditorImage::find_by_name(N(filetype_font));
      }

      virtual bool
      matches(const Util::FilePathDescriptor &p_FilePathDescriptor,
              const Util::AssetManager::BundleId p_BundleId,
              const Util::Name p_BundleFileRole) const override
      {
        const Util::Name l_ManifestRoleName = N(manifest);
        Util::AssetManager::Bundle l_Bundle;
        const bool l_Found = Util::AssetManager::find_bundle_by_id(
            p_BundleId, l_Bundle);

        if (!l_Found) {
          return false;
        }

        Renderer::Font l_Font = l_Bundle.handle;
        if (l_Font.is_alive()) {
          if (p_BundleFileRole == l_ManifestRoleName) {
            return true;
          }
        }

        return false;
      }
    };

    struct ScriptAssetTypeMetadata : public AssetTypeMetadata
    {
      ScriptAssetTypeMetadata()
          : AssetTypeMetadata(Util::Identifier(N(Low), N(Script)))
      {
      }

      virtual Util::String get_display_name() const override
      {
        return "Script";
      }

      virtual bool belongs_to(const u16 p_TypeId) const override
      {
        return p_TypeId == Core::ScriptAsset::type_id();
      }

      virtual Math::Color get_color() const override
      {
        static Math::Color l_Color = Gui::color_from_hex("#41bf5c");
        return l_Color;
      }

      virtual Renderer::EditorImage get_editor_image_for_handle(
          Util::Handle p_Handle) const override
      {
        return Renderer::EditorImage::find_by_name(
            N(filetype_script));
      }

      virtual bool
      matches(const Util::FilePathDescriptor &p_FilePathDescriptor,
              const Util::AssetManager::BundleId p_BundleId,
              const Util::Name p_BundleFileRole) const override
      {
        const Util::Name l_RoleName = N(source);
        Util::AssetManager::Bundle l_Bundle;
        const bool l_Found = Util::AssetManager::find_bundle_by_id(
            p_BundleId, l_Bundle);

        if (!l_Found) {
          return false;
        }

        Core::ScriptAsset l_Script = l_Bundle.handle;
        if (l_Script.is_alive()) {
          if (p_BundleFileRole == l_RoleName) {
            return true;
          }
        }

        return false;
      }
    };

    struct SkeletonAssetTypeMetadata : public AssetTypeMetadata
    {
      SkeletonAssetTypeMetadata()
          : AssetTypeMetadata(Util::Identifier(N(Low), N(Skeleton)))
      {
      }

      virtual Util::String get_display_name() const override
      {
        return "Skeleton";
      }

      virtual Math::Color get_color() const override
      {
        static Math::Color l_Color = Gui::color_from_hex("#212fac");
        return l_Color;
      }

      virtual bool belongs_to(const u16 p_TypeId) const override
      {
        return p_TypeId == Renderer::Skeleton::type_id();
      }

      virtual Renderer::EditorImage get_editor_image_for_handle(
          Util::Handle p_Handle) const override
      {
        return Renderer::EditorImage::find_by_name(
            N(filetype_skeleton));
      }

      virtual bool
      matches(const Util::FilePathDescriptor &p_FilePathDescriptor,
              const Util::AssetManager::BundleId p_BundleId,
              const Util::Name p_BundleFileRole) const override
      {
        const Util::Name l_RoleName = N(manifest);
        Util::AssetManager::Bundle l_Bundle;
        const bool l_Found = Util::AssetManager::find_bundle_by_id(
            p_BundleId, l_Bundle);

        if (!l_Found) {
          return false;
        }

        Renderer::Skeleton l_Skeleton = l_Bundle.handle;
        if (l_Skeleton.is_alive()) {
          if (p_BundleFileRole == l_RoleName) {
            return true;
          }
        }

        return false;
      }
    };

    struct AnimClipAssetTypeMetadata : public AssetTypeMetadata
    {
      AnimClipAssetTypeMetadata()
          : AssetTypeMetadata(Util::Identifier(N(Low), N(AnimClip)))
      {
      }

      virtual Util::String get_display_name() const override
      {
        return "Animation Clip";
      }

      virtual Math::Color get_color() const override
      {
        static Math::Color l_Color = Gui::color_from_hex("#AC212F");
        return l_Color;
      }

      virtual bool belongs_to(const u16 p_TypeId) const override
      {
        return p_TypeId == Renderer::AnimationClip::type_id();
      }

      virtual Renderer::EditorImage get_editor_image_for_handle(
          Util::Handle p_Handle) const override
      {
        return Renderer::EditorImage::find_by_name(
            N(filetype_animclip));
      }

      virtual bool
      matches(const Util::FilePathDescriptor &p_FilePathDescriptor,
              const Util::AssetManager::BundleId p_BundleId,
              const Util::Name p_BundleFileRole) const override
      {
        const Util::Name l_RoleName = N(manifest);
        Util::AssetManager::Bundle l_Bundle;
        const bool l_Found = Util::AssetManager::find_bundle_by_id(
            p_BundleId, l_Bundle);

        if (!l_Found) {
          return false;
        }

        Renderer::AnimationClip l_AnimClip = l_Bundle.handle;
        if (l_AnimClip.is_alive()) {
          if (p_BundleFileRole == l_RoleName) {
            return true;
          }
        }

        return false;
      }
    };

    struct UiWidgetAssetTypeMetadata : public AssetTypeMetadata
    {
      UiWidgetAssetTypeMetadata()
          : AssetTypeMetadata(Util::Identifier(N(Low), N(UiWidget)))
      {
      }

      virtual Util::String get_display_name() const override
      {
        return "UI-Widget";
      }

      virtual Math::Color get_color() const override
      {
        static Math::Color l_Color = Gui::color_from_hex("#4bb3bb");
        return l_Color;
      }

      virtual bool belongs_to(const u16 p_TypeId) const override
      {
        return p_TypeId == Core::UI::WidgetAsset::type_id();
      }

      virtual Renderer::EditorImage get_editor_image_for_handle(
          Util::Handle p_Handle) const override
      {
        return Renderer::EditorImage::find_by_name(
            N(filetype_uiwidget));
      }

      virtual bool
      matches(const Util::FilePathDescriptor &p_FilePathDescriptor,
              const Util::AssetManager::BundleId p_BundleId,
              const Util::Name p_BundleFileRole) const override
      {
        const Util::Name l_RoleName = N(discovery);
        Util::AssetManager::Bundle l_Bundle;
        const bool l_Found = Util::AssetManager::find_bundle_by_id(
            p_BundleId, l_Bundle);

        if (!l_Found) {
          return false;
        }

        Core::UI::WidgetAsset l_UiWidget = l_Bundle.handle;
        if (l_UiWidget.is_alive()) {
          if (p_BundleFileRole == l_RoleName) {
            return true;
          }
        }

        return false;
      }
    };

    struct FlodeAssetTypeMetadata : public AssetTypeMetadata
    {
      FlodeAssetTypeMetadata()
          : AssetTypeMetadata(Util::Identifier(N(Low), N(Flode)))
      {
      }

      virtual Util::String get_display_name() const override
      {
        return "Flode";
      }

      virtual Math::Color get_color() const override
      {
        static Math::Color l_Color = Gui::color_from_hex("#c47a32");
        return l_Color;
      }

      virtual Renderer::EditorImage get_editor_image_for_handle(
          Util::Handle p_Handle) const override
      {
        return Renderer::EditorImage::find_by_name(N(filetype_flode));
      }

      virtual bool
      matches(const Util::FilePathDescriptor &p_FilePathDescriptor,
              const Util::AssetManager::BundleId p_BundleId,
              const Util::Name p_BundleFileRole) const override
      {
        if (p_FilePathDescriptor.extension != "yaml") {
          return false;
        }
        if (p_FilePathDescriptor.subtype != "flode") {
          return false;
        }

        return true;
      }

      virtual bool
      open_asset_file(const AssetFileId p_FileId) const override
      {
        const AssetFile l_File = find_asset_file_checked(p_FileId);
        open_vs_file(l_File.path_descriptor.full_path);
        return true;
      }
    };

    void register_asset_type_metadata()
    {
      register_asset_metadata(new MeshAssetTypeMetadata);
      register_asset_metadata(new TextureAssetTypeMetadata);
      register_asset_metadata(new MaterialAssetTypeMetadata);
      register_asset_metadata(new FontAssetTypeMetadata);
      register_asset_metadata(new ScriptAssetTypeMetadata);
      register_asset_metadata(new SkeletonAssetTypeMetadata);
      register_asset_metadata(new AnimClipAssetTypeMetadata);
      register_asset_metadata(new UiWidgetAssetTypeMetadata);
      register_asset_metadata(new FlodeAssetTypeMetadata);
    }
  } // namespace Editor
} // namespace Low
