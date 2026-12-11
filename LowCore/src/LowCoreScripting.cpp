#include "LowCoreScripting.h"
#include "LowCoreScriptFunction.h"

void register_lowcore_scripting();

#include "LowCoreEventManager.h"
#include "LowCoreEntity.h"
#include "LowCoreGameplaySystem.h"
#include "LowCoreScriptAsset.h"
#include "LowCoreScriptModule.h"
#include "LowCoreScriptClass.h"
#include "LowCoreUiController.h"
#include "LowCoreUiElement.h"
#include "LowUtilAssert.h"
#include "LowUtilFileIO.h"
#include "LowUtilHandle.h"
#include "LowUtilLogger.h"
#include "LowUtilSerialization.h"
#include "LowUtilString.h"
#include "LowCoreScriptingSerializer.h"
#include "LowCoreScriptingClasses.h"

#include <angelscript.h>
#include <imgui.h>
#include <scriptbuilder/scriptbuilder.h>

#include <cctype>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <string>

namespace Low {
  namespace Core {
    void expose_types(asIScriptEngine *p_Engine);
    void register_types(asIScriptEngine *p_Engine);
    namespace Scripting {
      Util::List<ClassInterfaceDefinition>
          g_ClassInterfaceDefinitions;

      void register_class_interface_definition(
          const ClassInterfaceDefinition &p_Definition)
      {
        g_ClassInterfaceDefinitions.push_back(p_Definition);
      }

      using FunctionPtr = void (*)(int);

      static asIScriptEngine *g_Engine = nullptr;
      static asIScriptContext *g_TickContext = nullptr;

      Util::List<FunctionInfo> g_RegisteredFunctions;
      Util::List<StructInfo> g_RegisteredStructs;
      Util::List<EnumInfo> g_RegisteredEnums;
      Util::List<HandleTypeInfo> g_RegisteredHandleTypes;

      Util::List<Util::Function<void()>> g_ScriptingCallbacks;

      static bool g_Initialized = false;

      asIScriptEngine *get_engine()
      {
        return g_Engine;
      }

      void expose(asIScriptEngine *p_Engine);
      void expose_late(asIScriptEngine *p_Engine);
      void register_interfaces(asIScriptEngine *p_Engine);

      void produce_as_function_signature(
          Util::StringBuilder &p_Builder,
          const FunctionInfo &p_FunctionInfo);

      static bool load_script_to_file(const char *p_Path,
                                      Util::String &p_Source)
      {
        LOW_ASSERT_ERROR_RETURN_FALSE(
            Util::FileIO::file_exists_sync(p_Path),
            "Script file does not exist");

        Low::Util::FileIO::File l_File = Low::Util::FileIO::open(
            p_Path, Low::Util::FileIO::FileMode::READ_BYTES);

        const u32 l_Size = Low::Util::FileIO::size_sync(l_File);
        LOW_ASSERT_ERROR_RETURN_FALSE(l_Size > 0,
                                      "Script file is empty");

        p_Source.resize(l_Size);
        Low::Util::FileIO::read_sync(l_File, p_Source.data());

        Low::Util::FileIO::close(l_File);

        return true;
      }

      static bool has_metadata(CScriptBuilder &p_Builder,
                               asIScriptFunction *p_Function,
                               const char *p_Metadata)
      {
        auto l_Metadata = p_Builder.GetMetadataForFunc(p_Function);

        for (const auto &i_Metadata : l_Metadata) {
          if (i_Metadata == p_Metadata) {
            return true;
          }
        }

        return false;
      }

      static Util::String
      trim_metadata_value(const Util::String &p_Value)
      {
        size_t l_Begin = 0;
        size_t l_End = p_Value.size();

        while (l_Begin < l_End &&
               std::isspace(
                   static_cast<unsigned char>(p_Value[l_Begin]))) {
          ++l_Begin;
        }
        while (l_End > l_Begin &&
               std::isspace(
                   static_cast<unsigned char>(p_Value[l_End - 1]))) {
          --l_End;
        }

        return p_Value.substr(l_Begin, l_End - l_Begin);
      }

      static Util::Serial::Node
      parse_metadata(const Util::String &p_Metadata)
      {
        struct Parser
        {
          const Util::String &input;
          size_t position = 0;

          void skip_whitespace()
          {
            while (position < input.size() &&
                   std::isspace(
                       static_cast<unsigned char>(input[position]))) {
              ++position;
            }
          }

          [[noreturn]] void fail(const char *p_Message) const
          {
            throw std::invalid_argument(
                std::string("Invalid scripting metadata at byte ") +
                std::to_string(position) + ": " + p_Message);
          }

          Util::String parse_string()
          {
            const char l_Quote = input[position++];
            Util::String l_Value;
            while (position < input.size()) {
              char l_Char = input[position++];
              if (l_Char == l_Quote) {
                return l_Value;
              }
              if (l_Char == '\\') {
                if (position == input.size()) {
                  fail("Unterminated escape sequence");
                }
                l_Char = input[position++];
                switch (l_Char) {
                case 'n':
                  l_Char = '\n';
                  break;
                case 'r':
                  l_Char = '\r';
                  break;
                case 't':
                  l_Char = '\t';
                  break;
                case '\\':
                case '\'':
                case '"':
                  break;
                default:
                  fail("Unsupported escape sequence");
                }
              }
              l_Value += l_Char;
            }
            fail("Unterminated quoted string");
          }

          Util::String parse_token()
          {
            const size_t l_Begin = position;
            while (position < input.size()) {
              const char l_Char = input[position];
              if (l_Char == ',' || l_Char == '=' || l_Char == '(' ||
                  l_Char == ')' || l_Char == '"' || l_Char == '\'' ||
                  l_Char == '[' || l_Char == ']') {
                break;
              }
              ++position;
            }
            Util::String l_Token = trim_metadata_value(
                input.substr(l_Begin, position - l_Begin));
            if (l_Token.empty()) {
              fail("Expected a key or value");
            }
            return l_Token;
          }

          Util::Serial::Node parse_value(size_t p_Depth)
          {
            skip_whitespace();
            if (position == input.size()) {
              fail("Expected a value");
            }
            if (input[position] == '(') {
              ++position;
              return parse_dictionary(p_Depth + 1);
            }
            Util::Serial::Node l_Value;
            if (input[position] == '"' || input[position] == '\'') {
              l_Value = parse_string();
            } else {
              Util::String l_Token = parse_token();
              if (l_Token == "true" || l_Token == "false") {
                l_Value = l_Token == "true";
              } else {
                l_Value = l_Token;
              }
            }
            return l_Value;
          }

          Util::Serial::Node parse_arguments(size_t p_Depth)
          {
            if (p_Depth > 128) {
              fail("Metadata nesting limit exceeded");
            }
            auto l_Result = Util::Serial::Node::sequence({});
            skip_whitespace();
            if (position < input.size() && input[position] == ')') {
              ++position;
              return l_Result;
            }
            while (true) {
              l_Result.ensure_seq().push_back(parse_value(p_Depth));
              skip_whitespace();
              if (position == input.size()) {
                fail("Expected closing parenthesis");
              }
              if (input[position] == ')') {
                ++position;
                return l_Result;
              }
              if (input[position] != ',') {
                fail("Expected ',' between arguments");
              }
              ++position;
            }
          }

          Util::Serial::Node parse_dictionary(size_t p_Depth)
          {
            if (p_Depth > 128) {
              fail("Metadata nesting limit exceeded");
            }
            auto l_Result = Util::Serial::Node::dictionary({});
            skip_whitespace();
            if (position == input.size() || input[position] == ')') {
              if (p_Depth == 0 && position < input.size()) {
                fail("Unexpected closing parenthesis");
              }
              if (p_Depth != 0) {
                if (position == input.size()) {
                  fail("Expected closing parenthesis");
                }
                ++position;
              }
              return l_Result;
            }

            while (true) {
              Util::String l_Key = parse_token();
              Util::Serial::Node l_Value;
              l_Value = true;
              skip_whitespace();
              if (position < input.size() && input[position] == '=') {
                ++position;
                l_Value = parse_value(p_Depth);
              } else if (position < input.size() &&
                         input[position] == '(') {
                ++position;
                l_Value = parse_arguments(p_Depth + 1);
              }
              l_Result[l_Key] = std::move(l_Value);
              skip_whitespace();
              if (position == input.size()) {
                if (p_Depth != 0) {
                  fail("Expected closing parenthesis");
                }
                return l_Result;
              }
              if (input[position] == ')' && p_Depth != 0) {
                ++position;
                return l_Result;
              }
              if (input[position] != ',') {
                fail("Expected ',' between entries");
              }
              ++position;
              skip_whitespace();
            }
          }
        };

        Parser l_Parser{p_Metadata};
        return l_Parser.parse_dictionary(0);
      }

