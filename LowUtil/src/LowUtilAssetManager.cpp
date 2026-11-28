#include "LowUtilAssetManager.h"

#include "LowUtilAssert.h"
#include "LowUtilContainers.h"
#include "LowUtilFileIO.h"
#include "LowUtilFileSystem.h"
#include "LowUtil.h"
#include "LowUtilHandle.h"
#include "LowUtilLogger.h"
#include "LowUtilProfiler.h"
#include "LowUtilSerialization.h"
#include "LowUtilString.h"
#include <filesystem>

#define EVENT_DEBOUNCE_TIME 2.0f

#define AM_LOG_ERROR LOW_LOG_ERROR << "[AssetManager] "
#define AM_LOG_WARN LOW_LOG_WARN << "[AssetManager] "
#define AM_LOG_DEBUG LOW_LOG_DEBUG << "[AssetManager] "
#define AM_LOG_INFO LOW_LOG_INFO << "[AssetManager] "

namespace Low {
  namespace Util {
    List<AssetManager::AssetType> g_AssetTypes;
    List<AssetManager::AssetImporter> g_AssetImporters;

    List<AssetManager::BundleInvalidHandler> g_BundleInvalidHandlers;

    struct AssetRecord
    {
      String path;
      Handle handle;
      u64 unique_id;
      Util::Name name;

      AssetRecord()
      {
      }
      AssetRecord(Handle h, const String p) : path(p), handle(h)
      {
        if (Handle::is_registered_type(h.get_type())) {
          RTTI::TypeInfo &l_TypeInfo =
              Handle::get_type_info(h.get_type());
          {
            auto l_Pos = l_TypeInfo.properties.find(N(unique_id));
            if (l_Pos != l_TypeInfo.properties.end()) {
              l_Pos->second.get(h, &unique_id);
            }
          }
          {
            auto l_Pos = l_TypeInfo.properties.find(N(name));
            if (l_Pos != l_TypeInfo.properties.end()) {
              l_Pos->second.get(h, &name);
            }
          }
        }
      }
    };

    List<AssetRecord> g_AssetRecords;

    FileSystem::Watcher g_DataWatcher;

    static String normalize_asset_path(const String &p_Path)
    {
      return PathHelper::normalize(p_Path);
    }

    static bool is_asset_cache_path(const String &p_Path)
    {
      return FileSystem::is_file_in_directory(
          std::filesystem::path(p_Path.c_str()),
          std::filesystem::path(
              project_asset_cache_path().get().c_str()),
          true);
    }

    static AssetRecord *
    find_asset_record_by_path(const String &p_Path)
    {
      const String l_Path = normalize_asset_path(p_Path);
      for (AssetRecord &i_Record : g_AssetRecords) {
        if (i_Record.path == l_Path) {
          return &i_Record;
        }
      }

      return nullptr;
    }

    static AssetRecord *find_primary_asset_record(Handle p_Handle)
    {
      for (AssetRecord &i_Record : g_AssetRecords) {
        if (i_Record.handle == p_Handle) {
          return &i_Record;
        }
      }

      return nullptr;
    }

    static void upsert_asset_record(const AssetRecord &p_Record)
    {
      if (AssetRecord *i_Record =
              find_asset_record_by_path(p_Record.path)) {
        *i_Record = p_Record;
        return;
      }

      g_AssetRecords.push_back(p_Record);
    }

    struct LoadEntry
    {
      String path;
      AssetManager::LoadPriority priority;
      Handle handle;
    };

    static auto g_LoadEntryComparator = [](const LoadEntry &p_A,
                                           const LoadEntry &p_B) {
      return p_A.priority > p_B.priority;
    };

    static List<LoadEntry> g_LoadEntriesContainer;

    static PriorityQueue<LoadEntry, decltype(g_LoadEntryComparator)>
        g_LoadEntries(g_LoadEntryComparator, g_LoadEntriesContainer);

    struct FileEvent
    {
      FileSystem::Watcher::Event fsEvent;
      float timer;
    };

    List<FileEvent> g_QueuedEvents;

    static bool
    find_asset_type(const u16 p_TypeId,
                    AssetManager::AssetType &p_OutAssetType)
    {
      for (AssetManager::AssetType &i_AssetType : g_AssetTypes) {
        if (i_AssetType.typeId == p_TypeId) {
          p_OutAssetType = i_AssetType;
          return true;
        }
      }

      return false;
    }

    static bool
    find_asset_importer(const u16 p_TypeId,
                        AssetManager::AssetImporter &p_OutAssetType)
    {
      for (AssetManager::AssetImporter &i_AssetType :
           g_AssetImporters) {
        if (i_AssetType.typeId == p_TypeId) {
          p_OutAssetType = i_AssetType;
          return true;
        }
      }

      return false;
    }

    static void upsert_asset_importer(
        const AssetManager::AssetImporter &p_Registrator)
    {
      for (AssetManager::AssetImporter &i_AssetType :
           g_AssetImporters) {
        if (i_AssetType.typeId == p_Registrator.typeId) {
          i_AssetType = p_Registrator;
          return;
        }
      }

      g_AssetImporters.push_back(p_Registrator);
    }

    static void
    initialize_asset(const AssetManager::AssetType &p_AssetType,
                     const Util::String p_Path)
    {
      if (p_AssetType.initializer) {
        Util::Handle l_Handle = p_AssetType.initializer(p_Path);

        AssetManager::_register(l_Handle, p_Path);
        if (p_AssetType.bundleCreator) {
          p_AssetType.bundleCreator(l_Handle, p_Path);
        }
      } else {
        LOW_LOG_ERROR << "Failed to initialize " << p_AssetType.name
                      << " using path " << p_Path << LOW_LOG_END;
        LOW_ASSERT(
            false,
            "Trying to initialize asset put no initializer found.");
      }
    }

