#pragma once

#include "LowEditorApi.h"

#include "LowRendererEditorImage.h"

#include "LowUtilName.h"
#include "LowUtilHandle.h"
#include "LowUtilContainers.h"
#include "LowUtilAssetManager.h"
#include "LowUtilString.h"

#include "LowEditorAssets.h"

namespace Low {
  namespace Editor {
    struct PropertyMetadataBase
    {
      Util::Name name;
      bool editor;
      Util::RTTI::PropertyInfoBase propInfoBase;
      bool multiline;
      bool enumType;
      bool scriptingExpose;
      bool hideFlode;
      bool hideSetterFlode;
      bool hideGetterFlode;

      Util::String friendlyName;

      Util::String getterName;
      Util::String setterName;
    };
    struct PropertyMetadata : public PropertyMetadataBase
    {
      Util::RTTI::PropertyInfo propInfo;
    };

    struct VirtualPropertyMetadata : public PropertyMetadataBase
    {
      Util::RTTI::VirtualPropertyInfo virtPropInfo;
    };

    struct ParameterMetadata
    {
      Util::Name name;
      Util::RTTI::ParameterInfo paramInfo;
      Util::String friendlyName;
    };

    struct FunctionMetadata
    {
      Util::Name name;
      Util::RTTI::FunctionInfo functionInfo;
      bool hideFlode;
      bool scriptingExpose;
      bool hasReturnValue;
      bool isStatic;

      Util::String friendlyName;

      Util::List<ParameterMetadata> parameters;
    };

    struct TypeEditorMetadata
    {
      bool manager;
      bool saveable;
      bool hasIcon;
      bool no_asset_delete = false;
      Util::Name iconName;
      Util::String icon;
      Util::String managerWidgetPath;
    };

    struct AssetBlockMetadata
    {
      bool split = false;
      Util::String suffix = "";
      Util::String path = "";
    };

    struct LOW_EDITOR_API TypeMetadata
    {
      TypeMetadata(const Util::TypeIdentifier p_Identifier)
          : identifier(p_Identifier)
      {
      }
      Util::Name name;
      Util::String module;
      Util::List<Util::String> namespaces;
      Util::String namespaceString;
      Util::String fullTypeString;
      Util::String scriptingName;
      Util::String scriptingNamespace;
      Util::String fullScriptingTypeString;
      uint16_t typeId;
      Util::RTTI::TypeInfo typeInfo;
      Util::List<PropertyMetadata> properties;
      Util::List<VirtualPropertyMetadata> virtualProperties;
      TypeEditorMetadata editor;
      bool scriptingExpose;
      Util::List<FunctionMetadata> functions;
      bool hasTypeInfo;
      bool hasUniqueId;
      bool isAsset;
      AssetBlockMetadata asset;

      u64 get_unique_id(Util::Handle p_Handle);

      Util::TypeIdentifier identifier;

      Util::String friendlyName;

      PropertyMetadata find_property_by_name(Util::Name p_Name) const;
      PropertyMetadataBase
      find_property_base_by_name(Util::Name p_Name) const;
    };

    struct EnumEntryMetadata
    {
      Util::Name name;
    };

    struct EnumMetadata
    {
      Util::Name name;
      Util::List<Util::String> namespaces;
      Util::String namespaceString;
      Util::String fullTypeString;
      Util::String module;
      Util::List<EnumEntryMetadata> options;
      u16 enumId;
    };

    struct LOW_EDITOR_API AssetTypeMetadata
    {
      AssetTypeMetadata(const Util::Identifier p_Identifier)
          : identifier(p_Identifier)
      {
      }

      const Util::Identifier get_identifier() const
      {
        return identifier;
      }

      virtual Renderer::EditorImage get_editor_image_for_asset_file(
          const AssetFileId p_FileId) const;
      virtual Renderer::EditorImage
      get_editor_image_for_handle(Util::Handle p_Handle) const;
      virtual Math::Color get_color() const;
      virtual Util::String get_display_name() const;

      virtual bool open_asset_file(const AssetFileId p_FileId) const;
      virtual bool open_handle(Util::Handle p_Handle) const;

      virtual bool
      matches(const Util::FilePathDescriptor &p_FilePathDescriptor,
              const Util::AssetManager::BundleId p_BundleId,
              const Util::Name p_BundleFileRole) const = 0;

      virtual bool belongs_to(const u16 p_TypeId) const;

      virtual bool provides_editor_image() const;

    protected:
      const Util::Identifier identifier;

      Util::Handle
      find_handle_for_asset_file_id(const AssetFileId p_FileId) const;
    };

    LOW_EDITOR_API void
    register_asset_metadata(const AssetTypeMetadata *p_Metadata);

    const AssetTypeMetadata *
    find_asset_type(const Util::Identifier p_Identifier);

    LOW_EDITOR_API Util::Identifier find_matching_asset_type(
        const Util::FilePathDescriptor &p_FilePathDescriptor,
        const Util::AssetManager::BundleId p_BundleId,
        const Util::Name p_BundleFileRole);

    LOW_EDITOR_API Util::Identifier
    find_asset_type_for_typeid(const u16 p_TypeId);

    Renderer::EditorImage LOW_EDITOR_API
    get_editor_image_for_handle(Util::Handle p_Handle);
  } // namespace Editor
} // namespace Low