      static bool
      parse_find_by_name_metadata(const Util::String &p_Metadata,
                                  Low::Util::Name &p_Name)
      {
        Util::String l_Metadata = trim_metadata_value(p_Metadata);
        const Util::String l_Prefix = "FindByName";

        if (l_Metadata.rfind(l_Prefix, 0) != 0) {
          return false;
        }

        const size_t l_Open = l_Metadata.find('(');
        const size_t l_Close = l_Metadata.rfind(')');
        if (l_Open == Util::String::npos ||
            l_Close == Util::String::npos || l_Close <= l_Open) {
          return false;
        }

        Util::String l_Value = trim_metadata_value(
            l_Metadata.substr(l_Open + 1, l_Close - l_Open - 1));

        if (l_Value.size() >= 2 &&
            ((l_Value.front() == '"' && l_Value.back() == '"') ||
             (l_Value.front() == '\'' && l_Value.back() == '\''))) {
          l_Value = l_Value.substr(1, l_Value.size() - 2);
        }

        if (l_Value.empty()) {
          return false;
        }

        p_Name = Low::Util::Name(l_Value.c_str());
        return true;
      }

      enum class MemberFieldFillType
      {
        FindByName
      };

      struct MemberFieldFillMetadata
      {
        MemberFieldFillType type;
        u32 propertyIndex;
        Low::Util::Name value;
      };

      static Low::Util::Map<u64,
                            Low::Util::List<MemberFieldFillMetadata>>
          g_MemberFieldFillMetadata;

      static void clear_member_field_metadata(ScriptClass p_Class)
      {
        g_MemberFieldFillMetadata.erase(p_Class.get_id());
      }

      static void add_find_by_name_metadata(ScriptClass p_Class,
                                            u32 p_PropertyIndex,
                                            Low::Util::Name p_Name)
      {
        MemberFieldFillMetadata l_Metadata;
        l_Metadata.type = MemberFieldFillType::FindByName;
        l_Metadata.propertyIndex = p_PropertyIndex;
        l_Metadata.value = p_Name;

        g_MemberFieldFillMetadata[p_Class.get_id()].push_back(
            l_Metadata);
      }

      static std::string
      get_member_type_namespace(asITypeInfo *p_PropertyType)
      {
        const char *l_TypeNamespace = p_PropertyType->GetNamespace();
        std::string l_Namespace =
            l_TypeNamespace ? l_TypeNamespace : "";
        if (!l_Namespace.empty()) {
          l_Namespace += "::";
        }
        l_Namespace += p_PropertyType->GetName();
        return l_Namespace;
      }

      static bool assign_member_field_handle(
          asIScriptObject *p_Object, asITypeInfo *p_Type,
          u32 p_PropertyIndex, Low::Util::Handle p_Handle)
      {
        void *l_PropertyAddress =
            p_Object->GetAddressOfProperty(p_PropertyIndex);
        if (!l_PropertyAddress) {
          return false;
        }

        *(Low::Util::Handle *)l_PropertyAddress = p_Handle;
        return true;
      }

      static bool
      get_member_field_low_type_id(asITypeInfo *p_PropertyType,
                                   u16 &p_TypeId)
      {
        asIScriptEngine *l_Engine = p_PropertyType->GetEngine();
        const std::string l_Namespace =
            get_member_type_namespace(p_PropertyType);

        l_Engine->SetDefaultNamespace(l_Namespace.c_str());
        asIScriptFunction *l_Function =
            l_Engine->GetGlobalFunctionByDecl("u16 get_TYPE_ID()");
        if (!l_Function) {
          l_Function = l_Engine->GetGlobalFunctionByDecl(
              "uint16 get_TYPE_ID()");
        }
        l_Engine->SetDefaultNamespace("");

        if (!l_Function) {
          return false;
        }

        asIScriptContext *l_Context = l_Engine->RequestContext();
        if (!l_Context) {
          return false;
        }

        if (l_Context->Prepare(l_Function) < 0) {
          l_Engine->ReturnContext(l_Context);
          return false;
        }

        const int l_Result = l_Context->Execute();
        if (l_Result != asEXECUTION_FINISHED) {
          l_Engine->ReturnContext(l_Context);
          return false;
        }

        p_TypeId = static_cast<u16>(l_Context->GetReturnWord());
        l_Engine->ReturnContext(l_Context);
        return true;
      }

      static bool fill_component_member_field_find_by_name(
          asIScriptObject *p_Object, asITypeInfo *p_Type,
          const MemberFieldFillMetadata &p_Metadata,
          Low::Util::RTTI::TypeInfo &p_PropertyTypeInfo)
      {
        const char *l_PropertyName = nullptr;
        p_Type->GetProperty(p_Metadata.propertyIndex,
                            &l_PropertyName);

        Low::Util::Handle l_Component = Low::Util::Handle::DEAD;
        if (p_PropertyTypeInfo.component) {
          Entity l_Entity = Entity::find_by_name(p_Metadata.value);
          if (l_Entity.is_alive()) {
            l_Component =
                l_Entity.get_component(p_PropertyTypeInfo.typeId);
          }
        } else if (p_PropertyTypeInfo.uiComponent) {
          UI::Element l_Element =
              UI::Element::find_by_name(p_Metadata.value);
          if (l_Element.is_alive()) {
            l_Component =
                l_Element.get_component(p_PropertyTypeInfo.typeId);
          }
        } else {
          return false;
        }

        if (!p_PropertyTypeInfo.is_alive(l_Component)) {
          LOW_LOG_WARN << "[FindByName] Could not find "
                       << p_PropertyTypeInfo.name << " component on "
                       << (p_PropertyTypeInfo.component
                               ? "Entity"
                               : "UI::Element")
                       << " named " << p_Metadata.value << " for "
                       << p_Type->GetName() << "."
                       << (l_PropertyName ? l_PropertyName
                                          : "<unknown>")
                       << LOW_LOG_END;
          return false;
        }

        return assign_member_field_handle(
            p_Object, p_Type, p_Metadata.propertyIndex, l_Component);
      }

