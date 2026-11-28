#include "LowEditorMetadata.h"

#include "LowEditor.h"
#include "LowEditorAssets.h"
#include "LowEditorInternal.h"
#include "LowGuiThemes.h"
#include "LowRendererEditorImage.h"
#include "LowUtilAssert.h"
#include "LowUtilAssetManager.h"
#include "LowUtilHandle.h"

namespace Low {
  namespace Editor {
    Util::Map<Util::Identifier, const AssetTypeMetadata *>
        g_AssetMetadata;

    PropertyMetadata
    TypeMetadata::find_property_by_name(Util::Name p_Name) const
    {
      for (u32 i = 0; i < properties.size(); ++i) {
        if (properties[i].name == p_Name) {
          return properties[i];
        }
      }
      LOW_ASSERT(false,
                 "Could not find property metadata of name on type");
      return properties[0];
    }

    PropertyMetadataBase
    TypeMetadata::find_property_base_by_name(Util::Name p_Name) const
    {
      for (u32 i = 0; i < properties.size(); ++i) {
        if (properties[i].name == p_Name) {
          return properties[i];
        }
      }
      for (u32 i = 0; i < virtualProperties.size(); ++i) {
        if (virtualProperties[i].name == p_Name) {
          return virtualProperties[i];
        }
      }
      LOW_ASSERT(false,
                 "Could not find property metadata of name on type");
      return properties[0];
    }

    u64 TypeMetadata::get_unique_id(Util::Handle p_Handle)
    {
      LOW_ASSERT_MSG(hasUniqueId)
          << "Cannot get unique id if the requested type does not "
             "have a unique id"
          << LOW_LOG_END;

      PropertyMetadata l_Metadata =
          find_property_by_name(N(unique_id));

      u64 l_UniqueId = 0;
      l_Metadata.propInfo.get(p_Handle, &l_UniqueId);

      return l_UniqueId;
    }

    void cleanup_asset_metadata()
    {
      for (const auto [i_Key, i_Metadata] : g_AssetMetadata) {
        delete i_Metadata;
      }

      g_AssetMetadata.clear();
    }

    void register_asset_metadata(const AssetTypeMetadata *p_Metadata)
    {
      auto l_Pos = g_AssetMetadata.find(p_Metadata->get_identifier());

      LOW_ASSERT_MSG(l_Pos == g_AssetMetadata.end())
          << "Asset type metadata already registered for "
          << p_Metadata->get_identifier() << LOW_LOG_END;

      g_AssetMetadata[p_Metadata->get_identifier()] = p_Metadata;
    }

    Renderer::EditorImage
    AssetTypeMetadata::get_editor_image_for_asset_file(
        const AssetFileId p_FileId) const
    {
      AssetFile l_AssetFile;
      if (!find_asset_file(p_FileId, l_AssetFile)) {
        return get_editor_image_for_handle(Util::Handle::DEAD);
      }

      Util::AssetManager::Bundle l_Bundle;
      if (!Util::AssetManager::find_bundle_by_id(
              l_AssetFile.bundle_id, l_Bundle)) {
        return get_editor_image_for_handle(Util::Handle::DEAD);
      }

      return get_editor_image_for_handle(l_Bundle.handle);
    }

    Renderer::EditorImage
    AssetTypeMetadata::get_editor_image_for_handle(
        Util::Handle p_Handle) const
    {
      // PERF: Maybe cache?
      return Renderer::EditorImage::find_by_name(N(filetype_file));
    }

    Math::Color AssetTypeMetadata::get_color() const
    {
      return Gui::color_from_hex("#b2b2b2");
    }

    Util::String AssetTypeMetadata::get_display_name() const
    {
      return "File";
    }

    bool AssetTypeMetadata::belongs_to(const u16 p_TypeId) const
    {
      return false;
    }

    bool AssetTypeMetadata::open_handle(Util::Handle p_Handle) const
    {
      if (!p_Handle.generic_alive_check()) {
        return false;
      }

      open_widget_for_handle(p_Handle);

      return true;
    }

    bool AssetTypeMetadata::open_asset_file(
        const AssetFileId p_FileId) const
    {
      AssetFile l_AssetFile;
      const bool l_Found = find_asset_file(p_FileId, l_AssetFile);

      if (!l_Found) {
        return false;
      }

      Util::AssetManager::Bundle l_Bundle;
      const bool l_BundleFound =
          Util::AssetManager::find_bundle_by_id(l_AssetFile.bundle_id,
                                                l_Bundle);

      if (!l_BundleFound) {
        return false;
      }

      return open_handle(l_Bundle.handle);
    }

    bool AssetTypeMetadata::provides_editor_image() const
    {
      return true;
    }

    Util::Handle AssetTypeMetadata::find_handle_for_asset_file_id(
        const AssetFileId p_FileId) const
    {
      AssetFile l_AssetFile;
      const bool l_Found = find_asset_file(p_FileId, l_AssetFile);

      if (!l_Found) {
        return Util::Handle::DEAD;
      }

      Util::AssetManager::Bundle l_Bundle;
      const bool l_BundleFound =
          Util::AssetManager::find_bundle_by_id(l_AssetFile.bundle_id,
                                                l_Bundle);

      if (!l_BundleFound) {
        return Util::Handle::DEAD;
      }

      return l_Bundle.handle;
    }

    Util::Identifier find_asset_type_for_typeid(const u16 p_TypeId)
    {
      for (const auto [i_Identifier, i_AssetTypeMetadata] :
           g_AssetMetadata) {
        const bool i_BelongsTo =
            i_AssetTypeMetadata->belongs_to(p_TypeId);

        if (i_BelongsTo) {
          return i_Identifier;
        }
      }
      return Util::Identifier();
    }

    Util::Identifier find_matching_asset_type(
        const Util::FilePathDescriptor &p_FilePathDescriptor,
        const Util::AssetManager::BundleId p_BundleId,
        const Util::Name p_BundleFileRole)
    {
      for (const auto [i_Identifier, i_AssetTypeMetadata] :
           g_AssetMetadata) {
        const bool i_Matches = i_AssetTypeMetadata->matches(
            p_FilePathDescriptor, p_BundleId, p_BundleFileRole);

        if (i_Matches) {
          return i_Identifier;
        }
      }
      return Util::Identifier();
    }

    const AssetTypeMetadata *
    find_asset_type(const Util::Identifier p_Identifier)
    {
      auto l_Pos = g_AssetMetadata.find(p_Identifier);

      if (l_Pos == g_AssetMetadata.end()) {
        return nullptr;
      }

      return l_Pos->second;
    }

    Renderer::EditorImage
    get_editor_image_for_handle(Util::Handle p_Handle)
    {
      Util::Identifier l_AssetTypeIdentifier =
          find_asset_type_for_typeid(p_Handle.get_type());

      if (!l_AssetTypeIdentifier.is_valid()) {
        // PERF: cache this and not search it every frame
        return Renderer::EditorImage::find_by_name(N(filetype_file));
      }

      const AssetTypeMetadata *l_AssetType =
          find_asset_type(l_AssetTypeIdentifier);

      if (!l_AssetType) {
        // PERF: cache this and not search it every frame
        return Renderer::EditorImage::find_by_name(N(filetype_file));
      }

      return l_AssetType->get_editor_image_for_handle(p_Handle);
    }

  } // namespace Editor
} // namespace Low