    static void
    initialize_assets(const AssetManager::AssetType p_AssetType)
    {
      List<String> l_Paths;
      for (auto it : p_AssetType.initializeDirectories) {
        for (auto sit : p_AssetType.assetSuffixes) {
          Util::FileSystem::collect_files_with_suffix(
              it.path.c_str(), sit.c_str(), l_Paths, it.recursive);
        }
      }

      RTTI::TypeInfo l_Info =
          Handle::get_type_info(p_AssetType.typeId);

      for (auto it : l_Paths) {

        initialize_asset(p_AssetType, it);
      }
    }

    static void run_importer_startup_import(
        const AssetManager::AssetImporter &p_Importer)
    {
      if (!p_Importer.importOnStartup || !p_Importer.importer) {
        return;
      }

      AssetManager::AssetType l_RuntimeAssetType;
      if (!find_asset_type(p_Importer.typeId, l_RuntimeAssetType)) {
        return;
      }

      List<String> l_Paths;
      for (auto it : p_Importer.importDirectories) {
        for (auto sit : p_Importer.rawSuffixes) {
          Util::FileSystem::collect_files_with_suffix(
              it.path.c_str(), sit.c_str(), l_Paths, it.recursive);
        }
      }

      for (auto i_Path : l_Paths) {
        if (is_asset_cache_path(i_Path)) {
          continue;
        }

        const Util::String l_ImportedPath =
            p_Importer.importer(PathHelper::normalize(i_Path));
        if (!l_ImportedPath.empty()) {
          initialize_asset(l_RuntimeAssetType, l_ImportedPath);
        }
      }
    }

    static AssetManager::FileEventType convert_file_event_type(
        const FileSystem::Watcher::EventType p_Type)
    {
      switch (p_Type) {
      case FileSystem::Watcher::EventType::Added:
        return AssetManager::FileEventType::Added;
      case FileSystem::Watcher::EventType::Modified:
        return AssetManager::FileEventType::Modified;
      case FileSystem::Watcher::EventType::Removed:
        return AssetManager::FileEventType::Removed;
      case FileSystem::Watcher::EventType::Overflow:
        return AssetManager::FileEventType::Modified;
      }

      return AssetManager::FileEventType::Modified;
    }

    static bool process_importer_file_event(
        const FileSystem::Watcher::Event &p_Event,
        const String &p_FullEventPath)
    {
      // Removals are handled by the bundle policies, not by importers
      if (p_Event.type == FileSystem::Watcher::EventType::Removed) {
        return false;
      }

      for (auto i_Type : g_AssetImporters) {
        bool i_IsRawAsset = false;
        for (auto i_RawSuffix : i_Type.rawSuffixes) {
          if (StringHelper::ends_with(p_FullEventPath, i_RawSuffix)) {
            i_IsRawAsset = true;
            break;
          }
        }

        if (!i_IsRawAsset) {
          continue;
        }

        for (auto i_ImportDir : i_Type.importDirectories) {
          if (!i_ImportDir.autoscan) {
            continue;
          }

          const bool i_IsValidImportDir =
              FileSystem::is_file_in_directory(
                  std::filesystem::path(p_FullEventPath.c_str()),
                  std::filesystem::path(i_ImportDir.path.c_str()),
                  i_ImportDir.recursive);

          if (!i_IsValidImportDir) {
            continue;
          }

          if (i_Type.importer) {
            const Util::String l_ImportedPath =
                i_Type.importer(p_FullEventPath);

            if (l_ImportedPath.empty()) {
              continue;
            }

            AssetManager::AssetType l_RuntimeAssetType;
            if (find_asset_type(i_Type.typeId, l_RuntimeAssetType)) {
              initialize_asset(l_RuntimeAssetType, l_ImportedPath);
            }

            return true;
          }

          return true;
        }
      }

      return false;
    }

    void AssetManager::register_asset_type(
        const AssetManager::AssetType &p_Registrator)
    {
      g_AssetTypes.push_back(p_Registrator);

      if (p_Registrator.initializeOnStartup) {
        initialize_assets(p_Registrator);
      }
    }

    void AssetManager::register_asset_importer(
        const AssetManager::AssetImporter &p_Registrator)
    {
      upsert_asset_importer(p_Registrator);
      run_importer_startup_import(p_Registrator);
    }

    void AssetManager::initialize()
    {
#ifdef LOW_EDITOR_BUILD
      LOW_ASSERT(g_DataWatcher.start(get_project().dataPath),
                 "Failed to start raw asset file watcher.");
#endif
    }

    void AssetManager::cleanup()
    {
#ifdef LOW_EDITOR_BUILD
      g_DataWatcher.stop();
#endif
    }

    static bool handle_bundle_file_removed(const String &p_Path);

    static void handle_file_event(FileSystem::Watcher::Event p_Event)
    {
      const String l_FullEventPath =
          PathHelper::normalize(get_project().dataPath + '/' +
                                p_Event.path.string().c_str());

      if (is_asset_cache_path(l_FullEventPath)) {
        return;
      }

      if (p_Event.type == FileSystem::Watcher::EventType::Removed &&
          handle_bundle_file_removed(l_FullEventPath)) {
        return;
      }

      if (process_importer_file_event(p_Event, l_FullEventPath)) {
        return;
      }

      for (auto i_Type : g_AssetTypes) {
        if (i_Type.autoInitialize &&
            p_Event.type != FileSystem::Watcher::EventType::Removed) {
          for (auto i_Suffix : i_Type.assetSuffixes) {
            if (StringHelper::ends_with(l_FullEventPath, i_Suffix)) {
              for (auto i_Dir : i_Type.initializeDirectories) {
                const bool i_IsValidInitDir =
                    FileSystem::is_file_in_directory(
                        std::filesystem::path(
                            l_FullEventPath.c_str()),
                        std::filesystem::path(i_Dir.path.c_str()),
                        i_Dir.recursive);

                if (i_IsValidInitDir) {
                  AssetRecord *l_Record =
                      find_asset_record_by_path(l_FullEventPath);
                  if (l_Record) {
                    if (i_Type.fileEvent) {
                      i_Type.fileEvent(
                          l_Record->handle, l_FullEventPath,
                          convert_file_event_type(p_Event.type));
                    }
                  } else {
                    initialize_asset(i_Type, l_FullEventPath);
                  }
                }
              }
              break;
            }
          }
        }
      }
    }