      static bool fill_member_field_find_by_name(
          asIScriptObject *p_Object, asITypeInfo *p_Type,
          const MemberFieldFillMetadata &p_Metadata)
      {
        if (p_Metadata.propertyIndex >= p_Type->GetPropertyCount()) {
          return false;
        }

        const char *l_PropertyName = nullptr;
        int l_AngelScriptPropertyTypeId = 0;
        if (p_Type->GetProperty(p_Metadata.propertyIndex,
                                &l_PropertyName,
                                &l_AngelScriptPropertyTypeId) < 0) {
          return false;
        }

        asIScriptEngine *l_Engine = p_Type->GetEngine();
        asITypeInfo *l_PropertyType =
            l_Engine->GetTypeInfoById(l_AngelScriptPropertyTypeId);
        if (!l_PropertyType ||
            l_PropertyType->GetSize() != sizeof(Low::Util::Handle)) {
          LOW_LOG_WARN << "[FindByName] " << p_Type->GetName() << "."
                       << (l_PropertyName ? l_PropertyName
                                          : "<unknown>")
                       << " is not a handle value type."
                       << LOW_LOG_END;
          return false;
        }

        u16 l_PropertyTypeId = 0;
        if (get_member_field_low_type_id(l_PropertyType,
                                         l_PropertyTypeId) &&
            Low::Util::Handle::is_registered_type(l_PropertyTypeId)) {
          Low::Util::RTTI::TypeInfo &l_PropertyTypeInfo =
              Low::Util::Handle::get_type_info(l_PropertyTypeId);

          if (l_PropertyTypeInfo.component ||
              l_PropertyTypeInfo.uiComponent) {
            return fill_component_member_field_find_by_name(
                p_Object, p_Type, p_Metadata, l_PropertyTypeInfo);
          }
        }

        const std::string l_Namespace =
            get_member_type_namespace(l_PropertyType);
        const std::string l_Declaration =
            std::string(l_PropertyType->GetName()) +
            " find_by_name(Name)";

        l_Engine->SetDefaultNamespace(l_Namespace.c_str());
        asIScriptFunction *l_Function =
            l_Engine->GetGlobalFunctionByDecl(l_Declaration.c_str());
        l_Engine->SetDefaultNamespace("");

        if (!l_Function) {
          LOW_LOG_WARN << "[FindByName] " << p_Type->GetName() << "."
                       << (l_PropertyName ? l_PropertyName
                                          : "<unknown>")
                       << " type has no find_by_name(Name) function."
                       << LOW_LOG_END;
          return false;
        }

        asIScriptContext *l_Context = l_Engine->RequestContext();
        if (!l_Context) {
          return false;
        }

        if (l_Context->Prepare(l_Function) < 0 ||
            l_Context->SetArgObject(0, (void *)&p_Metadata.value) <
                0) {
          l_Engine->ReturnContext(l_Context);
          return false;
        }

        const int l_Result = l_Context->Execute();
        if (l_Result != asEXECUTION_FINISHED) {
          l_Engine->ReturnContext(l_Context);
          LOW_LOG_WARN << "[FindByName] Failed to resolve "
                       << p_Type->GetName() << "."
                       << (l_PropertyName ? l_PropertyName
                                          : "<unknown>")
                       << LOW_LOG_END;
          return false;
        }

        void *l_ReturnObject = l_Context->GetReturnObject();
        if (!l_ReturnObject) {
          l_Engine->ReturnContext(l_Context);
          return false;
        }

        Low::Util::Handle l_Handle =
            *(Low::Util::Handle *)l_ReturnObject;

        l_Engine->ReturnContext(l_Context);

        if (!l_Handle.is_registered_type() ||
            !Low::Util::Handle::get_type_info(l_Handle.get_type())
                 .is_alive(l_Handle)) {
          LOW_LOG_WARN << "[FindByName] Could not find "
                       << l_PropertyType->GetName() << " named "
                       << p_Metadata.value << " for "
                       << p_Type->GetName() << "."
                       << (l_PropertyName ? l_PropertyName
                                          : "<unknown>")
                       << LOW_LOG_END;
          return false;
        }

        return assign_member_field_handle(
            p_Object, p_Type, p_Metadata.propertyIndex, l_Handle);
      }

      bool fill_member_fields(ClassInstance p_Instance)
      {
        if (!p_Instance.is_alive()) {
          return false;
        }

        ScriptClass l_Class = p_Instance.get_script_class();
        auto l_MetadataIt =
            g_MemberFieldFillMetadata.find(l_Class.get_id());
        if (l_MetadataIt == g_MemberFieldFillMetadata.end()) {
          return true;
        }

        asIScriptObject *l_Object =
            (asIScriptObject *)p_Instance.get_ptr();
        asITypeInfo *l_Type = (asITypeInfo *)l_Class.as_class();
        if (!l_Object || !l_Type) {
          return false;
        }

        bool l_Success = true;
        for (const MemberFieldFillMetadata &i_Metadata :
             l_MetadataIt->second) {
          switch (i_Metadata.type) {
          case MemberFieldFillType::FindByName:
            l_Success = fill_member_field_find_by_name(
                            l_Object, l_Type, i_Metadata) &&
                        l_Success;
            break;
          default:
            LOW_ASSERT(false,
                       "Unsupported script member fill metadata");
            break;
          }
        }

        return l_Success;
      }

      static void
      collect_member_field_metadata(ScriptClass p_Class,
                                    asITypeInfo *p_Type,
                                    CScriptBuilder &p_Builder)
      {
        clear_member_field_metadata(p_Class);

        const asUINT l_PropertyCount = p_Type->GetPropertyCount();
        for (asUINT i = 0; i < l_PropertyCount; ++i) {
          auto l_Metadata = p_Builder.GetMetadataForTypeProperty(
              p_Type->GetTypeId(), i);

          for (const auto &i_Metadata : l_Metadata) {
            Low::Util::Name i_Name;
            if (parse_find_by_name_metadata(
                    Util::String(i_Metadata.c_str()), i_Name)) {
              add_find_by_name_metadata(p_Class, i, i_Name);
            }
          }
        }
      }

      static bool is_ticking_signature(asIScriptEngine *p_Engine,
                                       asIScriptFunction *p_Function)
      {
        if (p_Function->GetParamCount() != 0) {
          return false;
        }

        if (p_Function->GetReturnTypeId() !=
            p_Engine->GetTypeIdByDecl("void")) {
          return false;
        }

        return true;
      }

      static void manage_properties_for(
          const ClassInterfaceDefinition &p_Definition,
          ScriptClass p_Class, asITypeInfo *p_Type,
          CScriptBuilder &p_Builder)
      {
        const asUINT l_PropertyCount = p_Type->GetPropertyCount();
        for (asUINT i = 0; i < l_PropertyCount; ++i) {
          auto i_PropMetadata = p_Builder.GetMetadataForTypeProperty(
              p_Type->GetTypeId(), i);
          Util::List<Util::String> i_MetadataList;
          for (const auto &i_Metadata : i_PropMetadata) {
            i_MetadataList.push_back(i_Metadata.c_str());
          }
        }
      }

      static void handle_class(ScriptClass p_Class,
                               asITypeInfo *p_Type,
                               CScriptBuilder &p_Builder)
      {
        asITypeInfo *l_UiControllerInterface =
            g_Engine->GetTypeInfoByName("UiController");

        asITypeInfo *l_Type = (asITypeInfo *)p_Class.as_class();

        if (l_Type->Implements(l_UiControllerInterface)) {
          UI::Controller l_Controller =
              UI::Controller::find_by_scriptclass(p_Class);
          if (!l_Controller.is_alive()) {
            l_Controller = UI::Controller::make_script(
                p_Class.get_name(), p_Class);
          }
        }

        for (ClassInterfaceDefinition &i_Definition :
             g_ClassInterfaceDefinitions) {
          asITypeInfo *i_Interface = g_Engine->GetTypeInfoByName(
              i_Definition.interface_name.c_str());

          if (!l_Type->Implements(i_Interface)) {
            continue;
          }

          if (i_Definition.class_handler) {
            i_Definition.class_handler(p_Class, l_Type);
          }
        }
      }

      static Util::RTTI::PropertyType::Enum
      property_type_from_declaration(
          const Util::String &p_Declaration)
      {
        Util::String l_Decl = p_Declaration;

        static const Util::String l_ConstPrefix = "const ";
        if (l_Decl.compare(0, l_ConstPrefix.size(), l_ConstPrefix) ==
            0) {
          l_Decl = l_Decl.substr(l_ConstPrefix.size());
        }

        const size_t l_SpacePos = l_Decl.find(' ');
        Util::String l_Type = (l_SpacePos == Util::String::npos)
                                  ? l_Decl
                                  : l_Decl.substr(0, l_SpacePos);

        if (!l_Type.empty() && l_Type.back() == '&') {
          l_Type.pop_back();
        }

        if (l_Type == "int" || l_Type == "i32") {
          return Util::RTTI::PropertyType::INT;
        }
        if (l_Type == "uint" || l_Type == "u32") {
          return Util::RTTI::PropertyType::UINT32;
        }
        if (l_Type == "uint8" || l_Type == "u8") {
          return Util::RTTI::PropertyType::UINT8;
        }
        if (l_Type == "uint16" || l_Type == "u16") {
          return Util::RTTI::PropertyType::UINT16;
        }
        if (l_Type == "uint64" || l_Type == "u64") {
          return Util::RTTI::PropertyType::UINT64;
        }
        if (l_Type == "float") {
          return Util::RTTI::PropertyType::FLOAT;
        }
        if (l_Type == "bool") {
          return Util::RTTI::PropertyType::BOOL;
        }
        if (l_Type == "string") {
          return Util::RTTI::PropertyType::STRING;
        }
        if (l_Type == "Name") {
          return Util::RTTI::PropertyType::NAME;
        }
        if (l_Type == "Handle") {
          return Util::RTTI::PropertyType::HANDLE;
        }
        if (l_Type == "Vector2") {
          return Util::RTTI::PropertyType::VECTOR2;
        }
        if (l_Type == "Vector3") {
          return Util::RTTI::PropertyType::VECTOR3;
        }
        if (l_Type == "Vector4") {
          return Util::RTTI::PropertyType::VECTOR4;
        }
        if (l_Type == "Quaternion") {
          return Util::RTTI::PropertyType::QUATERNION;
        }
        if (l_Type == "Color") {
          return Util::RTTI::PropertyType::COLOR;
        }
        if (l_Type == "ColorRGB") {
          return Util::RTTI::PropertyType::COLORRGB;
        }
        if (l_Type == "Shape") {
          return Util::RTTI::PropertyType::SHAPE;
        }

        return Util::RTTI::PropertyType::UNKNOWN;
      }

