#pragma once

#include "LowUtilApi.h"
#include "LowUtilFileSystem.h"

#include "LowUtilHandle.h"

namespace Low {
  namespace Util {

    namespace AssetManager {

      enum class LoadPriority
      {
        Low,
        Medium,
        High
      };

      enum class FileEventType
      {
        Added,
        Modified,
        Removed
      };

      typedef u64 BundleId;

      struct NameCreationResult
      {
        Handle handle;
        String path;
      };

      typedef Low::Util::Handle (*PathCreator)(
          const Low::Util::Name, const Low::Util::String &p_Path);
      typedef NameCreationResult (*NameCreator)(
          const Low::Util::Name);
      typedef BundleId (*BundleCreator)(
          Low::Util::Handle, const Low::Util::String &p_Path);
      typedef Low::Util::Handle (*Initializer)(
          const Low::Util::String &);
      typedef Low::Util::String (*Importer)(
          const Low::Util::String &);

      typedef void (*Loader)(Low::Util::Handle);
      typedef void (*Saver)(Low::Util::Handle);
      typedef bool (*SimpleCheck)(Low::Util::Handle);
      typedef void (*SimpleCall)(Low::Util::Handle);
      typedef void (*RuntimeFileEventHandler)(
          Low::Util::Handle, const Low::Util::String &,
          const FileEventType);

      struct ImportDirectory
      {
        String path;
        bool autoscan;
        bool recursive;
      };

      struct Directory
      {
        String path;
        bool recursive;
      };

      struct StoreSettings
      {
        Util::Name pathPropertyName;
      };

      struct AssetImporter
      {
        Name name;
        u16 typeId = 0u;
        Importer importer = nullptr;
        List<ImportDirectory> importDirectories;
        List<String> rawSuffixes;
        bool importOnStartup = false;
      };

      struct AssetType
      {
        Name name;
        u16 typeId;
        Initializer initializer = nullptr;
        PathCreator pathCreator = nullptr;
        NameCreator nameCreator = nullptr;
        BundleCreator bundleCreator = nullptr;
        List<Directory> initializeDirectories;
        bool autoInitialize;
        bool initializeOnStartup;
        bool creatable;
        List<String> assetSuffixes;
        Loader loader = nullptr;
        Saver saver = nullptr;
        bool supportsLoading;
        bool supportsSaving;
        SimpleCheck isLoadable;
        StoreSettings storeSettings;
        SimpleCall postRegister;
        RuntimeFileEventHandler fileEvent;
      };

      struct AssetTypeBuilder
      {
      private:
        AssetType m_Registrator;

      public:
        AssetTypeBuilder(const Name p_Name,
                         const TypeIdentifier p_TypeIdentifier)
        {
          m_Registrator.name = p_Name;
          m_Registrator.supportsLoading = true;
          m_Registrator.supportsSaving = true;
          m_Registrator.typeId = Handle::type_id(p_TypeIdentifier);
          m_Registrator.loader = nullptr;
          m_Registrator.creatable = false;
          m_Registrator.autoInitialize = false;
          m_Registrator.initializeOnStartup = false;
          m_Registrator.postRegister = nullptr;
          m_Registrator.fileEvent = nullptr;
          m_Registrator.bundleCreator = nullptr;
        }

        AssetTypeBuilder &initializer(const Initializer p_Initializer)
        {
          m_Registrator.initializer = p_Initializer;
          return *this;
        }

        AssetTypeBuilder &creator(const PathCreator p_Creator)
        {
          m_Registrator.pathCreator = p_Creator;
          return *this;
        }

        AssetTypeBuilder &creator(const NameCreator p_Creator)
        {
          m_Registrator.nameCreator = p_Creator;
          return *this;
        }

        AssetTypeBuilder &
        bundle_creator(const BundleCreator p_Creator)
        {
          m_Registrator.bundleCreator = p_Creator;
          return *this;
        }

        AssetTypeBuilder &post_register(const SimpleCall p_Call)
        {
          m_Registrator.postRegister = p_Call;
          return *this;
        }