    static List<AssetManager::FileEventSubscriber>
        g_FileEventSubscribers;
    static List<AssetManager::FileHandleSubsriber>
        g_FileHandleSubscribers;

    void AssetManager::subscribe_file_events(
        const FileEventSubscriber p_Fn)
    {
      g_FileEventSubscribers.push_back(p_Fn);
    }

    void AssetManager::subscribe_file_handler(
        const FileHandleSubsriber p_Fn)
    {
      g_FileHandleSubscribers.push_back(p_Fn);
    }

    static void poll_watcher(const float p_Delta)
    {

      auto l_Events = g_DataWatcher.poll();

      if (!l_Events.empty()) {
        for (const auto &i_Subscriber : g_FileEventSubscribers) {
          i_Subscriber(l_Events);
        }
      }

      for (auto &i_Event : l_Events) {
        if (i_Event.type ==
            Util::FileSystem::Watcher::EventType::Overflow) {
          continue;
        }

        bool i_AddEvent = true;

        for (auto &i_QueuedEvent : g_QueuedEvents) {
          if (i_QueuedEvent.fsEvent.path == i_Event.path) {

            if (i_QueuedEvent.fsEvent.type == i_Event.type) {
              i_AddEvent = false;
              break;
            }

            if (i_QueuedEvent.fsEvent.type ==
                    FileSystem::Watcher::EventType::Added &&
                i_Event.type ==
                    FileSystem::Watcher::EventType::Modified) {
              i_AddEvent = false;
              break;
            }
          }
        }

        if (i_AddEvent) {
          g_QueuedEvents.push_back({i_Event, EVENT_DEBOUNCE_TIME});
        }
      }
    }

    static void tick_scheduled_events(const float p_Delta)
    {
      for (auto it = g_QueuedEvents.begin();
           it != g_QueuedEvents.end();) {
        it->timer -= p_Delta;

        if (it->timer <= 0.0f) {
          handle_file_event(it->fsEvent);
          for (auto i_Subscriber : g_FileHandleSubscribers) {
            i_Subscriber(it->fsEvent);
          }
          it = g_QueuedEvents.erase(it);

        } else {
          ++it;
        }
      }
    }

    static void load_entry(const LoadEntry &p_Entry)
    {
      Serial::Node l_Node =
          Serial::load_yaml_file(p_Entry.path.c_str());
      // PERF: Maybe cache typeinfo in load entry
      const RTTI::TypeInfo &l_TypeInfo =
          Handle::get_type_info(p_Entry.handle.get_type());

      // TODO: Check if handle is still alive
      l_TypeInfo.post_load(p_Entry.handle, l_Node);
    }

    static void tick_load_queue(const float p_Delta)
    {
      if (g_LoadEntries.empty()) {
        return;
      }

      // Only do one entry per frame right now

      const LoadEntry l_Entry = g_LoadEntries.top();
      g_LoadEntries.pop();

      // PERF: Move out into separate thread
      // TODO: Load yaml on different thread
      load_entry(l_Entry);
    }

    void AssetManager::tick(const float p_Delta)
    {
      tick_load_queue(p_Delta);

#ifdef LOW_EDITOR_BUILD
      tick_scheduled_events(p_Delta);

      poll_watcher(p_Delta);
#endif
    }

    Handle AssetManager::_find_by_path(const String p_Path)
    {
      if (AssetRecord *l_Record = find_asset_record_by_path(p_Path)) {
        return l_Record->handle;
      }

      return Handle::DEAD;
    }

    bool AssetManager::_find_importer(const u16 p_TypeId,
                                      AssetImporter &p_OutRegistrator)
    {
      return find_asset_importer(p_TypeId, p_OutRegistrator);
    }

    Handle AssetManager::_create(const u16 p_TypeId,
                                 const Name p_Name)
    {
      AssetType l_AssetType;
      if (!find_asset_type(p_TypeId, l_AssetType)) {
        AM_LOG_ERROR
            << "Tried to create asset of unregistered asset type."
            << LOW_LOG_END;
        return Handle::DEAD;
      }

      if (!l_AssetType.creatable) {
        AM_LOG_ERROR << "Tried to create asset of asset type that "
                        "is not marked as creatable."
                     << LOW_LOG_END;
        return Handle::DEAD;
      }

      if (l_AssetType.assetSuffixes.empty()) {
        AM_LOG_ERROR << "Tried to create asset of asset type without "
                        "assigned suffix."
                     << LOW_LOG_END;
        return Handle::DEAD;
      }

      const AssetManager::NameCreationResult l_Result =
          l_AssetType.nameCreator(p_Name);

      _register(l_Result.handle, l_Result.path);

      if (l_AssetType.bundleCreator) {
        l_AssetType.bundleCreator(l_Result.handle, l_Result.path);
      }

      _save(l_Result.handle);

      return l_Result.handle;
    }