      DelegateType delegate_type_from_type_id(const int p_TypeId)
      {
        DelegateType l_Type;

        if (p_TypeId == asTYPEID_VOID) {
          l_Type.type = Util::RTTI::PropertyType::VOID;
          return l_Type;
        }

        const int l_TypeId =
            p_TypeId & ~(asTYPEID_OBJHANDLE | asTYPEID_HANDLETOCONST);

        const Util::RTTI::PropertyType::Enum l_Builtin =
            property_type_from_declaration(
                g_Engine->GetTypeDeclaration(l_TypeId));
        if (l_Builtin != Util::RTTI::PropertyType::UNKNOWN) {
          l_Type.type = l_Builtin;
          return l_Type;
        }

        asITypeInfo *l_Info = g_Engine->GetTypeInfoById(l_TypeId);
        if (!l_Info) {
          return l_Type;
        }

        if ((l_Info->GetFlags() & asOBJ_TEMPLATE) &&
            Util::String(l_Info->GetName()) == "array") {
          const DelegateType l_Element =
              delegate_type_from_type_id(l_Info->GetSubTypeId());
          if (l_Element.is_valid() &&
              l_Element.container ==
                  Util::RTTI::ContainerType::NONE) {
            l_Type = l_Element;
            l_Type.container = Util::RTTI::ContainerType::LIST;
          }
          return l_Type;
        }

        const Util::String l_Namespace = l_Info->GetNamespace();
        const Util::String l_Name = l_Info->GetName();

        if (l_Info->GetFlags() & asOBJ_ENUM) {
          for (const EnumInfo &i_Enum : g_RegisteredEnums) {
            if (i_Enum.bind_namespace == l_Namespace &&
                l_Name == i_Enum.bind_name.c_str()) {
              l_Type.type = Util::RTTI::PropertyType::ENUM;
              l_Type.identity = i_Enum.identifier;
              return l_Type;
            }
          }
          return l_Type;
        }

        for (const StructInfo &i_Struct : g_RegisteredStructs) {
          if (i_Struct.bind_namespace == l_Namespace &&
              l_Name == i_Struct.bind_name.c_str()) {
            l_Type.type = Util::RTTI::PropertyType::STRUCT;
            l_Type.identity = i_Struct.identifier;
            return l_Type;
          }
        }

        Util::TypeIdentifier l_Identifier;
        if (find_registered_handle_type(l_Namespace, l_Name,
                                        l_Identifier)) {
          l_Type.type = Util::RTTI::PropertyType::HANDLE;
          l_Type.identity = l_Identifier;
        }

        return l_Type;
      }

      DelegateSignature
      delegate_signature_from_function(asIScriptFunction *p_Function)
      {
        if (p_Function->GetFuncType() == asFUNC_DELEGATE) {
          p_Function = p_Function->GetDelegateFunction();
        }

        DelegateSignature l_Signature;
        l_Signature.return_type =
            delegate_type_from_type_id(p_Function->GetReturnTypeId());

        for (asUINT i = 0; i < p_Function->GetParamCount(); ++i) {
          int i_TypeId = 0;
          p_Function->GetParam(i, &i_TypeId);
          l_Signature.parameters.push_back(
              delegate_type_from_type_id(i_TypeId));
        }

        return l_Signature;
      }

      bool get_function_signature(Module p_Module,
                                  const Util::String &p_Declaration,
                                  DelegateSignature &p_Signature)
      {
        asIScriptModule *l_Module =
            (asIScriptModule *)p_Module.get_as_module();
        if (!l_Module) {
          return false;
        }

        asIScriptFunction *l_Function =
            l_Module->GetFunctionByDecl(p_Declaration.c_str());
        if (!l_Function) {
          return false;
        }

        p_Signature = delegate_signature_from_function(l_Function);
        return true;
      }

      static void fill_classes(Module p_Module,
                               CScriptBuilder &p_Builder)
      {
        asIScriptModule *l_Module =
            (asIScriptModule *)p_Module.get_as_module();

        const asUINT l_Count = l_Module->GetObjectTypeCount();
        for (asUINT i = 0; i < l_Count; ++i) {
          asITypeInfo *i_Type = l_Module->GetObjectTypeByIndex(i);
          if (!i_Type) {
            continue;
          }
          const asQWORD i_Flags = i_Type->GetFlags();

          const bool i_IsScriptClass =
              (i_Flags & asOBJ_SCRIPT_OBJECT) != 0 &&
              i_Type->GetSize() > 0;

          if (!i_IsScriptClass) {
            continue;
          }

          ScriptClass i_Class = p_Module.find_class_by_name(
              LOW_NAME(i_Type->GetName()));
          if (!i_Class.is_alive()) {
            i_Class = ScriptClass::make(LOW_NAME(i_Type->GetName()));
            i_Class.set_module(p_Module);
            p_Module.get_classes().push_back(i_Class.get_id());
          }

          auto i_ClassMetadata =
              p_Builder.GetMetadataForType(i_Type->GetTypeId());

          i_Class.get_annotations().clear();
          for (const std::string &i_MetadataString :
               i_ClassMetadata) {
            i_Class.get_annotations().push_back(
                parse_metadata(i_MetadataString.c_str()));
          }

          i_Class.set_as_class((char *)i_Type);
          i_Class.set_reload_index(p_Module.get_reload_index());

          for (int j = 0; j < i_Type->GetPropertyCount(); ++j) {
            const char *i_PropNameString = nullptr;
            int i_PropTypeId = 0;

            i_Type->GetProperty(j, &i_PropNameString, &i_PropTypeId);

            const Util::String i_TypeDef =
                i_Type->GetPropertyDeclaration(j);
            const Util::String i_TypeString =
                g_Engine->GetTypeDeclaration(i_PropTypeId);

            const u32 i_PropertyType =
                (u32)property_type_from_declaration(i_TypeDef);

            ClassMemberField i_Field{j, LOW_NAME(i_PropNameString),
                                     i_PropertyType, i_TypeString};

            auto i_Metadata = p_Builder.GetMetadataForTypeProperty(
                i_Type->GetTypeId(), j);
            for (const auto &i_MetadataEntry : i_Metadata) {
              i_Field.annotations.push_back(
                  parse_metadata(i_MetadataEntry.c_str()));
            }

            i_Class.get_members()[LOW_NAME(i_PropNameString)] =
                i_Field;
          }

          for (asUINT j = 0; j < i_Type->GetMethodCount(); ++j) {
            asIScriptFunction *i_Method = i_Type->GetMethodByIndex(j);
            if (!i_Method) {
              continue;
            }

            const int i_ReturnTypeId = i_Method->GetReturnTypeId();
            const u32 i_ReturnType =
                (u32)property_type_from_declaration(
                    i_Type->GetEngine()->GetTypeDeclaration(
                        i_ReturnTypeId));

            ClassMemberMethod i_MethodInfo;
            i_MethodInfo.name = LOW_NAME(i_Method->GetName());
            i_MethodInfo.return_type = i_ReturnType;

            for (asUINT k = 0; k < i_Method->GetParamCount(); ++k) {
              int i_ParamTypeId = 0;
              i_Method->GetParam(k, &i_ParamTypeId);

              InputParameter i_Parameter;
              i_Parameter.type = (u32)property_type_from_declaration(
                  i_Type->GetEngine()->GetTypeDeclaration(
                      i_ParamTypeId));
              i_MethodInfo.parameters.push_back(i_Parameter);
            }

            i_Class.get_methods()[i_MethodInfo.name] = i_MethodInfo;
          }

          collect_member_field_metadata(i_Class, i_Type, p_Builder);
          handle_class(i_Class, i_Type, p_Builder);
        }

        // Remove 'dead' classes
        for (auto it = p_Module.get_classes().begin();
             it != p_Module.get_classes().end();) {
          ScriptClass i_Class = *it;
          if (!i_Class.is_alive() || i_Class.needs_refresh()) {
            it = p_Module.get_classes().erase(it);
          } else {
            it++;
          }
        }
      } // namespace Scripting

