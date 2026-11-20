#pragma once

#include "LowMath.h"
#include "LowUtilAssetManager.h"
#include "LowUtilContainers.h"
#include "LowUtilHashing.h"
#include "LowUtilString.h"

namespace Low {
  namespace Editor {
    using AssetFileId = u64;
    using AssetDirectoryId = u64;

    struct AssetDirectory
    {
      AssetDirectory() : id(Util::generate_unique_id())
      {
      }
      AssetDirectory(const AssetDirectoryId p_Id) : id(p_Id)
      {
      }
      const AssetDirectoryId id;

      Util::String name;
      Util::String display_name;
      Util::String path;

      Util::List<AssetDirectoryId> directories;
      Util::List<AssetFileId> files;

      AssetDirectoryId directory_id = 0;
    };

    struct AssetFile
    {
      AssetFile() : id(Util::generate_unique_id())
      {
      }
      AssetFile(const AssetFileId p_Id) : id(p_Id)
      {
      }
      AssetFileId id;

      Util::String name;
      Util::String display_name;

      Util::FilePathDescriptor path_descriptor;

      Util::Identifier asset_type_identifier;

      Util::AssetManager::BundleId bundle_id;
      Util::Name bundle_file_role;

      AssetDirectoryId directory_id = 0;
    };

    const AssetFile find_asset_file_checked(const AssetFileId p_Id);
    [[nodiscard]] bool find_asset_file(const AssetFileId p_Id,
                                       AssetFile &p_File);

  } // namespace Editor
} // namespace Low