    Handle AssetManager::_create(const u16 p_TypeId,
                                 const Name p_Name,
                                 const String p_Path)
    {
      String l_Path = PathHelper::normalize(p_Path);
      if (!StringHelper::ends_with(l_Path, "/")) {
        l_Path += "/";
      }

      AssetType l_AssetType;
      if (!find_asset_type(p_TypeId, l_AssetType)) {
        AM_LOG_ERROR
            << "Tried to create asset of unregistered asset type."
            << LOW_LOG_END;
        return Handle::DEAD;
      }

      if (!l_AssetType.creatable) {
        AM_LOG_ERROR << "Tried to create asset of asset type that "
                        "is not marked as creatable."
                     << LOW_LOG_END;
        return Handle::DEAD;
      }

      if (l_AssetType.assetSuffixes.empty()) {
        AM_LOG_ERROR << "Tried to create asset of asset type without "
                        "assigned suffix."
                     << LOW_LOG_END;
        return Handle::DEAD;
      }

      l_Path += p_Name.c_str();
      l_Path += l_AssetType.assetSuffixes[0];

      AM_LOG_DEBUG << "Creating asset at '" << l_Path << "'"
                   << LOW_LOG_END;

      Handle l_Asset = l_AssetType.pathCreator(p_Name, l_Path);

      _register(l_Asset, l_Path);

      _save(l_Asset);

      if (l_AssetType.bundleCreator) {
        l_AssetType.bundleCreator(l_Asset, l_Path);
      }

      return l_Asset;
    }

    void AssetManager::_save(Util::Handle p_Handle)
    {
      AssetManager::AssetType l_AssetType;
      if (!find_asset_type(p_Handle.get_type(), l_AssetType)) {
        AM_LOG_ERROR << "Tried to save handle but could not find "
                        "registered asset type for it."
                     << LOW_LOG_END;
        return;
      }

      if (!l_AssetType.supportsSaving) {
        AM_LOG_ERROR << "Tried to save handle but asset type does "
                        "not support saving."
                     << LOW_LOG_END;
        return;
      }

      if (l_AssetType.saver) {
        l_AssetType.saver(p_Handle);
        return;
      }

      if (!l_AssetType.storeSettings.pathPropertyName.is_valid()) {
        AM_LOG_ERROR << "Tried to save handle but asset type does "
                        "not have a valid path property set."
                     << LOW_LOG_END;
        return;
      }

      RTTI::TypeInfo &l_TypeInfo =
          Handle::get_type_info(p_Handle.get_type());
      RTTI::PropertyInfo &l_PathProperty =
          l_TypeInfo
              .properties[l_AssetType.storeSettings.pathPropertyName];
      const String l_Path =
          *(String *)l_PathProperty.get_return(p_Handle);

      Serial::Node l_SaveNode;
      l_TypeInfo.serialize(p_Handle, l_SaveNode);

      Serial::write_yaml_file(l_Path.c_str(), l_SaveNode);
    }

    void AssetManager::_load_sync(Util::Handle p_Handle)
    {
      AssetManager::AssetType l_AssetType;
      if (!find_asset_type(p_Handle.get_type(), l_AssetType)) {
        AM_LOG_ERROR << "Tried to load handle but could not find "
                        "registered asset type for it."
                     << LOW_LOG_END;
        return;
      }

      if (!l_AssetType.supportsLoading) {
        AM_LOG_ERROR << "Tried to load handle but asset type does "
                        "not support loading."
                     << LOW_LOG_END;
        return;
      }

      if (!l_AssetType.isLoadable(p_Handle)) {
        AM_LOG_WARN
            << "Tried to load handle but handle is not loadable."
            << LOW_LOG_END;
        return;
      }

      if (l_AssetType.loader) {
        l_AssetType.loader(p_Handle);
        return;
      }

      if (!l_AssetType.storeSettings.pathPropertyName.is_valid()) {
        AM_LOG_ERROR << "Tried to load handle but asset type does "
                        "not have a valid path property set."
                     << LOW_LOG_END;
        return;
      }

      RTTI::TypeInfo &l_TypeInfo =
          Handle::get_type_info(p_Handle.get_type());
      RTTI::PropertyInfo &l_PathProperty =
          l_TypeInfo
              .properties[l_AssetType.storeSettings.pathPropertyName];
      const String l_Path =
          *(String *)l_PathProperty.get_return(p_Handle);

      LoadEntry l_Entry;
      l_Entry.handle = p_Handle;
      l_Entry.path = l_Path;

      load_entry(l_Entry);
    }

    void AssetManager::_load(Util::Handle p_Handle,
                             const LoadPriority p_Priority)
    {
      AssetManager::AssetType l_AssetType;
      if (!find_asset_type(p_Handle.get_type(), l_AssetType)) {
        AM_LOG_ERROR << "Tried to load handle but could not find "
                        "registered asset type for it."
                     << LOW_LOG_END;
        return;
      }

      if (!l_AssetType.supportsLoading) {
        AM_LOG_ERROR << "Tried to load handle but asset type does "
                        "not support loading."
                     << LOW_LOG_END;
        return;
      }

      if (!l_AssetType.isLoadable(p_Handle)) {
        AM_LOG_WARN
            << "Tried to load handle but handle is not loadable."
            << LOW_LOG_END;
        return;
      }

      // TODO: Move to separate thread?
      if (l_AssetType.loader) {
        l_AssetType.loader(p_Handle);
        return;
      }

      if (!l_AssetType.storeSettings.pathPropertyName.is_valid()) {
        AM_LOG_ERROR << "Tried to load handle but asset type does "
                        "not have a valid path property set."
                     << LOW_LOG_END;
        return;
      }

      RTTI::TypeInfo &l_TypeInfo =
          Handle::get_type_info(p_Handle.get_type());
      RTTI::PropertyInfo &l_PathProperty =
          l_TypeInfo
              .properties[l_AssetType.storeSettings.pathPropertyName];
      const String l_Path =
          *(String *)l_PathProperty.get_return(p_Handle);

      // PERF: Remove string copy and rework emplace
      LoadEntry l_Entry;
      l_Entry.handle = p_Handle;
      l_Entry.path = l_Path;
      l_Entry.priority = p_Priority;

      g_LoadEntries.emplace(l_Entry);
    }