      static void fill_ticking_functions(Module p_Module,
                                         CScriptBuilder &p_Builder)
      {
        p_Module.get_ticking_functions().clear();

        asIScriptModule *l_Module =
            (asIScriptModule *)p_Module.get_as_module();

        const asUINT l_Count = l_Module->GetFunctionCount();
        for (asUINT i = 0; i < l_Count; ++i) {
          asIScriptFunction *l_Function =
              l_Module->GetFunctionByIndex(i);
          if (!l_Function) {
            continue;
          }

          if (!has_metadata(p_Builder, l_Function, "Ticking")) {
            continue;
          }

          if (!is_ticking_signature(g_Engine, l_Function)) {
            LOW_LOG_WARN
                << "Ignoring [Ticking] function with wrong "
                   "signature: "
                << l_Function->GetDeclaration(true, true, true)
                << LOW_LOG_END;
            continue;
          }

          l_Function->AddRef();
          p_Module.get_ticking_functions().push_back(
              (char *)l_Function);
        }
      }

      static void fill_functions(Module p_Module,
                                 CScriptBuilder &p_Builder)
      {

        asIScriptModule *l_Module =
            (asIScriptModule *)p_Module.get_as_module();

        const asUINT l_Count = l_Module->GetFunctionCount();
        for (asUINT i = 0; i < l_Count; ++i) {
          asIScriptFunction *i_AsFunction =
              l_Module->GetFunctionByIndex(i);
          if (!i_AsFunction) {
            continue;
          }

          ScriptFunction i_Function = p_Module.find_function_by_name(
              LOW_NAME(i_AsFunction->GetName()));
          if (!i_Function.is_alive()) {
            i_Function = ScriptFunction::make(
                LOW_NAME(i_AsFunction->GetName()));
            i_Function.set_module(p_Module);
            p_Module.get_functions().push_back(i_Function.get_id());
          }

          auto i_FunctionMetadata = p_Builder.GetMetadataForFunc(
              i_AsFunction->GetDelegateFunction());

          i_Function.set_declaration(
              i_AsFunction->GetDeclaration(false, true, false));

          i_Function.get_annotations().clear();
          for (const std::string &i_MetadataString :
               i_FunctionMetadata) {
            i_Function.get_annotations().push_back(
                parse_metadata(i_MetadataString.c_str()));
          }

          i_Function.set_ptr((char *)i_AsFunction);
        }
      }

      void build_module(Module p_Module)
      {
        LOW_LOG_DEBUG << "Building module " << p_Module.get_name()
                      << LOW_LOG_END;

        ScriptSerializer l_Serializer;
        bool l_ExistedBefore = false;
        if (p_Module.get_as_module()) {
          register_generic_user_types(l_Serializer, g_Engine);
          l_ExistedBefore = true;
          ClassInstance *l_Instances =
              ClassInstance::living_instances();
          for (u32 i = 0; i < ClassInstance::living_count(); ++i) {
            ClassInstance i_Instance = l_Instances[i];
            Class i_ScriptClass = i_Instance.get_script_class();
            if (i_ScriptClass.get_module() == p_Module) {
              l_Serializer.AddExtraObjectToStore(
                  (asIScriptObject *)i_Instance.get_ptr());
            }
          }
          l_Serializer.Store(
              (asIScriptModule *)p_Module.get_as_module());
          l_Serializer.detach_extra_objects();
        }

        CScriptBuilder l_Builder;

        int l_Result = l_Builder.StartNewModule(
            g_Engine, p_Module.get_name().c_str());
        LOW_ASSERT(l_Result >= 0,
                   "Failed to start AngelScript module build.");

        for (auto it = p_Module.get_scripts().begin();
             it != p_Module.get_scripts().end();) {
          ScriptAsset i_Script = *it;

          if (!i_Script.is_alive()) {
            it = p_Module.get_scripts().erase(it);
            continue;
          }

          if (!Util::FileIO::file_exists_sync(
                  i_Script.get_full_path().c_str())) {
            i_Script.destroy();
            it = p_Module.get_scripts().erase(it);
            continue;
          }

          Util::String i_SourceCode;
          const bool l_Success = load_script_to_file(
              i_Script.get_full_path().c_str(), i_SourceCode);

          if (!l_Success) {
            LOW_LOG_WARN << "Could not load script source file '"
                         << i_Script.get_full_path()
                         << ". Most likely the file was empty."
                         << LOW_LOG_END;
            ++it;
            continue;
          }

          l_Result = l_Builder.AddSectionFromMemory(
              i_Script.get_full_path().c_str(), i_SourceCode.c_str(),
              static_cast<unsigned int>(i_SourceCode.size()));
          LOW_ASSERT(
              l_Result >= 0,
              "Failed to add script section to CScriptBuilder.");

          ++it;
        }

        Core::EventManager::dispatch_event(
            N(LOW_SCRIPTING_COMPILE),
            Util::Variant::from_handle(p_Module));

        l_Result = l_Builder.BuildModule();
        LOW_ASSERT_ERROR_RETURN(
            l_Result >= 0, "Failed to build AngelScript module.");

        asIScriptModule *l_AsModule = l_Builder.GetModule();

        LOW_ASSERT(l_AsModule,
                   "Failed to get built AngelScript module.");

        p_Module.set_as_module((char *)l_AsModule);

        p_Module.set_reload_index(p_Module.get_reload_index() + 1);

        LOW_LOG_DEBUG << "Created AngelScript module '"
                      << p_Module.get_name() << "'." << LOW_LOG_END;

        fill_ticking_functions(p_Module, l_Builder);
        fill_classes(p_Module, l_Builder);

        if (l_ExistedBefore) {
          ClassInstance *l_Instances =
              ClassInstance::living_instances();
          for (u32 i = 0; i < ClassInstance::living_count(); ++i) {
            ClassInstance i_Instance = l_Instances[i];
            Class i_ScriptClass = i_Instance.get_script_class();
            if (i_ScriptClass.get_module() == p_Module) {
              asIScriptObject *i_OldObj =
                  (asIScriptObject *)i_Instance
                      .get_stored_ptr_no_lazy_initialization();
              asIScriptObject *i_NewObj =
                  (asIScriptObject *)i_Instance.get_ptr();
              l_Serializer.restore_object(i_OldObj, i_NewObj);
            }
          }
          l_Serializer.Restore(l_AsModule);
        }
      }

      static void message_callback(const asSMessageInfo *p_Message,
                                   void *p_Param)
      {
        EventMessage l_Message;
        l_Message.type = EventType::Error;
        if (p_Message->type == asMSGTYPE_INFORMATION) {
          l_Message.type = EventType::Info;
        } else if (p_Message->type == asMSGTYPE_WARNING) {
          l_Message.type = EventType::Warn;
        }
        l_Message.col = p_Message->col;
        l_Message.row = p_Message->row;

        l_Message.msg = p_Message->message;
        l_Message.msg.trim();

        if (l_Message.msg.empty()) {
          return;
        }

        l_Message.script = Util::Handle::DEAD;

        const Util::String l_SectionString = p_Message->section;

        for (u32 i = 0; i < ScriptAsset::living_count(); ++i) {
          ScriptAsset i_Script = ScriptAsset::living_instances()[i];

          if (i_Script.get_full_path() == l_SectionString) {
            l_Message.script = i_Script;
            break;
          }
        }

        Core::EventManager::dispatch_event(
            N(LOW_SCRIPTING_MESSAGE), (u32)l_Message.type,
            l_Message.row, l_Message.col,
            Util::Variant(l_Message.msg),
            Util::Variant::from_handle(l_Message.script));

        if (l_Message.type == EventType::Error) {
          LOW_LOG_ERROR << p_Message->message << LOW_LOG_END;
        } else if (l_Message.type == EventType::Warn) {
          LOW_LOG_WARN << p_Message->message << LOW_LOG_END;
        } else {
          LOW_LOG_INFO << p_Message->message << LOW_LOG_END;
        }
      }

      static bool init_modules()
      {

        for (u32 i = 0; i < Module::living_count(); ++i) {
          Module i_Module = Module::living_instances()[i];

          build_module(i_Module);
        }

        return true;
      }

