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

      Util::Map<Util::String, AssetDirectoryId> g_DirectoriesByPath;

      Util::Set<AssetDirectoryId> g_HiddenDirectories;

      bool g_Initialized = false;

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

    bool is_hidden_directory(const AssetDirectoryId p_DirectoryId)
    {
      if (!g_Initialized) {
        return false;
      }
      return g_HiddenDirectories.find(p_DirectoryId) !=
             g_HiddenDirectories.end();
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
      g_DirectoriesByPath.erase(l_Directory.path);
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
        const Util::FileSystem::Watcher::Event &p_Event)
    {
      switch (p_Event.type) {
      case Util::FileSystem::Watcher::EventType::Added:
      case Util::FileSystem::Watcher::EventType::Modified: {
        g_DebouncedPaths.emplace_back(p_Event.path.string());
        break;
      }
      case Util::FileSystem::Watcher::EventType::Removed: {
        remove_path_from_db(event_full_path(p_Event.path));
        break;
      }
      case Util::FileSystem::Watcher::EventType::Renamed: {
        if (p_Event.oldPath.has_value()) {
          remove_path_from_db(event_full_path(*p_Event.oldPath));
        }
        g_DebouncedPaths.emplace_back(p_Event.path.string());
        break;
      }
      default: {
        break;
      }
      }
    }

    bool is_asset_database_initialized()
    {
      return g_Initialized;
    }

    AssetDirectoryId get_asset_data_directory_id()
    {
      if (!is_asset_database_initialized()) {
        return 0;
      }

      return g_DirectoriesByPath[Util::PathHelper::normalize(
          Util::get_project().dataPath)];
    }

    static void sync_directory(const Util::String &p_Path);

    void start_asset_watcher()
    {
      const Util::String l_DataPath =
          Util::PathHelper::normalize(Util::get_project().dataPath);
      LOW_ASSERT_MSG(Util::FileIO::is_directory(l_DataPath.c_str()))
          << "Tried to build database for path '" << l_DataPath
          << "' that isn't a directory." << LOW_LOG_END;
      sync_directory(l_DataPath);

      Util::AssetManager::subscribe_file_handler(&handle_file_events);

      g_Initialized = true;
    }

    static void sync_file(const Util::String &p_Path,
                          const AssetDirectoryId p_DirectoryId)
    {
      auto l_OldDirectory = g_DirectoriesByPath.find(p_Path);
      if (l_OldDirectory != g_DirectoriesByPath.end()) {
        remove_directory_from_db(l_OldDirectory->second);
      }

      auto l_Directory = g_Directories.find(p_DirectoryId);
      if (l_Directory == g_Directories.end()) {
        return;
      }

      auto l_Existing = g_Files.end();
      for (auto it = g_Files.begin(); it != g_Files.end(); ++it) {
        if (it->second.path_descriptor.full_path == p_Path) {
          l_Existing = it;
          break;
        }
      }

      AssetFile l_File = l_Existing == g_Files.end()
                             ? AssetFile(Util::generate_unique_id())
                             : l_Existing->second;
      l_File.name = Util::PathHelper::get_base_name_no_ext(p_Path);
      l_File.display_name =
          Util::StringHelper::prettify_name(l_File.name);
      l_File.path_descriptor.fill_from_string(p_Path);
      l_File.directory_id = p_DirectoryId;

      Util::AssetManager::PathSearchResult l_Result{};
      const bool l_FoundBundle =
          Util::AssetManager::find_bundle_file_by_path(
              l_File.path_descriptor.full_path, l_Result);
      l_File.bundle_id = l_FoundBundle ? l_Result.bundle_id : 0;
      l_File.bundle_file_role =
          l_FoundBundle ? l_Result.role : Util::Name();
      l_File.asset_type_identifier = find_matching_asset_type(
          l_File.path_descriptor, l_File.bundle_id,
          l_File.bundle_file_role);

      if (!l_File.asset_type_identifier.is_valid()) {
        if (l_Existing != g_Files.end()) {
          remove_file_from_db(p_Path);
        }
        return;
      }

      if (l_Existing == g_Files.end()) {
        l_Directory->second.files.push_back(l_File.id);
      } else if (l_Existing->second.directory_id != p_DirectoryId) {
        auto l_OldDirectory =
            g_Directories.find(l_Existing->second.directory_id);
        if (l_OldDirectory != g_Directories.end()) {
          eastl::erase(l_OldDirectory->second.files, l_File.id);
        }
        l_Directory->second.files.push_back(l_File.id);
      }
      g_Files[l_File.id] = l_File;
    }

    static void sync_directory(const Util::String &p_Path)
    {
      if (!Util::FileIO::is_directory(p_Path.c_str())) {
        remove_path_from_db(p_Path);
        return;
      }

      auto l_Existing = g_DirectoriesByPath.find(p_Path);
      if (l_Existing == g_DirectoriesByPath.end()) {
        remove_file_from_db(p_Path);
        AssetDirectoryId l_ParentId = 0;
        if (p_Path != Util::PathHelper::normalize(
                          Util::get_project().dataPath)) {
          const std::filesystem::path l_ParentPath =
              std::filesystem::path(p_Path.c_str()).parent_path();
          const Util::String l_Parent = Util::PathHelper::normalize(
              l_ParentPath.string().c_str());
          auto l_ParentDirectory = g_DirectoriesByPath.find(l_Parent);
          if (l_ParentDirectory == g_DirectoriesByPath.end()) {
            return;
          }
          l_ParentId = l_ParentDirectory->second;
        }

        AssetDirectory l_NewDirectory(Util::generate_unique_id());
        l_NewDirectory.directory_id = l_ParentId;
        l_NewDirectory.path = p_Path;
        const AssetDirectoryId l_Id = l_NewDirectory.id;
        g_Directories.insert({l_Id, l_NewDirectory});
        g_DirectoriesByPath[p_Path] = l_Id;
        if (l_ParentId != 0) {
          g_Directories[l_ParentId].directories.push_back(l_Id);
        }
        if (l_NewDirectory.path ==
                Util::get_project().assetCachePath ||
            l_NewDirectory.path == Util::get_project().managedPath ||
            l_NewDirectory.path ==
                Util::get_project().visualScriptOut ||
            l_NewDirectory.path ==
                Util::get_project().editorImagesPath ||
            l_NewDirectory.path ==
                Util::project_data_path("editor") ||
            l_NewDirectory.path ==
                Util::project_data_path("assets") ||
            l_NewDirectory.path ==
                Util::project_data_path("/_internal")) {
          g_HiddenDirectories.insert(l_NewDirectory.id);
        }
        l_Existing = g_DirectoriesByPath.find(p_Path);
      }

      AssetDirectory &l_Directory = g_Directories[l_Existing->second];
      l_Directory.name = Util::PathHelper::get_name(p_Path);
      l_Directory.display_name =
          Util::StringHelper::prettify_name(l_Directory.name);

      Util::List<Util::String> l_Content;
      Util::FileIO::list_directory(p_Path.c_str(), l_Content);
      for (const Util::String &i_ContentPath : l_Content) {
        const Util::String i_Path =
            Util::PathHelper::normalize(i_ContentPath);
        if (Util::FileIO::is_directory(i_Path.c_str())) {
          sync_directory(i_Path);
        } else if (std::filesystem::is_regular_file(i_Path.c_str())) {
          sync_file(i_Path, l_Directory.id);
        }
      }

      const Util::List<AssetDirectoryId> l_ChildDirectories =
          l_Directory.directories;
      for (const AssetDirectoryId i_Id : l_ChildDirectories) {
        if (!Util::FileIO::is_directory(
                g_Directories[i_Id].path.c_str())) {
          remove_directory_from_db(i_Id);
        }
      }
      const Util::List<AssetFileId> l_ChildFiles = l_Directory.files;
      for (const AssetFileId i_Id : l_ChildFiles) {
        if (!std::filesystem::is_regular_file(
                g_Files[i_Id].path_descriptor.full_path.c_str())) {
          remove_file_from_db(
              g_Files[i_Id].path_descriptor.full_path);
        }
      }
    }

    static void sync_path(const Util::String &p_Path)
    {
      const Util::String l_Path =
          event_full_path(std::filesystem::path(p_Path.c_str()));
      if (!std::filesystem::exists(l_Path.c_str())) {
        remove_path_from_db(l_Path);
        return;
      }

      if (g_DirectoriesByPath.find(l_Path) !=
              g_DirectoriesByPath.end() &&
          Util::FileIO::is_directory(l_Path.c_str())) {
        sync_directory(l_Path);
        return;
      }

      const std::filesystem::path l_ParentPath =
          std::filesystem::path(l_Path.c_str()).parent_path();
      const Util::String l_Parent =
          Util::PathHelper::normalize(l_ParentPath.string().c_str());
      auto l_ParentDirectory = g_DirectoriesByPath.find(l_Parent);
      if (l_ParentDirectory == g_DirectoriesByPath.end()) {
        // A newly created parent may still be waiting in the event
        // queue.
        std::filesystem::path l_Ancestor = l_ParentPath;
        while (!l_Ancestor.empty()) {
          const Util::String l_AncestorPath =
              Util::PathHelper::normalize(
                  l_Ancestor.string().c_str());
          if (g_DirectoriesByPath.find(l_AncestorPath) !=
              g_DirectoriesByPath.end()) {
            sync_directory(l_AncestorPath);
            return;
          }
          const std::filesystem::path l_Next =
              l_Ancestor.parent_path();
          if (l_Next == l_Ancestor) {
            break;
          }
          l_Ancestor = l_Next;
        }
        return;
      }

      if (Util::FileIO::is_directory(l_Path.c_str())) {
        sync_directory(l_Path);
      } else if (std::filesystem::is_regular_file(l_Path.c_str())) {
        sync_file(l_Path, l_ParentDirectory->second);
      }
    }

    void tick_assets()
    {
      const float l_Delta = LOW_DELTA_TIME;

      for (auto it = g_DebouncedPaths.begin();
           it != g_DebouncedPaths.end();) {
        if (it->debounce_time <= 0) {
          sync_path(it->path);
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

    bool find_asset_directory(const AssetDirectoryId p_Id,
                              AssetDirectory &p_Directory)
    {
      auto l_Pos = g_Directories.find(p_Id);

      if (l_Pos == g_Directories.end()) {
        return false;
      }

      p_Directory = l_Pos->second;

      return true;
    }
  } // namespace Editor
} // namespace Low