    void AssetManager::_register(Util::Handle p_Handle,
                                 Util::String p_Path)
    {
      upsert_asset_record(
          AssetRecord(p_Handle, normalize_asset_path(p_Path)));

      AssetType l_AssetType;
      if (find_asset_type(p_Handle.get_type(), l_AssetType)) {
        if (l_AssetType.postRegister) {
          l_AssetType.postRegister(p_Handle);
        }
      }
    }

    void AssetManager::_register(Util::Handle p_Handle,
                                 Util::String p_Path,
                                 Util::Name p_Name,
                                 const u64 p_UniqueId)
    {
      AssetRecord l_Record;
      l_Record.handle = p_Handle;
      l_Record.unique_id = p_UniqueId;
      l_Record.path = normalize_asset_path(p_Path);
      l_Record.name = p_Name;

      upsert_asset_record(l_Record);

      AssetType l_AssetType;
      if (find_asset_type(p_Handle.get_type(), l_AssetType)) {
        if (l_AssetType.postRegister) {
          l_AssetType.postRegister(p_Handle);
        }
      }
    }

    void AssetManager::_register_alias(Util::Handle p_Handle,
                                       Util::String p_Path)
    {
      AssetRecord l_Record;
      if (AssetRecord *i_Primary =
              find_primary_asset_record(p_Handle)) {
        l_Record = *i_Primary;
        l_Record.path = normalize_asset_path(p_Path);
      } else {
        l_Record =
            AssetRecord(p_Handle, normalize_asset_path(p_Path));
      }

      upsert_asset_record(l_Record);
    }

    Map<AssetManager::BundleId, AssetManager::Bundle> g_Bundles;
    Map<u16, Map<Name, AssetManager::Regenerator>> g_Regenerators;
    Map<u16, AssetManager::DependencyCallback> g_OwnedLostHandlers;

    static bool get_handle_unique_id(Handle p_Handle, u64 &p_OutId)
    {
      if (!Handle::is_registered_type(p_Handle.get_type())) {
        return false;
      }

      RTTI::TypeInfo &l_TypeInfo =
          Handle::get_type_info(p_Handle.get_type());
      auto l_Pos = l_TypeInfo.properties.find(N(unique_id));
      if (l_Pos == l_TypeInfo.properties.end()) {
        return false;
      }

      l_Pos->second.get(p_Handle, &p_OutId);
      return true;
    }

    static AssetManager::Bundle *
    find_bundle_by_handle(Handle p_Handle)
    {
      if (!p_Handle.generic_alive_check()) {
        return nullptr;
      }
      u64 l_Id = 0ull;
      if (!get_handle_unique_id(p_Handle, l_Id)) {
        return nullptr;
      }

      auto l_Pos = g_Bundles.find(l_Id);
      if (l_Pos == g_Bundles.end()) {
        return nullptr;
      }

      return &l_Pos->second;
    }

    // Edges are recorded by bundle id so they can be declared before
    // both bundles exist, load order of assets is arbitrary
    struct PendingEdge
    {
      AssetManager::BundleId from = 0ull;
      AssetManager::BundleId to = 0ull;
      AssetManager::DependencyKind kind =
          AssetManager::DependencyKind::Hard;
      AssetManager::DependencyCallback callback;
    };

    List<PendingEdge> g_PendingEdges;

    static void attach_dependency(
        AssetManager::Bundle &p_From, AssetManager::Bundle &p_To,
        const AssetManager::DependencyKind p_Kind,
        const AssetManager::DependencyCallback &p_Callback)
    {
      for (AssetManager::BundleDependency &i_Dependency :
           p_From.dependsOn) {
        if (i_Dependency.dependsOn == p_To.id &&
            i_Dependency.kind == p_Kind) {
          i_Dependency.callback = p_Callback;
          return;
        }
      }

      AssetManager::BundleDependency l_Dependency;
      l_Dependency.dependsOn = p_To.id;
      l_Dependency.kind = p_Kind;
      l_Dependency.callback = p_Callback;
      p_From.dependsOn.push_back(l_Dependency);

      bool l_AlreadyDependent = false;
      for (AssetManager::BundleId i_Id : p_To.dependents) {
        if (i_Id == p_From.id) {
          l_AlreadyDependent = true;
          break;
        }
      }

      if (!l_AlreadyDependent) {
        p_To.dependents.push_back(p_From.id);
      }
    }

    static void add_dependency_by_id(
        const AssetManager::BundleId p_From,
        const AssetManager::BundleId p_To,
        const AssetManager::DependencyKind p_Kind,
        const AssetManager::DependencyCallback &p_Callback)
    {
      auto l_From = g_Bundles.find(p_From);
      auto l_To = g_Bundles.find(p_To);

      if (l_From != g_Bundles.end() && l_To != g_Bundles.end()) {
        attach_dependency(l_From->second, l_To->second, p_Kind,
                          p_Callback);
        return;
      }

      for (PendingEdge &i_Edge : g_PendingEdges) {
        if (i_Edge.from == p_From && i_Edge.to == p_To &&
            i_Edge.kind == p_Kind) {
          i_Edge.callback = p_Callback;
          return;
        }
      }

      PendingEdge l_Edge;
      l_Edge.from = p_From;
      l_Edge.to = p_To;
      l_Edge.kind = p_Kind;
      l_Edge.callback = p_Callback;
      g_PendingEdges.push_back(l_Edge);
    }

    static void
    resolve_pending_edges(const AssetManager::BundleId p_Id)
    {
      for (auto it = g_PendingEdges.begin();
           it != g_PendingEdges.end();) {
        if (it->from != p_Id && it->to != p_Id) {
          ++it;
          continue;
        }

        auto i_From = g_Bundles.find(it->from);
        auto i_To = g_Bundles.find(it->to);
        if (i_From == g_Bundles.end() || i_To == g_Bundles.end()) {
          ++it;
          continue;
        }

        attach_dependency(i_From->second, i_To->second, it->kind,
                          it->callback);
        it = g_PendingEdges.erase(it);
      }
    }