        AssetTypeBuilder &
        file_event(const RuntimeFileEventHandler p_Call)
        {
          m_Registrator.fileEvent = p_Call;
          return *this;
        }

        AssetTypeBuilder &saver(const Saver p_Saver)
        {
          m_Registrator.saver = p_Saver;
          return *this;
        }

        AssetTypeBuilder &loader(const Loader p_Loader)
        {
          m_Registrator.loader = p_Loader;
          return *this;
        }

        AssetTypeBuilder &is_loadable(const SimpleCheck p_Check)
        {
          m_Registrator.isLoadable = p_Check;
          return *this;
        }

        AssetTypeBuilder &creatable(const bool p_Value = true)
        {
          m_Registrator.creatable = p_Value;
          return *this;
        }

        AssetTypeBuilder &auto_initialize(const bool p_Value)
        {
          m_Registrator.autoInitialize = p_Value;
          return *this;
        }

        AssetTypeBuilder &supports_loading(const bool p_Value)
        {
          m_Registrator.supportsLoading = p_Value;
          return *this;
        }

        AssetTypeBuilder &supports_saving(const bool p_Value)
        {
          m_Registrator.supportsSaving = p_Value;
          return *this;
        }

        AssetTypeBuilder &no_saving()
        {
          return supports_saving(false);
        }

        AssetTypeBuilder &
        load_path_property_name(const Name p_Propertyname)
        {
          m_Registrator.storeSettings.pathPropertyName =
              p_Propertyname;
          return *this;
        }

        AssetTypeBuilder &initialize_on_startup(const bool p_Value)
        {
          m_Registrator.initializeOnStartup = p_Value;
          return *this;
        }

        AssetTypeBuilder &
        add_initialize_directory(const String p_Path,
                                 const bool p_Recursive = false)
        {
          m_Registrator.initializeDirectories.push_back(
              {p_Path, p_Recursive});

          return *this;
        }

        AssetTypeBuilder &add_asset_suffix(const String p_Suffix)
        {
          m_Registrator.assetSuffixes.push_back(p_Suffix);

          return *this;
        }

        const AssetType &build() const
        {
          return m_Registrator;
        }
      };

      struct AssetImporterBuilder
      {
      private:
        AssetImporter m_Registrator;

      public:
        AssetImporterBuilder(const Name p_Name,
                             const TypeIdentifier p_TypeIdentifier)
        {
          m_Registrator.name = p_Name;
          m_Registrator.typeId = Handle::type_id(p_TypeIdentifier);
        }

        AssetImporterBuilder(const Name p_Name, const u16 p_TypeId)
        {
          m_Registrator.name = p_Name;
          m_Registrator.typeId = p_TypeId;
        }

        AssetImporterBuilder &importer(const Importer p_Importer)
        {
          m_Registrator.importer = p_Importer;
          return *this;
        }

        AssetImporterBuilder &import_on_startup(const bool p_Value)
        {
          m_Registrator.importOnStartup = p_Value;
          return *this;
        }

        AssetImporterBuilder &
        add_import_directory(const String p_Path,
                             const bool p_Recursive = false,
                             const bool p_Autoscan = true)
        {
          m_Registrator.importDirectories.push_back(
              {p_Path, p_Autoscan, p_Recursive});
          return *this;
        }

        AssetImporterBuilder &add_raw_suffix(const String p_Suffix)
        {
          m_Registrator.rawSuffixes.push_back(p_Suffix);
          return *this;
        }

        const AssetImporter &build() const
        {
          return m_Registrator;
        }
      };

      void LOW_EXPORT
      register_asset_type(const AssetType &p_Registrator);
      void LOW_EXPORT
      register_asset_importer(const AssetImporter &p_Registrator);

      void initialize();
      void tick(const float p_Delta);
      void cleanup();

      void LOW_EXPORT _load(Util::Handle p_Handle,
                            const LoadPriority p_Priority);
      void LOW_EXPORT _load_sync(Util::Handle p_Handle);

      void LOW_EXPORT _save(Util::Handle p_Handle);