      void initialize_as()
      {
        g_Engine = asCreateScriptEngine();
        LOW_ASSERT(g_Engine, "Failed to create AngelScript engine");

        int l_Result = g_Engine->SetMessageCallback(
            asFUNCTION(message_callback), nullptr, asCALL_CDECL);

        LOW_ASSERT(l_Result >= 0,
                   "Failed to set AngelScript message callback");

        expose(g_Engine);
        register_types(g_Engine);
        register_lowcore_scripting();
        for (const auto &i_Callback : g_ScriptingCallbacks) {
          i_Callback();
        }
        for (const ClassInterfaceDefinition &i_Definition :
             g_ClassInterfaceDefinitions) {
          if (i_Definition.register_types) {
            i_Definition.register_types(g_Engine);
          }
        }
        register_interfaces(g_Engine);
        expose_types(g_Engine);
        expose_late(g_Engine);

        LOW_ASSERT(init_modules(),
                   "Failed to initialize AngelScript modules.");

        g_TickContext = g_Engine->CreateContext();

        g_Initialized = true;
      }

      void test_as()
      {
        asIScriptEngine *engine = g_Engine;
        asIScriptModule *mod =
            (asIScriptModule *)Module::find_by_name(N(low.misc))
                .get_as_module();

        asIScriptFunction *func =
            mod->GetFunctionByDecl("void test()");
        if (!func) {
          std::cout << "GetFunctionByDecl failed\n";
          engine->ShutDownAndRelease();
          return;
        }

        asIScriptContext *ctx = engine->CreateContext();
        if (!ctx) {
          std::cout << "CreateContext failed\n";
          engine->ShutDownAndRelease();
          return;
        }

        int r = ctx->Prepare(func);
        if (r < 0) {
          std::cout << "Prepare failed\n";
          ctx->Release();
          engine->ShutDownAndRelease();
          return;
        }

        r = ctx->Execute();
        if (r != asEXECUTION_FINISHED) {
          std::cout << "Execute failed, code = " << r << "\n";
          if (r == asEXECUTION_EXCEPTION) {
            std::cout << "Exception: " << ctx->GetExceptionString()
                      << "\n";
          }
          ctx->Release();
          engine->ShutDownAndRelease();
          return;
        }
      }

      void cleanup_as()
      {
        if (g_TickContext) {
          g_TickContext->Release();
          g_TickContext = nullptr;
        }
        if (g_Engine) {
          g_Engine->ShutDownAndRelease();
          g_Engine = nullptr;
        }

        g_Initialized = false;
      }

      static void call_ticking_functions(Module p_Module)
      {
        for (auto i_Ptr : p_Module.get_ticking_functions()) {
          asIScriptFunction *i_Function = (asIScriptFunction *)i_Ptr;

          int r = g_TickContext->Prepare(i_Function);
          LOW_ASSERT(r >= 0, "Prepare failed");

          r = g_TickContext->Execute();
          LOW_ASSERT(r == asEXECUTION_FINISHED,
                     "Ticking function execution failed");
        }
      }

      static asIScriptContext *
      prepare_function_call(Module p_Module,
                            const char *p_Declaration,
                            asIScriptFunction *&p_OutFunction,
                            asIScriptEngine *&p_OutEngine)
      {
        asIScriptModule *l_Module =
            (asIScriptModule *)p_Module.get_as_module();
        if (!l_Module) {
          return nullptr;
        }

        p_OutFunction = l_Module->GetFunctionByDecl(p_Declaration);
        if (!p_OutFunction) {
          return nullptr;
        }

        p_OutEngine = l_Module->GetEngine();
        asIScriptContext *l_Context = p_OutEngine->RequestContext();
        if (!l_Context) {
          return nullptr;
        }

        if (l_Context->Prepare(p_OutFunction) < 0) {
          p_OutEngine->ReturnContext(l_Context);
          return nullptr;
        }

        return l_Context;
      }

      static bool set_arg(asIScriptContext *p_Context, asUINT p_Index,
                          const void *p_Value, const char *p_TypeKey)
      {
        if (strcmp(p_TypeKey, "bool") == 0) {
          return p_Context->SetArgByte(
                     p_Index,
                     static_cast<asBYTE>(
                         (*(const bool *)p_Value) ? 1 : 0)) >= 0;
        } else if (strcmp(p_TypeKey, "int8") == 0) {
          return p_Context->SetArgByte(
                     p_Index, static_cast<asBYTE>(
                                  *(const int8_t *)p_Value)) >= 0;
        } else if (strcmp(p_TypeKey, "uint8") == 0) {
          return p_Context->SetArgByte(
                     p_Index, static_cast<asBYTE>(
                                  *(const uint8_t *)p_Value)) >= 0;
        } else if (strcmp(p_TypeKey, "int16") == 0) {
          return p_Context->SetArgWord(
                     p_Index, static_cast<asWORD>(
                                  *(const int16_t *)p_Value)) >= 0;
        } else if (strcmp(p_TypeKey, "uint16") == 0) {
          return p_Context->SetArgWord(
                     p_Index, static_cast<asWORD>(
                                  *(const uint16_t *)p_Value)) >= 0;
        } else if (strcmp(p_TypeKey, "int32") == 0 ||
                   strcmp(p_TypeKey, "int") == 0) {
          return p_Context->SetArgDWord(
                     p_Index, static_cast<asDWORD>(
                                  *(const int32_t *)p_Value)) >= 0;
        } else if (strcmp(p_TypeKey, "uint32") == 0 ||
                   strcmp(p_TypeKey, "u32") == 0) {
          return p_Context->SetArgDWord(
                     p_Index, static_cast<asDWORD>(
                                  *(const uint32_t *)p_Value)) >= 0;
        } else if (strcmp(p_TypeKey, "int64") == 0) {
          return p_Context->SetArgQWord(
                     p_Index, static_cast<asQWORD>(
                                  *(const int64_t *)p_Value)) >= 0;
        } else if (strcmp(p_TypeKey, "uint64") == 0 ||
                   strcmp(p_TypeKey, "u64") == 0) {
          return p_Context->SetArgQWord(
                     p_Index, static_cast<asQWORD>(
                                  *(const uint64_t *)p_Value)) >= 0;
        } else if (strcmp(p_TypeKey, "float") == 0) {
          return p_Context->SetArgFloat(p_Index,
                                        *(const float *)p_Value) >= 0;
        } else if (strcmp(p_TypeKey, "double") == 0) {
          return p_Context->SetArgDouble(
                     p_Index, *(const double *)p_Value) >= 0;
        } else if (strcmp(p_TypeKey, "pointer") == 0) {
          return p_Context->SetArgAddress(
                     p_Index, const_cast<void *>(p_Value)) >= 0;
        } else {
          return p_Context->SetArgObject(
                     p_Index, const_cast<void *>(p_Value)) >= 0;
        }
      }

      static bool call_function_impl(
          Module p_Module, const char *p_Declaration,
          void *p_ReturnValue, size_t p_ReturnSize,
          ScriptReturnKind p_ReturnKind, const char *p_ReturnTypeKey,
          const void *const *p_Args, const char *const *p_TypeKeys,
          uint32_t p_ArgCount)
      {
        asIScriptFunction *l_Function = nullptr;
        asIScriptEngine *l_Engine = nullptr;
        asIScriptContext *l_Context = prepare_function_call(
            p_Module, p_Declaration, l_Function, l_Engine);
        if (!l_Context) {
          return false;
        }

        for (uint32_t i = 0; i < p_ArgCount; ++i) {
          if (!set_arg(l_Context, i, p_Args[i], p_TypeKeys[i])) {
            l_Engine->ReturnContext(l_Context);
            return false;
          }
        }

        if (l_Context->Execute() != asEXECUTION_FINISHED) {
          l_Engine->ReturnContext(l_Context);
          return false;
        }

        if (p_ReturnValue) {
          const int l_TypeId = l_Function->GetReturnTypeId();
          void *l_ReturnAddress =
              l_Context->GetAddressOfReturnValue();
          if (!l_ReturnAddress || l_TypeId == asTYPEID_VOID ||
              (l_TypeId & asTYPEID_OBJHANDLE)) {
            l_Engine->ReturnContext(l_Context);
            return false;
          }

          if (p_ReturnKind != ScriptReturnKind::Trivial) {
            if (l_TypeId != l_Engine->GetTypeIdByDecl("string")) {
              l_Engine->ReturnContext(l_Context);
              return false;
            }
            const std::string &l_Value =
                *static_cast<const std::string *>(l_ReturnAddress);
            if (p_ReturnKind == ScriptReturnKind::UtilString) {
              *static_cast<Util::String *>(p_ReturnValue) =
                  Util::String(l_Value.c_str());
            } else {
              *static_cast<std::string *>(p_ReturnValue) = l_Value;
            }
          } else {
            if (strcmp(p_ReturnTypeKey, "object") != 0 &&
                l_TypeId !=
                    l_Engine->GetTypeIdByDecl(p_ReturnTypeKey)) {
              l_Engine->ReturnContext(l_Context);
              return false;
            }
            asITypeInfo *l_TypeInfo =
                l_Engine->GetTypeInfoById(l_TypeId);
            const int l_ActualSize =
                l_TypeInfo
                    ? l_TypeInfo->GetSize()
                    : l_Engine->GetSizeOfPrimitiveType(l_TypeId);
            if (l_ActualSize <= 0 ||
                static_cast<size_t>(l_ActualSize) != p_ReturnSize) {
              l_Engine->ReturnContext(l_Context);
              return false;
            }
            std::memcpy(p_ReturnValue, l_ReturnAddress, p_ReturnSize);
          }
        }

        l_Engine->ReturnContext(l_Context);
        return true;
      }

