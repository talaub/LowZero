#pragma once

#include "LowEditorApi.h"

#include "LowUtilName.h"
#include "LowUtilHandle.h"
#include "LowUtilContainers.h"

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
      Util::Name iconName;
      Util::String icon;
      Util::String managerWidgetPath;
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
  } // namespace Editor
} // namespace Low