      Util::Handle LOW_EXPORT _create(const u16 p_TypeId,
                                      const Name p_Name,
                                      const String p_Path);
      Util::Handle LOW_EXPORT _create(const u16 p_TypeId,
                                      const Name p_Name);

      template <typename T> void load_sync(T p_Handle)
      {
        _load_sync(p_Handle.get_id());
      }

      template <typename T>
      void load(T p_Handle,
                const LoadPriority p_Priority = LoadPriority::Medium)
      {
        _load(p_Handle.get_id(), p_Priority);
      }

      template <typename T> void save(T p_Handle)
      {
        _save(p_Handle.get_id());
      }

      template <typename T>
      T create(const Low::Util::Name p_Name,
               const Low::Util::String p_Path)
      {
        return _create(T::type_id(), p_Name, p_Path).get_id();
      }

      template <typename T> T create(const Low::Util::Name p_Name)
      {
        return _create(T::type_id(), p_Name).get_id();
      }

      Handle LOW_EXPORT _find_by_path(const String p_Path);
      template <typename T> T find_by_path(const String p_Path)
      {
        return _find_by_path(p_Path).get_id();
      }

      bool LOW_EXPORT _find_importer(const u16 p_TypeId,
                                     AssetImporter &p_OutRegistrator);

      void LOW_EXPORT _register(Util::Handle p_Handle,
                                Util::String p_Path,
                                Util::Name p_Name,
                                const u64 p_UniqueId);
      void LOW_EXPORT _register(Util::Handle p_Handle,
                                Util::String p_Path);
      void LOW_EXPORT _register_alias(Util::Handle p_Handle,
                                      Util::String p_Path);

      template <typename T>
      void register_asset(T p_Handle, const Util::String p_Path)
      {
        _register(p_Handle.get_id(), p_Path);
      }

      template <typename T>
      void register_alias(T p_Handle, const Util::String p_Path)
      {
        _register_alias(p_Handle.get_id(), p_Path);
      }

      enum class OnMissingPolicy
      {
        Ignore,
        DeleteBundle,
        Regenerate
      };

      enum class DependencyKind
      {
        Hard,
        Soft
      };

      struct BundleFileDesc
      {
        String path;
        Name role;
        OnMissingPolicy onMissing = OnMissingPolicy::Ignore;
        bool deleteWithBundle = true;
      };

      typedef Function<void(Handle, Handle)> DependencyCallback;
      typedef Function<bool(const BundleFileDesc &, Handle)>
          Regenerator;

      struct BundleDependency
      {
        BundleId dependsOn = 0ull;
        DependencyKind kind = DependencyKind::Hard;
        DependencyCallback callback;
      };

      struct Bundle
      {
        BundleId id = 0ull;
        u16 typeId = 0u;
        Handle handle;
        bool awaitsPrimary = false;
        List<BundleFileDesc> files;
        List<BundleDependency> dependsOn;
        List<BundleId> dependents;

        bool is_complete() const
        {
          return !awaitsPrimary;
        }
      };

      typedef void (*BundleInvalidHandler)(const Bundle);

      struct BundleBuilder
      {
      private:
        Bundle m_Bundle;

      public:
        BundleBuilder(const Util::Handle p_Handle)
        {
          m_Bundle.handle = p_Handle;
          m_Bundle.typeId = p_Handle.get_type();
        }

        BundleBuilder &file(const String p_Path, const Name p_Role,
                            const OnMissingPolicy p_OnMissing =
                                OnMissingPolicy::Ignore,
                            const bool p_DeleteWithBundle = true)
        {
          BundleFileDesc l_File;
          l_File.path = p_Path;
          l_File.role = p_Role;
          l_File.onMissing = p_OnMissing;
          l_File.deleteWithBundle = p_DeleteWithBundle;
          m_Bundle.files.push_back(l_File);
          return *this;
        }

        BundleBuilder &awaits_primary(const bool p_Awaits = true)
        {
          m_Bundle.awaitsPrimary = p_Awaits;

          return *this;
        }

        const Bundle &build() const
        {
          return m_Bundle;
        }
      };

      bool LOW_EXPORT supports_saving(Util::Handle p_Handle);

      BundleId LOW_EXPORT register_bundle(const Bundle &p_Bundle);