      bool call_function_internal(Module p_Module,
                                  const char *p_Declaration,
                                  const void *const *p_Args,
                                  const char *const *p_TypeKeys,
                                  uint32_t p_ArgCount)
      {
        return call_function_impl(p_Module, p_Declaration, nullptr, 0,
                                  ScriptReturnKind::Trivial, nullptr,
                                  p_Args, p_TypeKeys, p_ArgCount);
      }

      bool call_function_get_return_internal(
          Module p_Module, const char *p_Declaration,
          void *p_ReturnValue, size_t p_ReturnSize,
          ScriptReturnKind p_ReturnKind, const char *p_ReturnTypeKey,
          const void *const *p_Args, const char *const *p_TypeKeys,
          uint32_t p_ArgCount)
      {
        if (!p_ReturnValue) {
          return false;
        }
        return call_function_impl(p_Module, p_Declaration,
                                  p_ReturnValue, p_ReturnSize,
                                  p_ReturnKind, p_ReturnTypeKey,
                                  p_Args, p_TypeKeys, p_ArgCount);
      }

      bool set_variant_arg(asIScriptContext *p_Context, u32 p_Index,
                           const Util::Variant &p_Variant)
      {
        switch (p_Variant.get_type()) {
        case Util::VariantType::Bool:
          return p_Context->SetArgByte(
                     p_Index, static_cast<asBYTE>(
                                  p_Variant.as_bool() ? 1 : 0)) >= 0;
        case Util::VariantType::EnumValue:
          return p_Context->SetArgDWord(
                     p_Index, static_cast<asDWORD>(
                                  p_Variant.get_enum_value())) >= 0;
        case Util::VariantType::StructValue:
          return p_Context->SetArgObject(
                     p_Index,
                     const_cast<void *>(p_Variant.get_data())) >= 0;
        case Util::VariantType::Int32: {
          int32_t l_Value = (int32_t)p_Variant;
          return p_Context->SetArgDWord(
                     p_Index, static_cast<asDWORD>(l_Value)) >= 0;
        }
        case Util::VariantType::UInt32:
          return p_Context->SetArgDWord(
                     p_Index,
                     static_cast<asDWORD>(p_Variant.as_u32())) >= 0;
        case Util::VariantType::UInt64:
          return p_Context->SetArgQWord(
                     p_Index,
                     static_cast<asQWORD>(p_Variant.as_u64())) >= 0;
        case Util::VariantType::Float:
          return p_Context->SetArgFloat(p_Index,
                                        p_Variant.as_float()) >= 0;
        case Util::VariantType::UVector2: {
          Math::UVector2 l_Value = (Math::UVector2)p_Variant;
          return p_Context->SetArgObject(p_Index, &l_Value) >= 0;
        }
        case Util::VariantType::Vector2: {
          Math::Vector2 l_Value = (Math::Vector2)p_Variant;
          return p_Context->SetArgObject(p_Index, &l_Value) >= 0;
        }
        case Util::VariantType::Vector3: {
          Math::Vector3 l_Value = p_Variant.as_vector3();
          return p_Context->SetArgObject(p_Index, &l_Value) >= 0;
        }
        case Util::VariantType::Vector4: {
          Math::Vector4 l_Value = (Math::Vector4)p_Variant;
          return p_Context->SetArgObject(p_Index, &l_Value) >= 0;
        }
        case Util::VariantType::Quaternion: {
          Math::Quaternion l_Value = (Math::Quaternion)p_Variant;
          return p_Context->SetArgObject(p_Index, &l_Value) >= 0;
        }
        case Util::VariantType::Name: {
          Util::Name l_Value = p_Variant.as_name();
          return p_Context->SetArgObject(p_Index, &l_Value) >= 0;
        }
        case Util::VariantType::Handle: {
          Util::Handle l_Value = (Util::Handle)p_Variant.as_u64();
          return p_Context->SetArgObject(p_Index, &l_Value) >= 0;
        }
        case Util::VariantType::String: {
          std::string l_Value = p_Variant.as_string().c_str();
          return p_Context->SetArgObject(p_Index, &l_Value) >= 0;
        }
        default:
          return false;
        }
      }

      bool
      call_function_dynamic(Module p_Module,
                            const Util::String &p_Declaration,
                            const Util::List<Util::Variant> &p_Args)
      {
        asIScriptFunction *l_Function = nullptr;
        asIScriptEngine *l_Engine = nullptr;
        asIScriptContext *l_Context = prepare_function_call(
            p_Module, p_Declaration.c_str(), l_Function, l_Engine);
        if (!l_Context) {
          return false;
        }

        for (uint32_t i = 0; i < p_Args.size(); ++i) {
          if (!set_variant_arg(l_Context, i, p_Args[i])) {
            l_Engine->ReturnContext(l_Context);
            return false;
          }
        }

        const int l_Result = l_Context->Execute();
        l_Engine->ReturnContext(l_Context);

        return l_Result == asEXECUTION_FINISHED;
      }

      void tick_as(const float p_Delta)
      {
        if (!g_Initialized) {
          return;
        }

        for (u32 i = 0; i < Module::living_count(); ++i) {
          Module i_Module = Module::living_instances()[i];
          if (!i_Module.get_as_module()) {
            continue;
          }
          call_ticking_functions(i_Module);
        }
      }