    static void
    remove_pending_edges(const AssetManager::BundleId p_Id)
    {
      for (auto it = g_PendingEdges.begin();
           it != g_PendingEdges.end();) {
        if (it->from == p_Id || it->to == p_Id) {
          it = g_PendingEdges.erase(it);
        } else {
          ++it;
        }
      }
    }

    AssetManager::BundleId
    AssetManager::register_bundle(const Bundle &p_Bundle)
    {
      u64 l_Id = 0ull;
      if (!get_handle_unique_id(p_Bundle.handle, l_Id)) {
        AM_LOG_ERROR << "Tried to register a bundle for a handle "
                        "without a unique_id property."
                     << LOW_LOG_END;
        return 0ull;
      }

      Bundle l_Bundle = p_Bundle;

      // Normalize file paths
      for (AssetManager::BundleFileDesc &i_File : l_Bundle.files) {
        i_File.path = PathHelper::normalize(i_File.path);
      }

      l_Bundle.id = l_Id;

      auto l_Existing = g_Bundles.find(l_Id);
      if (l_Existing != g_Bundles.end()) {
        l_Bundle.dependsOn = l_Existing->second.dependsOn;
        l_Bundle.dependents = l_Existing->second.dependents;

        // Keep files that were added later (e.g. by the editor)
        // unless the new registration defines the same role itself
        for (const BundleFileDesc &i_Old : l_Existing->second.files) {
          bool l_RoleDefined = false;
          for (const BundleFileDesc &i_New : l_Bundle.files) {
            if (i_New.role == i_Old.role) {
              l_RoleDefined = true;
              break;
            }
          }

          if (!l_RoleDefined) {
            l_Bundle.files.push_back(i_Old);

            if (i_Old.onMissing == OnMissingPolicy::DeleteBundle) {
              l_Bundle.awaitsPrimary = false;
            }
          }
        }
      }

      g_Bundles[l_Id] = l_Bundle;

      for (const BundleFileDesc &i_File : l_Bundle.files) {
        AssetManager::_register_alias(p_Bundle.handle, i_File.path);
      }

      resolve_pending_edges(l_Id);

      return l_Id;
    }

    static void
    add_dependency(Util::Handle p_Bundle, Util::Handle p_DependsOn,
                   AssetManager::DependencyKind p_Kind,
                   const AssetManager::DependencyCallback &p_Callback)
    {
      u64 l_BundleId = 0ull;
      u64 l_DependsOnId = 0ull;
      if (!get_handle_unique_id(p_Bundle, l_BundleId) ||
          !get_handle_unique_id(p_DependsOn, l_DependsOnId)) {
        AM_LOG_ERROR << "Tried to register a bundle dependency for a "
                        "handle without a unique_id property."
                     << LOW_LOG_END;
        return;
      }

      add_dependency_by_id(l_BundleId, l_DependsOnId, p_Kind,
                           p_Callback);
    }

    void AssetManager::_hard_dependency(Util::Handle p_Bundle,
                                        Util::Handle p_DependsOn)
    {
      add_dependency(p_Bundle, p_DependsOn, DependencyKind::Hard,
                     nullptr);
    }

    void AssetManager::_soft_dependency(
        Util::Handle p_Bundle, Util::Handle p_DependsOn,
        const DependencyCallback p_Callback)
    {
      add_dependency(p_Bundle, p_DependsOn, DependencyKind::Soft,
                     p_Callback);
    }

    void AssetManager::register_owned_lost_handler(
        const u16 p_OwnerTypeId, const DependencyCallback p_Fn)
    {
      g_OwnedLostHandlers[p_OwnerTypeId] = p_Fn;
    }

    void
    AssetManager::_owns_by_id(const u64 p_OwnerUniqueId,
                              Util::Handle p_Owned,
                              const DependencyCallback p_Override)
    {
      u64 l_OwnedId = 0ull;
      if (!get_handle_unique_id(p_Owned, l_OwnedId)) {
        AM_LOG_ERROR << "Tried to register an owned asset without a "
                        "unique_id property."
                     << LOW_LOG_END;
        return;
      }

      DependencyCallback l_Callback = p_Override;
      if (!l_Callback) {
        l_Callback = [](Handle p_OwnerHandle, Handle p_LostHandle) {
          auto l_Pos =
              g_OwnedLostHandlers.find(p_OwnerHandle.get_type());
          if (l_Pos == g_OwnedLostHandlers.end() || !l_Pos->second) {
            AM_LOG_WARN << "An owned asset was lost but its owner "
                           "type has no handler registered."
                        << LOW_LOG_END;
            return;
          }

          l_Pos->second(p_OwnerHandle, p_LostHandle);
        };
      }

      add_dependency_by_id(l_OwnedId, p_OwnerUniqueId,
                           DependencyKind::Hard, nullptr);
      add_dependency_by_id(p_OwnerUniqueId, l_OwnedId,
                           DependencyKind::Soft, l_Callback);
    }

    void AssetManager::_owns(Util::Handle p_Owner,
                             Util::Handle p_Owned,
                             const DependencyCallback p_Override)
    {
      u64 l_OwnerId = 0ull;
      if (!get_handle_unique_id(p_Owner, l_OwnerId)) {
        AM_LOG_ERROR << "Tried to register an owner without a "
                        "unique_id property."
                     << LOW_LOG_END;
        return;
      }

      _owns_by_id(l_OwnerId, p_Owned, p_Override);
    }

    static void delete_bundle_internal(AssetManager::BundleId p_Id);