      void LOW_EXPORT _hard_dependency(Util::Handle p_Bundle,
                                       Util::Handle p_DependsOn);
      void LOW_EXPORT _soft_dependency(
          Util::Handle p_Bundle, Util::Handle p_DependsOn,
          const DependencyCallback p_Callback);
      void LOW_EXPORT
      _owns(Util::Handle p_Owner, Util::Handle p_Owned,
            const DependencyCallback p_Override = nullptr);
      void LOW_EXPORT
      _owns_by_id(const u64 p_OwnerUniqueId, Util::Handle p_Owned,
                  const DependencyCallback p_Override = nullptr);
      void LOW_EXPORT _delete_bundle(Util::Handle p_Handle);

      template <typename T1, typename T2>
      void hard_dependency(T1 p_Bundle, T2 p_DependsOn)
      {
        _hard_dependency(p_Bundle.get_id(), p_DependsOn.get_id());
      }

      template <typename T1, typename T2>
      void soft_dependency(T1 p_Bundle, T2 p_DependsOn,
                           const DependencyCallback p_Callback)
      {
        _soft_dependency(p_Bundle.get_id(), p_DependsOn.get_id(),
                         p_Callback);
      }

      template <typename T1, typename T2>
      void owns(T1 p_Owner, T2 p_Owned,
                const DependencyCallback p_Override = nullptr)
      {
        _owns(p_Owner.get_id(), p_Owned.get_id(), p_Override);
      }

      // For when the owner is only known by its unique id and may not
      // be loaded yet
      template <typename T>
      void owns_by_id(const u64 p_OwnerUniqueId, T p_Owned,
                      const DependencyCallback p_Override = nullptr)
      {
        _owns_by_id(p_OwnerUniqueId, p_Owned.get_id(), p_Override);
      }

      template <typename T> void delete_bundle(T p_Handle)
      {
        _delete_bundle(p_Handle.get_id());
      }

      void LOW_EXPORT register_regenerator(const u16 p_TypeId,
                                           const Name p_Role,
                                           const Regenerator p_Fn);

      void LOW_EXPORT register_owned_lost_handler(
          const u16 p_OwnerTypeId, const DependencyCallback p_Fn);

      typedef Function<void(const List<FileSystem::Watcher::Event> &)>
          FileEventSubscriber;

      typedef Function<void(const FileSystem::Watcher::Event &)>
          FileHandleSubsriber;
      void LOW_EXPORT
      subscribe_file_events(const FileEventSubscriber p_Fn);
      void LOW_EXPORT
      subscribe_file_handler(const FileHandleSubsriber p_Fn);

      void LOW_EXPORT
      register_bundle_invalid_handler(BundleInvalidHandler p_Handler);
      void LOW_EXPORT validate_bundles();

      void LOW_EXPORT
      add_bundle_file(const BundleId p_BundleId,
                      const BundleFileDesc &p_FileDesc);
      void LOW_EXPORT add_bundle_file_by_handle(
          const Handle p_Handle, const BundleFileDesc &p_FileDesc);
      bool LOW_EXPORT has_bundle(const Handle p_Handle);

      struct PathSearchResult
      {
        BundleId bundle_id;
        Name role;
      };

      bool LOW_EXPORT find_bundle_file_by_path(
          const String &p_Path, PathSearchResult &p_Result);

      [[nodiscard]] bool LOW_EXPORT
      find_bundle_by_id(const BundleId p_BundleId, Bundle &p_Bundle);

      [[nodiscard]] BundleId LOW_EXPORT
      find_bundleid_by_handle(Handle p_Handle);

      [[nodiscard]] bool LOW_EXPORT
      find_filepath(Handle p_Handle, const Name p_Role,
                    StringBuilder &p_Builder);

      [[nodiscard]] bool LOW_EXPORT
      is_registered_asset_type(const TypeIdentifier p_TypeIdentifier);

      [[nodiscard]] bool LOW_EXPORT
      is_registered_asset_type(const u16 p_TypId);

    } // namespace AssetManager

  } // namespace Util
} // namespace Low