      void register_function(const FunctionInfo &p_FunctionInfo)
      {
        int r = g_Engine->SetDefaultNamespace(
            p_FunctionInfo.bind_namespace.c_str());
        LOW_ASSERT(r >= 0, "Failed to set namespace");

        FunctionPtr l_AsFuncPtr =
            reinterpret_cast<FunctionPtr>(p_FunctionInfo.ptr);

        Util::StringBuilder l_SignatureBuilder;
        produce_as_function_signature(l_SignatureBuilder,
                                      p_FunctionInfo);

        LOW_LOG_DEBUG << "Registering AS function '"
                      << p_FunctionInfo.bind_namespace
                      << "::" << l_SignatureBuilder.get().c_str()
                      << "'" << LOW_LOG_END;

        r = g_Engine->RegisterGlobalFunction(
            l_SignatureBuilder.get().c_str(), asFUNCTION(l_AsFuncPtr),
            asCALL_CDECL);
        LOW_ASSERT(r >= 0, "Failed to register function.");

        g_RegisteredFunctions.push_back(p_FunctionInfo);

        r = g_Engine->SetDefaultNamespace("");
        LOW_ASSERT(r >= 0, "Failed to reset namespace");
      }
      void register_enum(const EnumInfo &p_EnumInfo)
      {
        int r = g_Engine->SetDefaultNamespace(
            p_EnumInfo.bind_namespace.c_str());
        LOW_ASSERT(r >= 0, "Failed to set namespace");

        const char *l_BindName = p_EnumInfo.bind_name.c_str();

        r = g_Engine->RegisterEnum(l_BindName);
        LOW_ASSERT(r >= 0, "Failed to register enum");

        Util::RTTI::EnumInfo &l_RttiInfo =
            Util::get_enum_info(p_EnumInfo.identifier);
        for (const auto &i_Entry : l_RttiInfo.entries) {
          r = g_Engine->RegisterEnumValue(
              l_BindName, i_Entry.name.c_str(),
              static_cast<int>(i_Entry.value));
          LOW_ASSERT(r >= 0, "Failed to register enum value");
        }

        Util::StringBuilder l_Sig;

        l_Sig.append("Name ")
            .append(l_BindName)
            .append("_name(")
            .append(l_BindName)
            .append(" value)");
        r = g_Engine->RegisterGlobalFunction(
            l_Sig.get().c_str(),
            asFUNCTION(p_EnumInfo.entry_name_ptr), asCALL_CDECL);
        LOW_ASSERT(r >= 0, "Failed to register enum entry_name");

        l_Sig = Util::StringBuilder();
        l_Sig.append(l_BindName)
            .append(" ")
            .append(l_BindName)
            .append("_value(Name name)");
        r = g_Engine->RegisterGlobalFunction(
            l_Sig.get().c_str(),
            asFUNCTION(p_EnumInfo.entry_value_ptr), asCALL_CDECL);
        LOW_ASSERT(r >= 0, "Failed to register enum entry_value");

        g_RegisteredEnums.push_back(p_EnumInfo);

        r = g_Engine->SetDefaultNamespace("");
        LOW_ASSERT(r >= 0, "Failed to reset namespace");
      }
      void register_struct(const StructInfo &p_StructInfo)
      {
        int r = g_Engine->SetDefaultNamespace(
            p_StructInfo.bind_namespace.c_str());
        LOW_ASSERT(r >= 0, "Failed to set namespace");

        const char *l_BindName = p_StructInfo.bind_name.c_str();

        Util::RTTI::StructInfo &l_RttiInfo =
            Util::get_struct_info(p_StructInfo.identifier);

        r = g_Engine->RegisterObjectType(
            l_BindName, static_cast<int>(l_RttiInfo.size),
            asOBJ_VALUE | asOBJ_APP_CLASS_CDAK);
        LOW_ASSERT(r >= 0, "Failed to register struct type");

        r = g_Engine->RegisterObjectBehaviour(
            l_BindName, asBEHAVE_CONSTRUCT, "void f()",
            asFUNCTION(p_StructInfo.default_constructor),
            asCALL_CDECL_OBJLAST);
        LOW_ASSERT(r >= 0, "Failed to register struct default ctor");

        Util::StringBuilder l_CopySig;
        l_CopySig.append("void f(const ")
            .append(l_BindName)
            .append(" &in)");
        r = g_Engine->RegisterObjectBehaviour(
            l_BindName, asBEHAVE_CONSTRUCT, l_CopySig.get().c_str(),
            asFUNCTION(p_StructInfo.copy_constructor),
            asCALL_CDECL_OBJLAST);
        LOW_ASSERT(r >= 0, "Failed to register struct copy ctor");

        r = g_Engine->RegisterObjectBehaviour(
            l_BindName, asBEHAVE_DESTRUCT, "void f()",
            asFUNCTION(p_StructInfo.destructor),
            asCALL_CDECL_OBJLAST);
        LOW_ASSERT(r >= 0, "Failed to register struct destructor");

        Util::StringBuilder l_AssignSig;
        l_AssignSig.append(l_BindName)
            .append(" &opAssign(const ")
            .append(l_BindName)
            .append(" &in)");
        r = g_Engine->RegisterObjectMethod(
            l_BindName, l_AssignSig.get().c_str(),
            asFUNCTION(p_StructInfo.assign), asCALL_CDECL_OBJLAST);
        LOW_ASSERT(r >= 0, "Failed to register struct assignment");

        for (const Util::RTTI::StructFieldInfo &i_Field :
             l_RttiInfo.fields) {
          if (i_Field.as_type.empty())
            continue;
          if (i_Field.scripting_getter) {
            const Util::String &l_GetType =
                i_Field.scripting_get_type.empty()
                    ? i_Field.as_type
                    : i_Field.scripting_get_type;
            Util::StringBuilder l_GetDecl;
            l_GetDecl.append(l_GetType)
                .append(" get_")
                .append(i_Field.name)
                .append("() const property");
            r = g_Engine->RegisterObjectMethod(
                l_BindName, l_GetDecl.get().c_str(),
                asFUNCTION(i_Field.scripting_getter),
                asCALL_CDECL_OBJFIRST);
            LOW_ASSERT(r >= 0,
                       "Failed to register struct property getter");
          }

          if (i_Field.scripting_setter) {
            const Util::String &l_SetType =
                i_Field.scripting_set_type.empty()
                    ? i_Field.as_type
                    : i_Field.scripting_set_type;
            Util::StringBuilder l_SetDecl;
            l_SetDecl.append("void set_")
                .append(i_Field.name)
                .append("(")
                .append(l_SetType)
                .append(") property");
            r = g_Engine->RegisterObjectMethod(
                l_BindName, l_SetDecl.get().c_str(),
                asFUNCTION(i_Field.scripting_setter),
                asCALL_CDECL_OBJFIRST);
            LOW_ASSERT(r >= 0,
                       "Failed to register struct property setter");
          }

          if (!i_Field.scripting_getter &&
              !i_Field.scripting_setter) {
            Util::StringBuilder l_PropDecl;
            l_PropDecl.append(i_Field.as_type)
                .append(" ")
                .append(i_Field.name);
            r = g_Engine->RegisterObjectProperty(
                l_BindName, l_PropDecl.get().c_str(),
                static_cast<int>(i_Field.offset));
            LOW_ASSERT(r >= 0, "Failed to register struct property");
          }
        }

        g_RegisteredStructs.push_back(p_StructInfo);

        r = g_Engine->SetDefaultNamespace("");
        LOW_ASSERT(r >= 0, "Failed to reset namespace");
      }

      void
      register_handle_type(const HandleTypeInfo &p_HandleTypeInfo)
      {
        g_RegisteredHandleTypes.push_back(p_HandleTypeInfo);
      }

      const Util::List<HandleTypeInfo> &get_registered_handle_types()
      {
        return g_RegisteredHandleTypes;
      }

      bool
      find_registered_handle_type(const Util::String &p_Namespace,
                                  const Util::String &p_Name,
                                  Util::TypeIdentifier &p_Identifier)
      {
        for (const HandleTypeInfo &i_Info : g_RegisteredHandleTypes) {
          if (i_Info.bind_namespace == p_Namespace &&
              p_Name == i_Info.bind_name.c_str()) {
            p_Identifier = i_Info.identifier;
            return true;
          }
        }
        return false;
      }

      const Util::List<FunctionInfo> &
      get_registered_global_functions()
      {
        return g_RegisteredFunctions;
      }

      const Util::List<StructInfo> &get_registered_structs()
      {
        return g_RegisteredStructs;
      }

      const StructInfo &find_registered_struct_checked(
          Util::TypeIdentifier p_Identifier)
      {
        for (const StructInfo &i_Struct : g_RegisteredStructs) {
          if ((u64)i_Struct.identifier == (u64)p_Identifier) {
            return i_Struct;
          }
        }
        _LOW_ASSERT(false);
        return g_RegisteredStructs[0];
      }

      const Util::List<EnumInfo> &get_registered_enums()
      {
        return g_RegisteredEnums;
      }

      const EnumInfo &
      find_registered_enum_checked(Util::TypeIdentifier p_Identifier)
      {
        for (const EnumInfo &i_Enum : g_RegisteredEnums) {
          if ((u64)i_Enum.identifier == (u64)p_Identifier) {
            return i_Enum;
          }
        }
        _LOW_ASSERT(false);
        return g_RegisteredEnums[0];
      }

      const FunctionInfo &find_registered_global_function_checked(
          const Util::String &p_Namespace, const Util::Name p_Name)
      {
        for (const FunctionInfo &i_Function : g_RegisteredFunctions) {
          if (i_Function.bind_namespace == p_Namespace &&
              i_Function.bind_name == p_Name) {
            return i_Function;
          }
        }
        _LOW_ASSERT(false);
        return g_RegisteredFunctions[0];
      }

      const FunctionInfo &find_registered_global_function_checked(
          const Util::String &p_Name)
      {
        for (const FunctionInfo &i_Function : g_RegisteredFunctions) {
          Util::String i_FunctionName = i_Function.bind_namespace;
          if (!i_Function.bind_namespace.empty()) {
            i_FunctionName += "::";
          }
          i_FunctionName += i_Function.bind_name.c_str();

          if (i_FunctionName == p_Name) {
            return i_Function;
          }
        }
        _LOW_ASSERT(false);
        return g_RegisteredFunctions[0];
      }

      void
      register_scripting_callback(Util::Function<void()> p_Callback)
      {
        g_ScriptingCallbacks.push_back(p_Callback);
      }

      void initialize()
      {
        GameplaySystemScripting::initialize();
        UiControllerScripting::initialize();

        ScriptAsset::initialize();
        Scripting::initialize_as();
      }
    } // namespace Scripting
  }   // namespace Core
} // namespace Low