    static void
    react_to_dependency_removed(AssetManager::BundleId p_DependentId,
                                AssetManager::BundleId p_RemovedId,
                                Handle p_RemovedHandle)
    {
      auto l_Pos = g_Bundles.find(p_DependentId);
      if (l_Pos == g_Bundles.end()) {
        return;
      }

      bool l_CascadeDelete = false;
      for (auto it = l_Pos->second.dependsOn.begin();
           it != l_Pos->second.dependsOn.end();) {
        if (it->dependsOn != p_RemovedId) {
          ++it;
          continue;
        }

        if (it->kind == AssetManager::DependencyKind::Hard) {
          l_CascadeDelete = true;
        } else if (it->callback) {
          it->callback(l_Pos->second.handle, p_RemovedHandle);
        }

        it = l_Pos->second.dependsOn.erase(it);
      }

      if (l_CascadeDelete) {
        delete_bundle_internal(p_DependentId);
      }
    }

    static void delete_bundle_internal(AssetManager::BundleId p_Id)
    {
      auto l_Pos = g_Bundles.find(p_Id);
      if (l_Pos == g_Bundles.end()) {
        return;
      }

      const AssetManager::Bundle l_Bundle = l_Pos->second;

      for (const AssetManager::BundleFileDesc &i_File :
           l_Bundle.files) {
        if (i_File.deleteWithBundle &&
            Util::FileIO::file_exists_sync(i_File.path.c_str())) {
          Util::FileIO::delete_sync(i_File.path.c_str());
        }
      }

      g_Bundles.erase(p_Id);
      remove_pending_edges(p_Id);

      for (const AssetManager::BundleDependency &i_Dependency :
           l_Bundle.dependsOn) {
        auto i_Pos = g_Bundles.find(i_Dependency.dependsOn);
        if (i_Pos != g_Bundles.end()) {
          i_Pos->second.dependents.erase_first(p_Id);
        }
      }

      for (AssetManager::BundleId i_DependentId :
           l_Bundle.dependents) {
        react_to_dependency_removed(i_DependentId, p_Id,
                                    l_Bundle.handle);
      }

      if (Handle::is_registered_type(l_Bundle.handle.get_type())) {
        RTTI::TypeInfo &l_TypeInfo =
            Handle::get_type_info(l_Bundle.handle.get_type());
        if (l_TypeInfo.is_alive(l_Bundle.handle)) {
          l_TypeInfo.destroy(l_Bundle.handle);
        }
      }
    }

    void AssetManager::_delete_bundle(Util::Handle p_Handle)
    {
      Bundle *l_Bundle = find_bundle_by_handle(p_Handle);
      if (!l_Bundle) {
        return;
      }
      delete_bundle_internal(l_Bundle->id);
    }

    void AssetManager::register_regenerator(const u16 p_TypeId,
                                            const Name p_Name,
                                            const Regenerator p_Fn)
    {
      g_Regenerators[p_TypeId][p_Name] = p_Fn;
    }

    static void
    try_regenerate_file(AssetManager::BundleId p_BundleId,
                        const AssetManager::BundleFileDesc &p_File)
    {
      auto l_BundlePos = g_Bundles.find(p_BundleId);
      if (l_BundlePos == g_Bundles.end()) {
        return;
      }

      auto l_TypePos =
          g_Regenerators.find(l_BundlePos->second.typeId);
      if (l_TypePos == g_Regenerators.end()) {
        AM_LOG_WARN << "Bundle file '" << p_File.path
                    << "' is missing but no regenerator is "
                       "registered for its type."
                    << LOW_LOG_END;
        return;
      }

      auto l_RegenPos = l_TypePos->second.find(p_File.role);

      if (l_RegenPos == l_TypePos->second.end() ||
          !l_RegenPos->second) {
        AM_LOG_WARN << "Bundle file '" << p_File.path
                    << "' is missing but no regenerator is "
                       "registered for its role '"
                    << p_File.role << "'." << LOW_LOG_END;
        return;
      }

      l_RegenPos->second(p_File, l_BundlePos->second.handle);
    }

    static bool handle_bundle_file_removed(const String &p_Path)
    {
      const String l_Path = normalize_asset_path(p_Path);

      AssetRecord *l_Record = find_asset_record_by_path(l_Path);
      if (!l_Record) {
        return false;
      }

      AssetManager::Bundle *l_Bundle =
          find_bundle_by_handle(l_Record->handle);
      if (!l_Bundle) {
        return false;
      }

      const AssetManager::BundleId l_BundleId = l_Bundle->id;

      for (const AssetManager::BundleFileDesc &i_File :
           l_Bundle->files) {
        if (normalize_asset_path(i_File.path) != l_Path) {
          continue;
        }

        // Events are debounced, so by now the file may be back (saved
        // via replace) or the bundle may point to its new location
        if (Util::FileIO::file_exists_sync(i_File.path.c_str())) {
          break;
        }

        if (i_File.onMissing ==
            AssetManager::OnMissingPolicy::DeleteBundle) {
          delete_bundle_internal(l_BundleId);
        } else if (i_File.onMissing ==
                   AssetManager::OnMissingPolicy::Regenerate) {
          try_regenerate_file(l_BundleId, i_File);
        }
        break;
      }

      return true;
    }

    void AssetManager::register_bundle_invalid_handler(
        AssetManager::BundleInvalidHandler p_Handler)
    {
      g_BundleInvalidHandlers.push_back(p_Handler);
    }

