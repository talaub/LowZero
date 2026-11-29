#pragma once

#include "LowCoreApi.h"

#include "LowCoreScriptModule.h"
#include "LowCoreScriptClassInstance.h"
#include "LowCoreScriptAsset.h"
#include "LowCoreScriptClass.h"
#include "LowCoreDelegateSignature.h"
#include "LowMath.h"
#include "LowUtilContainers.h"
#include "LowUtilHandle.h"
#include "LowUtilVariant.h"

#include <utility>
#include <string>
#include <type_traits>

class asIScriptEngine;
class CScriptBuilder;
class asITypeInfo;
class asIScriptFunction;
class asIScriptContext;

namespace Low {
  namespace Core {
    namespace Scripting {
      enum class EventType
      {
        Error,
        Info,
        Warn
      };

      struct EventMessage
      {
        EventType type;
        int col;
        int row;
        Util::String msg;
        ScriptAsset script;
      };

      enum class TypeKind
      {
        Void,
        Bool,
        Int32,
        UInt32,
        UInt64,
        Float,
        String,
        Name,

        Handle,
        Enum,
        Struct
      };
      enum class TypeContainer
      {
        None,
        List,
      };

      enum class ParameterDirection
      {
        None,
        In,
        Out,
        InOut,
        Value,
      };

      struct TypeInfo
      {
        TypeKind kind = TypeKind::Void;

        Util::String as_type = "";
        Util::TypeIdentifier referenced_type;

        u8 pointer_level = 0;
        bool constant = false;

        bool reference = false;
        ParameterDirection direction = ParameterDirection::None;

        TypeContainer container = TypeContainer::None;
      };

      struct FunctionParameterInfo
      {
        Util::Name name;
        TypeInfo type;
      };

      struct VisualScriptFunctionInfo
      {
        bool exposed = false;
        Util::String title = "";
        Util::Name category;
        Math::ColorRGB color;
        Util::Name icon_name;
      };

      struct VisualScriptTypeInfo
      {
        bool exposed = false;
        Util::String title = "";
        Util::Name category;
        Math::ColorRGB color;
        Util::Name icon_name;
      };

      struct FunctionInfo
      {
        Util::Name name;
        Util::Name bind_name;
        Util::String bind_namespace = "";

        TypeInfo return_type;
        Util::List<FunctionParameterInfo> parameters;

        bool is_property;

        void *ptr;

        VisualScriptFunctionInfo visual_script_info;
      };

      struct EnumInfo
      {
        Util::Name bind_name;
        Util::String bind_namespace = "";
        Util::TypeIdentifier identifier;
        void *entry_name_ptr;
        void *entry_value_ptr;

        VisualScriptTypeInfo visual_script_info;
      };

      void LOW_CORE_API initialize();

      void LOW_CORE_API initialize_as();
      void LOW_CORE_API cleanup_as();
      void LOW_CORE_API test_as();

      void LOW_CORE_API tick_as(const float p_Delta);

      void LOW_CORE_API build_module(Module p_Module);
      bool LOW_CORE_API fill_member_fields(ClassInstance p_Instance);

      struct ClassInterfaceDefinition
      {
        Util::Name interface_name = (u32)0;
        Util::Function<void(asIScriptEngine *)> register_types =
            nullptr;
        Util::Function<void(ScriptClass p_Class, asITypeInfo *p_Type)>
            class_handler = nullptr;
      };

      void register_class_interface_definition(
          const ClassInterfaceDefinition &p_Definition);

      struct FunctionDef
      {
        Module module;
        Util::String declaration;
      };

      bool LOW_CORE_API call_function_dynamic(
          Module p_Module, const Util::String &p_Declaration,
          const Util::List<Util::Variant> &p_Args = {});

      bool LOW_CORE_API call_function_internal(
          Module p_Module, const char *p_Declaration,
          const void *const *p_Args, const char *const *p_TypeKeys,
          uint32_t p_ArgCount);

      enum class ScriptReturnKind
      {
        Trivial,
        UtilString,
        StdString
      };

      bool LOW_CORE_API call_function_get_return_internal(
          Module p_Module, const char *p_Declaration,
          void *p_ReturnValue, size_t p_ReturnSize,
          ScriptReturnKind p_ReturnKind, const char *p_ReturnTypeKey,
          const void *const *p_Args, const char *const *p_TypeKeys,
          uint32_t p_ArgCount);

      template <typename... TArgs>
      bool call_function(Module p_Module, const char *p_Declaration,
                         TArgs &&...p_Args)
      {
        const void *l_Args[] = {(const void *)&p_Args..., nullptr};
        const char *l_TypeKeys[] = {
            Detail::ScriptArgTraits<std::remove_cv_t<
                std::remove_reference_t<TArgs>>>::key()...,
            nullptr};

        return call_function_internal(p_Module, p_Declaration, l_Args,
                                      l_TypeKeys, sizeof...(TArgs));
      }

