#include "LowEditorAssets.h"

#include "LowEditorInternal.h"
#include "LowEditorMetadata.h"

#include "LowUtilAssert.h"
#include "LowUtilAssetManager.h"
#include "LowUtilContainers.h"
#include "LowUtilFileIO.h"
#include "LowUtilFileSystem.h"
#include "LowUtil.h"
#include "LowUtilHandle.h"
#include "LowUtilHashing.h"
#include "LowUtilLogger.h"
#include "LowUtilString.h"

#include "LowCore.h"

namespace Low {
  namespace Editor {
    namespace {
      Util::Map<AssetDirectoryId, AssetDirectory> g_Directories;
      Util::Map<AssetFileId, AssetFile> g_Files;

      struct DebouncedPath
      {
        DebouncedPath() : path("")
        {
        }
        DebouncedPath(const Util::String &p_Path) : path(p_Path)
        {
        }

        DebouncedPath(const Util::String &p_Path,
                      const float p_DebounceTime)
            : path(p_Path), debounce_time(p_DebounceTime)
        {
        }

        DebouncedPath(const char *p_Path) : path(p_Path)
        {
        }

        DebouncedPath(const std::string &p_Path)
            : path(p_Path.c_str())
        {
        }
        Util::String path;
        float debounce_time = 5.0f;
      };
      Util::List<DebouncedPath> g_DebouncedPaths;
    } // namespace

    static const AssetDirectoryId build_db_for_directory(
        const Util::String &p_Path,
        const AssetDirectoryId p_OwningDirectory = 0)
    {
      const Util::String l_Path = Util::PathHelper::normalize(p_Path);

      LOW_ASSERT_MSG(Util::FileIO::is_directory(l_Path.c_str()))
          << "Tried to build database for path '" << l_Path
          << "' that isn't a directory." << LOW_LOG_END;

      AssetDirectory l_Directory(Util::generate_unique_id());
      l_Directory.name = Util::PathHelper::get_name(l_Path);
      l_Directory.display_name =
          Util::StringHelper::prettify_name(l_Directory.name);
      l_Directory.path = l_Path;

      l_Directory.directory_id = p_OwningDirectory;

      Util::List<Util::String> l_Content;
      Util::FileIO::list_directory(p_Path.c_str(), l_Content);

      for (const Util::String &i_ContentPath : l_Content) {
        const Util::String i_Path =
            Util::PathHelper::normalize(i_ContentPath);

        if (Util::FileIO::is_directory(i_Path.c_str())) {
          const AssetDirectoryId i_DirId =
              build_db_for_directory(i_Path, l_Directory.id);
          l_Directory.directories.push_back(i_DirId);
        } else {
          AssetFile i_File(Util::generate_unique_id());
          i_File.name = Util::PathHelper::get_name(i_Path);
          i_File.display_name =
              Util::StringHelper::prettify_name(i_File.name);

          i_File.path_descriptor.fill_from_string(i_Path);

          i_File.directory_id = p_OwningDirectory;

          Util::AssetManager::PathSearchResult i_Result;
          const bool i_FoundBundle =
              Util::AssetManager::find_bundle_file_by_path(
                  i_File.path_descriptor.full_path, i_Result);

          i_File.bundle_id = i_Result.bundle_id;
          i_File.bundle_file_role = i_Result.role;

          i_File.asset_type_identifier = find_matching_asset_type(
              i_File.path_descriptor, i_File.bundle_id,
              i_File.bundle_file_role);

          if (!i_File.asset_type_identifier.is_valid()) {
            continue;
          }

          LOW_LOG_PROFILE << i_File.path_descriptor.full_path << " - "
                          << i_File.asset_type_identifier
                          << LOW_LOG_END;

          l_Directory.files.push_back(i_File.id);

          g_Files[i_File.id] = i_File;
        }
      }

      g_Directories.insert({l_Directory.id, l_Directory});

      return l_Directory.id;
    }