    void AssetManager::validate_bundles()
    {
      LOW_PROFILE_CPU_N("Validating asset bundles");

      using namespace AssetManager;

      List<BundleId> l_BundleIds;
      for (const auto &i_Pair : g_Bundles) {
        l_BundleIds.push_back(i_Pair.first);
      }

      // PERF: This is potentially slow, it would be good to list the
      // main directories and do checks in memory or move this onto a
      // worker thread
      for (const BundleId i_BundleId : l_BundleIds) {
        auto l_Pos = g_Bundles.find(i_BundleId);
        if (l_Pos == g_Bundles.end()) {
          continue;
        }

        const Bundle l_Bundle = l_Pos->second;

        bool l_Invalid = !l_Bundle.is_complete();

        if (!l_Invalid) {
          for (const BundleFileDesc &i_FileDesc : l_Bundle.files) {
            if (i_FileDesc.onMissing == OnMissingPolicy::Ignore ||
                FileIO::file_exists_sync(i_FileDesc.path.c_str())) {
              continue;
            }

            if (i_FileDesc.onMissing == OnMissingPolicy::Regenerate) {
              try_regenerate_file(i_BundleId, i_FileDesc);
            } else {
              // Primary file is gone.
              AM_LOG_WARN << "Primary file '" << i_FileDesc.path
                          << "' of a bundle is missing."
                          << LOW_LOG_END;
              l_Invalid = true;
            }
          }
        }

        if (l_Invalid) {
          for (BundleInvalidHandler i_Handler :
               g_BundleInvalidHandlers) {
            i_Handler(l_Bundle);
          }
        }
      }
    }

    void AssetManager::add_bundle_file(
        const AssetManager::BundleId p_BundleId,
        const AssetManager::BundleFileDesc &p_FileDesc)
    {
      auto l_Pos = g_Bundles.find(p_BundleId);

      if (l_Pos == g_Bundles.end()) {
        AM_LOG_ERROR << "Can't add file to nonexistend bundle"
                     << LOW_LOG_END;
        return;
      }

      const String l_NewPath = normalize_asset_path(p_FileDesc.path);

      bool l_Replaced = false;
      for (BundleFileDesc &i_File : l_Pos->second.files) {
        // Same role means the same file moved to a new path
        if (i_File.role == p_FileDesc.role ||
            normalize_asset_path(i_File.path) == l_NewPath) {
          const String l_OldPath = normalize_asset_path(i_File.path);
          if (l_OldPath != l_NewPath) {
            // The file moved, its old path must not resolve anymore
            const AssetRecord *l_Primary =
                find_primary_asset_record(l_Pos->second.handle);
            const bool l_IsPrimaryPath =
                l_Primary && l_Primary->path == l_OldPath;

            if (!l_IsPrimaryPath) {
              for (auto it = g_AssetRecords.begin();
                   it != g_AssetRecords.end(); ++it) {
                if (it->path == l_OldPath) {
                  g_AssetRecords.erase(it);
                  break;
                }
              }
            }
          }

          i_File = p_FileDesc;
          l_Replaced = true;
          break;
        }
      }

      if (!l_Replaced) {
        l_Pos->second.files.push_back(p_FileDesc);
      }

      AssetManager::_register_alias(l_Pos->second.handle,
                                    p_FileDesc.path);

      if (p_FileDesc.onMissing == OnMissingPolicy::DeleteBundle) {
        l_Pos->second.awaitsPrimary = false;
      }
    }

    bool AssetManager::has_bundle(const Handle p_Handle)
    {
      return find_bundle_by_handle(p_Handle) != nullptr;
    }

    void AssetManager::add_bundle_file_by_handle(
        const Handle p_Handle,
        const AssetManager::BundleFileDesc &p_FileDesc)
    {
      using namespace AssetManager;

      const Bundle *l_Bundle = find_bundle_by_handle(p_Handle);

      if (!l_Bundle) {
        AM_LOG_ERROR
            << "Can't add file to nonexistend bundle (by handle)"
            << LOW_LOG_END;
        return;
      }

      add_bundle_file(l_Bundle->id, p_FileDesc);
    }

    bool AssetManager::find_bundle_file_by_path(
        const String &p_Path,
        AssetManager::PathSearchResult &p_Result)
    {
      using namespace AssetManager;
      Handle l_Handle = _find_by_path(p_Path);
      const Bundle *l_Bundle = find_bundle_by_handle(l_Handle);

      if (!l_Bundle) {
        return false;
      }

      p_Result.bundle_id = l_Bundle->id;

      for (const BundleFileDesc &i_File : l_Bundle->files) {
        if (i_File.path == p_Path) {
          p_Result.role = i_File.role;
          return true;
        }
      }

      return false;
    }

    bool AssetManager::find_bundle_by_id(
        const AssetManager::BundleId p_BundleId,
        AssetManager::Bundle &p_Bundle)
    {
      auto l_Pos = g_Bundles.find(p_BundleId);
      if (l_Pos == g_Bundles.end()) {
        return false;
      }

      p_Bundle = l_Pos->second;

      return true;
    }

    AssetManager::BundleId
    AssetManager::find_bundleid_by_handle(Handle p_Handle)
    {
      const AssetManager::Bundle *l_Bundle =
          find_bundle_by_handle(p_Handle);

      if (!l_Bundle) {
        return 0;
      }
      return l_Bundle->id;
    }

    bool AssetManager::find_filepath(Handle p_Handle,
                                     const Name p_Role,
                                     StringBuilder &p_Builder)
    {
      const AssetManager::Bundle *l_Bundle =
          find_bundle_by_handle(p_Handle);

      if (!l_Bundle) {
        return false;
      }

      for (const AssetManager::BundleFileDesc &i_File :
           l_Bundle->files) {
        if (i_File.role == p_Role) {
          p_Builder.append(i_File.path);
          return true;
        }
      }
      return false;
    }

    bool AssetManager::is_registered_asset_type(
        const TypeIdentifier p_TypeIdentifier)
    {
      return is_registered_asset_type(
          Handle::type_id(p_TypeIdentifier));
    }

    bool AssetManager::is_registered_asset_type(const u16 p_TypeId)
    {
      AssetManager::AssetType p_AssetType;
      return find_asset_type(p_TypeId, p_AssetType);
    }

    bool AssetManager::supports_saving(Handle p_Handle)
    {
      AssetManager::AssetType l_AssetType;
      if (!find_asset_type(p_Handle.get_type(), l_AssetType)) {
        return false;
      }

      return l_AssetType.supportsSaving;
    }

  } // namespace Util
} // namespace Low
