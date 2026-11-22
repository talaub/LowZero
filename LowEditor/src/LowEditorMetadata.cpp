#include "LowEditorMetadata.h"

#include "LowEditor.h"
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

    Renderer::EditorImage AssetTypeMetadata::get_editor_image(
        const AssetFileId p_FileId) const
    {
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

    bool AssetTypeMetadata::open(const AssetFileId p_FileId) const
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

      if (!l_Bundle.handle.generic_alive_check()) {
        return false;
      }

      open_widget_for_handle(l_Bundle.handle);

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
  } // namespace Editor
} // namespace Low