    static void build_initial_db()
    {
      build_db_for_directory(Util::get_project().dataPath);
    }

    static Util::String
    event_full_path(const std::filesystem::path &p_Path)
    {
      return Util::PathHelper::normalize(
          Util::get_project().dataPath + '/' +
          p_Path.string().c_str());
    }

    static void remove_file_from_db(const Util::String &p_Path)
    {
      for (auto it = g_Files.begin(); it != g_Files.end(); ++it) {
        if (it->second.path_descriptor.full_path != p_Path) {
          continue;
        }
        auto l_Directory =
            g_Directories.find(it->second.directory_id);
        if (l_Directory != g_Directories.end()) {
          eastl::erase(l_Directory->second.files, it->first);
        }
        g_Files.erase(it);
        return;
      }
    }

    static void remove_directory_from_db(const AssetDirectoryId p_Id)
    {
      auto l_Pos = g_Directories.find(p_Id);
      if (l_Pos == g_Directories.end()) {
        return;
      }
      const AssetDirectory l_Directory = l_Pos->second;
      for (const AssetDirectoryId i_Child : l_Directory.directories) {
        remove_directory_from_db(i_Child);
      }
      for (const AssetFileId i_FileId : l_Directory.files) {
        g_Files.erase(i_FileId);
      }
      auto l_Parent = g_Directories.find(l_Directory.directory_id);
      if (l_Parent != g_Directories.end()) {
        eastl::erase(l_Parent->second.directories, p_Id);
      }
      g_Directories.erase(p_Id);
    }

    static void remove_path_from_db(const Util::String &p_Path)
    {
      for (const auto &i_Entry : g_Directories) {
        if (i_Entry.second.path == p_Path) {
          remove_directory_from_db(i_Entry.first);
          return;
        }
      }
      remove_file_from_db(p_Path);
    }

    static void handle_file_events(
        const Util::List<Util::FileSystem::Watcher::Event> &p_Events)
    {
      for (const Util::FileSystem::Watcher::Event &i_Event :
           p_Events) {
        switch (i_Event.type) {
        case Util::FileSystem::Watcher::EventType::Added: {
          g_DebouncedPaths.emplace_back(i_Event.path.string());
          break;
        }
        case Util::FileSystem::Watcher::EventType::Removed: {
          remove_path_from_db(event_full_path(i_Event.path));
          break;
        }
        case Util::FileSystem::Watcher::EventType::Renamed: {
          if (i_Event.oldPath.has_value()) {
            remove_path_from_db(event_full_path(*i_Event.oldPath));
          }
          g_DebouncedPaths.emplace_back(i_Event.path.string());
          break;
        }
        default: {
          break;
        }
        }
      }
    }

    void start_asset_watcher()
    {
      build_initial_db();

      Util::AssetManager::subscribe_file_events(&handle_file_events);
    }

    static void refresh_path(const Util::String &p_Path)
    {
      // TODO: Implement
    }

    void tick_assets()
    {
      const float l_Delta = LOW_DELTA_TIME;

      for (auto it = g_DebouncedPaths.begin();
           it != g_DebouncedPaths.end();) {
        if (it->debounce_time <= 0) {
          refresh_path(it->path);
          it = g_DebouncedPaths.erase(it);
          continue;
        }

        it->debounce_time -= l_Delta;
        ++it;
      }
    }

    const AssetFile find_asset_file_checked(const AssetFileId p_Id)
    {
      AssetFile l_File;
      _LOW_ASSERT(find_asset_file(p_Id, l_File));

      return l_File;
    }

    bool find_asset_file(const AssetFileId p_Id, AssetFile &p_File)
    {
      auto l_Pos = g_Files.find(p_Id);

      if (l_Pos == g_Files.end()) {
        return false;
      }

      p_File = l_Pos->second;

      return true;
    }
  } // namespace Editor
} // namespace Low