      template <typename... TArgs>
      bool call_function(const FunctionDef &p_Function,
                         TArgs &&...p_Args)
      {
        return call_function(p_Function.module,
                             p_Function.declaration.c_str(),
                             std::forward<TArgs>(p_Args)...);
      }

      template <typename TReturn, typename... TArgs>
      bool call_function_get_return(Module p_Module,
                                    const char *p_Declaration,
                                    TReturn *p_ReturnValue,
                                    TArgs &&...p_Args)
      {
        using ReturnType = std::remove_cv_t<TReturn>;
        static_assert(!std::is_const_v<TReturn>,
                      "The return destination must be writable");
        static_assert(std::is_trivially_copyable_v<ReturnType> ||
                          std::is_same_v<ReturnType, Util::String> ||
                          std::is_same_v<ReturnType, std::string>,
                      "Unsupported script return type");

        if (!p_ReturnValue) {
          return false;
        }

        constexpr ScriptReturnKind l_ReturnKind =
            std::is_same_v<ReturnType, Util::String>
                ? ScriptReturnKind::UtilString
                : (std::is_same_v<ReturnType, std::string>
                       ? ScriptReturnKind::StdString
                       : ScriptReturnKind::Trivial);
        const void *l_Args[] = {(const void *)&p_Args..., nullptr};
        const char *l_TypeKeys[] = {
            Detail::ScriptArgTraits<std::remove_cv_t<
                std::remove_reference_t<TArgs>>>::key()...,
            nullptr};

        return call_function_get_return_internal(
            p_Module, p_Declaration, p_ReturnValue,
            sizeof(ReturnType), l_ReturnKind,
            Detail::ScriptArgTraits<ReturnType>::key(), l_Args,
            l_TypeKeys, sizeof...(TArgs));
      }

      template <typename TReturn, typename... TArgs>
      bool call_function_get_return(const FunctionDef &p_Function,
                                    TReturn *p_ReturnValue,
                                    TArgs &&...p_Args)
      {
        return call_function_get_return(
            p_Function.module, p_Function.declaration.c_str(),
            p_ReturnValue, std::forward<TArgs>(p_Args)...);
      }

      struct StructInfo
      {
        Util::Name bind_name;
        Util::String bind_namespace = "";
        Util::TypeIdentifier identifier;
        void *default_constructor;
        void *copy_constructor;
        void *destructor;
        void *assign;

        VisualScriptTypeInfo visual_script_info;
      };

      struct HandleTypeInfo
      {
        Util::Name bind_name;
        Util::String bind_namespace = "";
        Util::TypeIdentifier identifier;
      };

      void LOW_CORE_API
      register_function(const FunctionInfo &p_FunctionInfo);
      void LOW_CORE_API
      register_handle_type(const HandleTypeInfo &p_HandleTypeInfo);
      void LOW_CORE_API register_enum(const EnumInfo &p_EnumInfo);
      void LOW_CORE_API
      register_struct(const StructInfo &p_StructInfo);
      LOW_CORE_API asIScriptEngine *get_engine();

      LOW_CORE_API
      const FunctionInfo &find_registered_global_function_checked(
          const Util::String &p_Namespace, const Util::Name p_Name);
      LOW_CORE_API
      const FunctionInfo &find_registered_global_function_checked(
          const Util::String &p_Name);
      LOW_CORE_API
      const Util::List<FunctionInfo> &
      get_registered_global_functions();

      LOW_CORE_API
      const Util::List<StructInfo> &get_registered_structs();
      LOW_CORE_API
      const StructInfo &find_registered_struct_checked(
          Util::TypeIdentifier p_Identifier);

      LOW_CORE_API
      const Util::List<HandleTypeInfo> &get_registered_handle_types();
      LOW_CORE_API
      bool
      find_registered_handle_type(const Util::String &p_Namespace,
                                  const Util::String &p_Name,
                                  Util::TypeIdentifier &p_Identifier);

      LOW_CORE_API
      DelegateType delegate_type_from_type_id(const int p_TypeId);

      LOW_CORE_API
      DelegateSignature
      delegate_signature_from_function(asIScriptFunction *p_Function);

      LOW_CORE_API
      bool get_function_signature(Module p_Module,
                                  const Util::String &p_Declaration,
                                  DelegateSignature &p_Signature);

      LOW_CORE_API
      bool set_variant_arg(asIScriptContext *p_Context, u32 p_Index,
                           const Util::Variant &p_Variant);

      LOW_CORE_API
      const Util::List<EnumInfo> &get_registered_enums();
      LOW_CORE_API
      const EnumInfo &
      find_registered_enum_checked(Util::TypeIdentifier p_Identifier);

      void LOW_CORE_API
      register_scripting_callback(Util::Function<void()> p_Callback);
    } // namespace Scripting
  }   // namespace Core
} // namespace Low
