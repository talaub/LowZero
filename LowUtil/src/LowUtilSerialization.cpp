#include "LowUtilSerialization.h"

#include "LowMath.h"
#include "LowUtilAssert.h"
#include "LowUtilLogger.h"
#include "LowUtilYaml.h"
#include "LowUtilVariant.h"
#include "LowUtilHandle.h"

#include <filesystem>

namespace Low {
  namespace Util {
    namespace Serial {
      namespace {
        bool scalar_to_variant(const Node::Scalar &p_Scalar,
                               Variant &p_Variant)
        {
          if (std::holds_alternative<bool>(p_Scalar.value)) {
            p_Variant = std::get<bool>(p_Scalar.value);
            return true;
          }
          if (std::holds_alternative<float>(p_Scalar.value)) {
            p_Variant = std::get<float>(p_Scalar.value);
            return true;
          }
          if (std::holds_alternative<u64>(p_Scalar.value)) {
            p_Variant = std::get<u64>(p_Scalar.value);
            return true;
          }
          if (std::holds_alternative<i64>(p_Scalar.value)) {
            const i64 l_Value = std::get<i64>(p_Scalar.value);
            if (l_Value >= LOW_INT_MIN && l_Value <= LOW_INT_MAX) {
              p_Variant = static_cast<i32>(l_Value);
            } else if (l_Value >= 0) {
              p_Variant = static_cast<u64>(l_Value);
            } else {
              return false;
            }
            return true;
          }
          if (std::holds_alternative<String>(p_Scalar.value)) {
            p_Variant = std::get<String>(p_Scalar.value);
            return true;
          }

          return false;
        }

        bool has_field(const Node &p_Node, const char *p_Field)
        {
          return p_Node.find(p_Field) != nullptr;
        }

        bool only_has_fields(const Node &p_Node,
                             const char **p_Fields,
                             const u32 p_FieldCount)
        {
          if (!p_Node.is_dict() || p_Node.size() != p_FieldCount) {
            return false;
          }

          for (u32 i = 0; i < p_FieldCount; ++i) {
            if (!has_field(p_Node, p_Fields[i])) {
              return false;
            }
          }

          return true;
        }

        bool is_quaternion(const Math::Vector4 &p_Value)
        {
          const float l_MagnitudeSquared =
              (p_Value.x * p_Value.x) + (p_Value.y * p_Value.y) +
              (p_Value.z * p_Value.z) + (p_Value.w * p_Value.w);

          return Math::Util::abs(l_MagnitudeSquared - 1.0f) <= 0.001f;
        }

        bool vector_node_to_variant(const Node &p_Node,
                                    Variant &p_Variant)
        {
          if (p_Node.is_seq()) {
            if (p_Node.size() == 2) {
              p_Variant = p_Node.as<Math::Vector2>();
              return true;
            }
            if (p_Node.size() == 3) {
              p_Variant = p_Node.as<Math::Vector3>();
              return true;
            }
            if (p_Node.size() == 4) {
              Math::Vector4 l_Value;
              l_Value.x = p_Node[0].as<float>();
              l_Value.y = p_Node[1].as<float>();
              l_Value.z = p_Node[2].as<float>();
              l_Value.w = p_Node[3].as<float>();
              p_Variant = l_Value;
              return true;
            }

            return false;
          }

          if (!p_Node.is_dict()) {
            return false;
          }

          const char *l_Vector2Fields[] = {"x", "y"};
          if (only_has_fields(p_Node, l_Vector2Fields, 2)) {
            p_Variant = p_Node.as<Math::Vector2>();
            return true;
          }

          const char *l_Vector3Fields[] = {"x", "y", "z"};
          if (only_has_fields(p_Node, l_Vector3Fields, 3)) {
            p_Variant = p_Node.as<Math::Vector3>();
            return true;
          }

          const char *l_Vector4Fields[] = {"x", "y", "z", "w"};
          if (only_has_fields(p_Node, l_Vector4Fields, 4)) {
            Math::Vector4 l_Value = p_Node.as<Math::Vector4>();
            if (is_quaternion(l_Value)) {
              p_Variant = Math::Quaternion(l_Value.w, l_Value.x,
                                           l_Value.y, l_Value.z);
            } else {
              p_Variant = l_Value;
            }
            return true;
          }

          return false;
        }
      } // namespace

      Node load_yaml_file(const char *p_Path)
      {
        Yaml::Node l_YamlNode = Yaml::load_file(p_Path);
        Node l_Node;
        l_Node = l_YamlNode;
        return l_Node;
      }

      void write_yaml_file(const char *p_Path, Node &p_Node)
      {
        const std::filesystem::path l_ParentPath =
            std::filesystem::path(p_Path).parent_path();
        if (!l_ParentPath.empty()) {
          std::filesystem::create_directories(l_ParentPath);
        }

        Yaml::Node l_YamlNode;
        l_YamlNode = p_Node;
        Yaml::write_file(p_Path, l_YamlNode);
      }

      static const char *variant_type_name(const VariantType p_Type)
      {
        switch (p_Type) {
        case VariantType::Bool:
          return "Bool";
        case VariantType::Int32:
          return "Int32";
        case VariantType::UInt32:
          return "UInt32";
        case VariantType::UInt64:
          return "UInt64";
        case VariantType::Float:
          return "Float";
        case VariantType::UVector2:
          return "UVector2";
        case VariantType::Vector2:
          return "Vector2";
        case VariantType::Vector3:
          return "Vector3";
        case VariantType::Vector4:
          return "Vector4";
        case VariantType::Quaternion:
          return "Quaternion";
        case VariantType::Name:
          return "Name";
        case VariantType::Handle:
          return "Handle";
        case VariantType::String:
          return "String";
        case VariantType::EnumValue:
          return "Enum";
        case VariantType::StructValue:
          return "Struct";
        case VariantType::ListValue:
          return "List";
        }

        return "Int32";
      }

      static VariantType variant_type_from_name(const String &p_Name)
      {
        for (int i = static_cast<int>(VariantType::Bool);
             i <= static_cast<int>(VariantType::ListValue); ++i) {
          const VariantType i_Type = static_cast<VariantType>(i);
          if (p_Name == variant_type_name(i_Type)) {
            return i_Type;
          }
        }

        LOW_ASSERT(false, "Unknown variant type name");
        return VariantType::Int32;
      }

      void serialize_variant(Node &p_Node, Variant p_Variant)
      {
        if (p_Variant.get_type() == VariantType::Bool) {
          p_Node["type"] = "Bool";
          p_Node["value"] = p_Variant.as_bool();
        } else if (p_Variant.get_type() == VariantType::Int32) {
          p_Node["type"] = "Int32";
          p_Node["value"] = static_cast<int32_t>(p_Variant);
        } else if (p_Variant.get_type() == VariantType::UInt32) {
          p_Node["type"] = "UInt32";
          p_Node["value"] = p_Variant.as_u32();
        } else if (p_Variant.get_type() == VariantType::UInt64) {
          p_Node["type"] = "UInt64";
          p_Node["value"] = p_Variant.as_u64();
        } else if (p_Variant.get_type() == VariantType::Float) {
          p_Node["type"] = "Float";
          p_Node["value"] = p_Variant.as_float();
        } else if (p_Variant.get_type() == VariantType::UVector2) {
          p_Node["type"] = "UVector2";
          p_Node["value"] = static_cast<Math::UVector2>(p_Variant);
        } else if (p_Variant.get_type() == VariantType::Vector2) {
          p_Node["type"] = "Vector2";
          p_Node["value"] = static_cast<Math::Vector2>(p_Variant);
        } else if (p_Variant.get_type() == VariantType::Vector3) {
          p_Node["type"] = "Vector3";
          p_Node["value"] = p_Variant.as_vector3();
        } else if (p_Variant.get_type() == VariantType::Vector4) {
          p_Node["type"] = "Vector4";
          p_Node["value"] = static_cast<Math::Vector4>(p_Variant);
        } else if (p_Variant.get_type() == VariantType::Quaternion) {
          p_Node["type"] = "Quaternion";
          p_Node["value"] = static_cast<Math::Quaternion>(p_Variant);
        } else if (p_Variant.get_type() == VariantType::Name) {
          p_Node["type"] = "Name";
          p_Node["value"] = p_Variant.as_name();
        } else if (p_Variant.get_type() == VariantType::String) {
          p_Node["type"] = "String";
          p_Node["value"] = p_Variant.as_string();
        } else if (p_Variant.get_type() == VariantType::EnumValue) {
          p_Node["type"] = "Enum";
          const TypeIdentifier l_Identifier =
              p_Variant.get_identity();
          if (static_cast<u64>(l_Identifier) != 0) {
            p_Node["identifier"] =
                l_Identifier.operator String().c_str();
            p_Node["value"] = get_enum_info(l_Identifier)
                                  .entry_name(static_cast<u8>(
                                      p_Variant.get_enum_value()))
                                  .c_str();
          } else {
            p_Node["value"] = p_Variant.get_enum_value();
          }
        } else if (p_Variant.get_type() == VariantType::StructValue) {
          const TypeIdentifier l_Identifier =
              p_Variant.get_identity();
          p_Node["type"] = "Struct";
          p_Node["identifier"] =
              l_Identifier.operator String().c_str();
          get_struct_info(l_Identifier)
              .serialize(p_Node["value"], p_Variant.get_data());
        } else if (p_Variant.get_type() == VariantType::ListValue) {
          p_Node["type"] = "List";
          p_Node["element_type"] =
              variant_type_name(p_Variant.get_list_element_type());
          const TypeIdentifier l_ElementIdentity =
              p_Variant.get_list_element_identity();
          if (static_cast<u64>(l_ElementIdentity) != 0) {
            p_Node["element_identifier"] =
                l_ElementIdentity.operator String().c_str();
          }

          Node &l_Items = p_Node["value"];
          l_Items.ensure_seq();
          for (const Variant &i_Item : p_Variant.get_list()) {
            Node i_ItemNode;
            serialize_variant(i_ItemNode, i_Item);
            l_Items.push_back(i_ItemNode);
          }
        } else if (p_Variant.get_type() == VariantType::Handle) {
          Handle l_Handle = p_Variant.as_u64();
          if (l_Handle.is_registered_type()) {
            RTTI::TypeInfo &l_TypeInfo =
                Handle::get_type_info(l_Handle.get_type());
            LOW_ASSERT(l_TypeInfo.properties.find(N(unique_id)) !=
                           l_TypeInfo.properties.end(),
                       "Can only serialize handle variant where the "
                       "handle has a "
                       "unique_id");

            p_Node["type"] = "Handle";
            UniqueId l_UniqueId;
            l_TypeInfo.properties[N(unique_id)].get(l_Handle,
                                                    &l_UniqueId);
            p_Node["value"] = l_UniqueId;
          }
        } else {
          LOW_ASSERT(false, "Cannot serialize variant of this type");
        }
      }

      void serialize_enum(Node &p_Node, u16 p_EnumId, u8 p_EnumValue)
      {
        RTTI::EnumInfo &l_EnumInfo = Util::get_enum_info(p_EnumId);
        if (l_EnumInfo.identifier.name.m_Index != 0) {
          p_Node["enum_identifier"] =
              ((Util::String)l_EnumInfo.identifier).c_str();
        }
        p_Node["enum_value"] =
            l_EnumInfo.entry_name(p_EnumValue).c_str();
      }

      void serialize_handle(Node &p_Node, Handle p_Handle)
      {
        if (!p_Handle.is_registered_type()) {
          p_Node = false;
          return;
        }

        RTTI::TypeInfo &l_TypeInfo =
            Handle::get_type_info(p_Handle.get_type());
        if (l_TypeInfo.properties.find(N(unique_id)) !=
            l_TypeInfo.properties.end()) {
          // Type has unique id
          UniqueId l_UniqueId;
          l_TypeInfo.properties[N(unique_id)].get(p_Handle,
                                                  &l_UniqueId);

          p_Node["uniqueid"] = l_UniqueId;
        } else if (l_TypeInfo.properties.find(N(name)) !=
                   l_TypeInfo.properties.end()) {
          p_Node["typeid"] = l_TypeInfo.typeId;
          p_Node["name"] =
              ((Name *)l_TypeInfo.properties[N(name)].get_return(
                   p_Handle))
                  ->c_str();
        } else {
          LOW_ASSERT(false, "The type does not have sufficient "
                            "information to be serialized properly");
        }
      }

      Handle deserialize_handle(Node &p_Node)
      {
        if (!p_Node.is_dict()) {
          return 0ull;
        }
        if (p_Node["uniqueid"]) {
          return find_handle_by_unique_id(
              p_Node["uniqueid"].as<u64>());
        } else if (p_Node["name"]) {
          u16 l_TypeId = p_Node["typeid"].as<u16>();

          if (Handle::is_registered_type(l_TypeId)) {
            RTTI::TypeInfo &l_TypeInfo =
                Handle::get_type_info(l_TypeId);

            if (l_TypeInfo.find_by_name) {
              return l_TypeInfo.find_by_name(
                  p_Node["name"].as<Name>());
            }
          }
        }

        return 0ull;
      }

      Variant deserialize_variant(Node &p_Node)
      {
        if (p_Node["type"].as<String>() == "Bool") {
          return Variant(p_Node["value"].as<bool>());
        }
        if (p_Node["type"].as<String>() == "Int32") {
          return Variant(p_Node["value"].as<int>());
        }
        if (p_Node["type"].as<String>() == "UInt32") {
          return Variant(p_Node["value"].as<uint32_t>());
        }
        if (p_Node["type"].as<String>() == "UInt64") {
          return Variant(p_Node["value"].as<uint64_t>());
        }
        if (p_Node["type"].as<String>() == "Float") {
          return Variant(p_Node["value"].as<float>());
        }
        if (p_Node["type"].as<String>() == "UVector2") {
          return Variant(p_Node["value"].as<Math::UVector2>());
        }
        if (p_Node["type"].as<String>() == "Vector2") {
          return Variant(p_Node["value"].as<Math::Vector2>());
        }
        if (p_Node["type"].as<String>() == "Vector3") {
          return Variant(p_Node["value"].as<Math::Vector3>());
        }
        if (p_Node["type"].as<String>() == "Vector4") {
          return Variant(p_Node["value"].as<Math::Vector4>());
        }
        if (p_Node["type"].as<String>() == "Quaternion") {
          return Variant(p_Node["value"].as<Math::Quaternion>());
        }
        if (p_Node["type"].as<String>() == "Name") {
          return Variant(p_Node["value"].as<Name>());
        }
        if (p_Node["type"].as<String>() == "String") {
          return Variant(p_Node["value"].as<String>());
        }
        if (p_Node["type"].as<String>() == "Handle") {
          return Variant::from_handle(find_handle_by_unique_id(
              p_Node["value"].as<uint64_t>()));
        }
        if (p_Node["type"].as<String>() == "Enum") {
          if (p_Node["identifier"]) {
            const TypeIdentifier l_Identifier =
                TypeIdentifier::from_string(
                    p_Node["identifier"].as<String>());
            return Variant::make_enum(
                l_Identifier,
                get_enum_info(l_Identifier)
                    .entry_value(p_Node["value"].as<Name>()));
          }
          return Variant::make_enum(TypeIdentifier(),
                                    p_Node["value"].as<int>());
        }
        if (p_Node["type"].as<String>() == "Struct") {
          const TypeIdentifier l_Identifier =
              TypeIdentifier::from_string(
                  p_Node["identifier"].as<String>());
          LOW_ASSERT(is_struct_registered(l_Identifier),
                     "Cannot deserialize variant of unknown struct");

          RTTI::StructInfo &l_Info = get_struct_info(l_Identifier);
          void *l_Memory = ::operator new(l_Info.size);
          l_Info.default_construct(l_Memory);
          l_Info.deserialize(p_Node["value"], l_Memory);

          Variant l_Variant =
              Variant::make_struct(l_Identifier, l_Memory);

          l_Info.destruct(l_Memory);
          ::operator delete(l_Memory);
          return l_Variant;
        }
        if (p_Node["type"].as<String>() == "List") {
          TypeIdentifier l_ElementIdentity;
          if (p_Node["element_identifier"]) {
            l_ElementIdentity = TypeIdentifier::from_string(
                p_Node["element_identifier"].as<String>());
          }

          Variant l_Variant = Variant::make_list(
              variant_type_from_name(
                  p_Node["element_type"].as<String>()),
              l_ElementIdentity);

          Node &l_Items = p_Node["value"];
          for (std::size_t i = 0; i < l_Items.size(); ++i) {
            l_Variant.get_list().push_back(
                deserialize_variant(l_Items[i]));
          }
          return l_Variant;
        }

        LOW_ASSERT(false,
                   "Could not deserialize variant. Unknown type");
        return Variant(0);
      }

      bool node_to_variant(const Node &p_Node, Variant &p_Variant)
      {
        if (const Node::Scalar *l_Scalar =
                std::get_if<Node::Scalar>(&p_Node.data)) {
          return scalar_to_variant(*l_Scalar, p_Variant);
        }

        return vector_node_to_variant(p_Node, p_Variant);
      }

      Variant node_to_variant(const Node &p_Node)
      {
        Variant l_Variant;
        LOW_ASSERT(node_to_variant(p_Node, l_Variant),
                   "Could not convert node to variant");
        return l_Variant;
      }

      u8 deserialize_enum(Node &p_Node)
      {
        RTTI::EnumInfo *l_EnumInfo = nullptr;

        if (p_Node["enum_identifier"]) {
          TypeIdentifier l_Identifier = TypeIdentifier::from_string(
              p_Node["enum_identifier"].as<String>());
          l_EnumInfo = &get_enum_info(l_Identifier);
        }

        return l_EnumInfo->entry_value(
            p_Node["enum_value"].as<Name>());
      }
      template <typename T>
      static void serialize_scalar_list(Node &p_Node,
                                        void *p_FieldPtr)
      {
        auto &l_List = *static_cast<List<T> *>(p_FieldPtr);
        p_Node.ensure_seq();
        for (const T &i_Value : l_List) {
          p_Node.push_back(i_Value);
        }
      }

      template <typename T>
      static void deserialize_scalar_list(Node &p_Node,
                                          void *p_FieldPtr)
      {
        auto &l_List = *static_cast<List<T> *>(p_FieldPtr);
        l_List.clear();
        l_List.reserve(p_Node.size());
        for (std::size_t i = 0; i < p_Node.size(); ++i) {
          l_List.push_back(p_Node[i].as<T>());
        }
      }

      static void
      serialize_list_field(Node &p_Node,
                           const RTTI::StructFieldInfo &p_Field,
                           void *l_FieldPtr)
      {
        switch (p_Field.type) {
        case RTTI::PropertyType::FLOAT:
          serialize_scalar_list<float>(p_Node, l_FieldPtr);
          break;
        case RTTI::PropertyType::BOOL:
          serialize_scalar_list<bool>(p_Node, l_FieldPtr);
          break;
        case RTTI::PropertyType::INT:
          serialize_scalar_list<int>(p_Node, l_FieldPtr);
          break;
        case RTTI::PropertyType::UINT8:
          serialize_scalar_list<u8>(p_Node, l_FieldPtr);
          break;
        case RTTI::PropertyType::UINT16:
          serialize_scalar_list<u16>(p_Node, l_FieldPtr);
          break;
        case RTTI::PropertyType::UINT32:
          serialize_scalar_list<u32>(p_Node, l_FieldPtr);
          break;
        case RTTI::PropertyType::UINT64:
          serialize_scalar_list<u64>(p_Node, l_FieldPtr);
          break;
        case RTTI::PropertyType::NAME:
          serialize_scalar_list<Name>(p_Node, l_FieldPtr);
          break;
        case RTTI::PropertyType::STRING:
          serialize_scalar_list<String>(p_Node, l_FieldPtr);
          break;
        case RTTI::PropertyType::VECTOR2:
          serialize_scalar_list<Math::Vector2>(p_Node, l_FieldPtr);
          break;
        case RTTI::PropertyType::VECTOR3:
          serialize_scalar_list<Math::Vector3>(p_Node, l_FieldPtr);
          break;
        case RTTI::PropertyType::VECTOR4:
          serialize_scalar_list<Math::Vector4>(p_Node, l_FieldPtr);
          break;
        case RTTI::PropertyType::QUATERNION:
          serialize_scalar_list<Math::Quaternion>(p_Node, l_FieldPtr);
          break;
        case RTTI::PropertyType::HANDLE: {
          auto &l_List = *static_cast<List<Handle> *>(l_FieldPtr);
          p_Node.ensure_seq();
          for (Handle &i_Handle : l_List) {
            Node l_Entry;
            serialize_handle(l_Entry, i_Handle);
            p_Node.push_back(l_Entry);
          }
          break;
        }
        case RTTI::PropertyType::ENUM: {
          auto &l_List = *static_cast<List<u8> *>(l_FieldPtr);
          u16 l_EnumId = get_enum_id(p_Field.referenced_type);
          p_Node.ensure_seq();
          for (u8 i_Value : l_List) {
            Node l_Entry;
            serialize_enum(l_Entry, l_EnumId, i_Value);
            p_Node.push_back(l_Entry);
          }
          break;
        }
        default:
          break;
        }
      }

      static void
      deserialize_list_field(Node &p_Node,
                             const RTTI::StructFieldInfo &p_Field,
                             void *l_FieldPtr)
      {
        switch (p_Field.type) {
        case RTTI::PropertyType::FLOAT:
          deserialize_scalar_list<float>(p_Node, l_FieldPtr);
          break;
        case RTTI::PropertyType::BOOL:
          deserialize_scalar_list<bool>(p_Node, l_FieldPtr);
          break;
        case RTTI::PropertyType::INT:
          deserialize_scalar_list<int>(p_Node, l_FieldPtr);
          break;
        case RTTI::PropertyType::UINT8:
          deserialize_scalar_list<u8>(p_Node, l_FieldPtr);
          break;
        case RTTI::PropertyType::UINT16:
          deserialize_scalar_list<u16>(p_Node, l_FieldPtr);
          break;
        case RTTI::PropertyType::UINT32:
          deserialize_scalar_list<u32>(p_Node, l_FieldPtr);
          break;
        case RTTI::PropertyType::UINT64:
          deserialize_scalar_list<u64>(p_Node, l_FieldPtr);
          break;
        case RTTI::PropertyType::NAME:
          deserialize_scalar_list<Name>(p_Node, l_FieldPtr);
          break;
        case RTTI::PropertyType::STRING:
          deserialize_scalar_list<String>(p_Node, l_FieldPtr);
          break;
        case RTTI::PropertyType::VECTOR2:
          deserialize_scalar_list<Math::Vector2>(p_Node, l_FieldPtr);
          break;
        case RTTI::PropertyType::VECTOR3:
          deserialize_scalar_list<Math::Vector3>(p_Node, l_FieldPtr);
          break;
        case RTTI::PropertyType::VECTOR4:
          deserialize_scalar_list<Math::Vector4>(p_Node, l_FieldPtr);
          break;
        case RTTI::PropertyType::QUATERNION:
          deserialize_scalar_list<Math::Quaternion>(p_Node,
                                                    l_FieldPtr);
          break;
        case RTTI::PropertyType::HANDLE: {
          auto &l_List = *static_cast<List<Handle> *>(l_FieldPtr);
          l_List.clear();
          l_List.reserve(p_Node.size());
          for (std::size_t i = 0; i < p_Node.size(); ++i) {
            Node l_Entry = p_Node[i];
            l_List.push_back(deserialize_handle(l_Entry));
          }
          break;
        }
        case RTTI::PropertyType::ENUM: {
          auto &l_List = *static_cast<List<u8> *>(l_FieldPtr);
          l_List.clear();
          l_List.reserve(p_Node.size());
          for (std::size_t i = 0; i < p_Node.size(); ++i) {
            Node l_Entry = p_Node[i];
            l_List.push_back(deserialize_enum(l_Entry));
          }
          break;
        }
        default:
          break;
        }
      }

      static void
      serialize_field(Node &p_Node,
                      const RTTI::StructFieldInfo &p_Field,
                      void *p_Instance)
      {
        void *l_FieldPtr =
            static_cast<char *>(p_Instance) + p_Field.offset;

        if (p_Field.container == RTTI::ContainerType::LIST) {
          serialize_list_field(p_Node, p_Field, l_FieldPtr);
          return;
        }

        switch (p_Field.type) {
        case RTTI::PropertyType::FLOAT:
          p_Node = *static_cast<float *>(l_FieldPtr);
          break;
        case RTTI::PropertyType::BOOL:
          p_Node = *static_cast<bool *>(l_FieldPtr);
          break;
        case RTTI::PropertyType::INT:
          p_Node = *static_cast<int *>(l_FieldPtr);
          break;
        case RTTI::PropertyType::UINT8:
          p_Node = *static_cast<u8 *>(l_FieldPtr);
          break;
        case RTTI::PropertyType::UINT16:
          p_Node = *static_cast<u16 *>(l_FieldPtr);
          break;
        case RTTI::PropertyType::UINT32:
          p_Node = *static_cast<u32 *>(l_FieldPtr);
          break;
        case RTTI::PropertyType::UINT64:
          p_Node = *static_cast<u64 *>(l_FieldPtr);
          break;
        case RTTI::PropertyType::NAME:
          p_Node = *static_cast<Name *>(l_FieldPtr);
          break;
        case RTTI::PropertyType::STRING:
          p_Node = *static_cast<String *>(l_FieldPtr);
          break;
        case RTTI::PropertyType::VECTOR2:
          p_Node = *static_cast<Math::Vector2 *>(l_FieldPtr);
          break;
        case RTTI::PropertyType::VECTOR3:
          p_Node = *static_cast<Math::Vector3 *>(l_FieldPtr);
          break;
        case RTTI::PropertyType::VECTOR4:
          p_Node = *static_cast<Math::Vector4 *>(l_FieldPtr);
          break;
        case RTTI::PropertyType::QUATERNION:
          p_Node = *static_cast<Math::Quaternion *>(l_FieldPtr);
          break;
        case RTTI::PropertyType::HANDLE:
          serialize_handle(p_Node,
                           *static_cast<Handle *>(l_FieldPtr));
          break;
        case RTTI::PropertyType::ENUM:
          serialize_enum(p_Node, get_enum_id(p_Field.referenced_type),
                         *static_cast<u8 *>(l_FieldPtr));
          break;
        case RTTI::PropertyType::STRUCT:
          serialize_struct(p_Node, p_Field.referenced_type,
                           l_FieldPtr);
          break;
        default:
          break;
        }
      }

      static void
      deserialize_field(Node &p_Node,
                        const RTTI::StructFieldInfo &p_Field,
                        void *p_Instance)
      {
        void *l_FieldPtr =
            static_cast<char *>(p_Instance) + p_Field.offset;

        if (p_Field.container == RTTI::ContainerType::LIST) {
          deserialize_list_field(p_Node, p_Field, l_FieldPtr);
          return;
        }

        switch (p_Field.type) {
        case RTTI::PropertyType::FLOAT:
          *static_cast<float *>(l_FieldPtr) = p_Node.as<float>();
          break;
        case RTTI::PropertyType::BOOL:
          *static_cast<bool *>(l_FieldPtr) = p_Node.as<bool>();
          break;
        case RTTI::PropertyType::INT:
          *static_cast<int *>(l_FieldPtr) = p_Node.as<int>();
          break;
        case RTTI::PropertyType::UINT8:
          *static_cast<u8 *>(l_FieldPtr) = p_Node.as<u8>();
          break;
        case RTTI::PropertyType::UINT16:
          *static_cast<u16 *>(l_FieldPtr) = p_Node.as<u16>();
          break;
        case RTTI::PropertyType::UINT32:
          *static_cast<u32 *>(l_FieldPtr) = p_Node.as<u32>();
          break;
        case RTTI::PropertyType::UINT64:
          *static_cast<u64 *>(l_FieldPtr) = p_Node.as<u64>();
          break;
        case RTTI::PropertyType::NAME:
          *static_cast<Name *>(l_FieldPtr) = p_Node.as<Name>();
          break;
        case RTTI::PropertyType::STRING:
          *static_cast<String *>(l_FieldPtr) = p_Node.as<String>();
          break;
        case RTTI::PropertyType::VECTOR2:
          *static_cast<Math::Vector2 *>(l_FieldPtr) =
              p_Node.as<Math::Vector2>();
          break;
        case RTTI::PropertyType::VECTOR3:
          *static_cast<Math::Vector3 *>(l_FieldPtr) =
              p_Node.as<Math::Vector3>();
          break;
        case RTTI::PropertyType::VECTOR4:
          *static_cast<Math::Vector4 *>(l_FieldPtr) =
              p_Node.as<Math::Vector4>();
          break;
        case RTTI::PropertyType::QUATERNION:
          *static_cast<Math::Quaternion *>(l_FieldPtr) =
              p_Node.as<Math::Quaternion>();
          break;
        case RTTI::PropertyType::HANDLE:
          *static_cast<Handle *>(l_FieldPtr) =
              deserialize_handle(p_Node);
          break;
        case RTTI::PropertyType::ENUM:
          *static_cast<u8 *>(l_FieldPtr) = deserialize_enum(p_Node);
          break;
        case RTTI::PropertyType::STRUCT:
          deserialize_struct(p_Node, l_FieldPtr);
          break;
        default:
          break;
        }
      }

      void serialize_struct(Node &p_Node, TypeIdentifier p_Identifier,
                            void *p_Instance)
      {
        RTTI::StructInfo &l_Info = get_struct_info(p_Identifier);

        p_Node["struct_type"] = ((String)l_Info.identifier).c_str();

        Node &l_Fields = p_Node["fields"];
        for (const RTTI::StructFieldInfo &i_Field : l_Info.fields) {
          serialize_field(l_Fields[i_Field.name.c_str()], i_Field,
                          p_Instance);
        }
      }

      void deserialize_struct(Node &p_Node, void *p_Instance)
      {
        LOW_ASSERT(p_Node["struct_type"] && p_Node["fields"],
                   "Node is not a serialized struct");

        TypeIdentifier l_Identifier = TypeIdentifier::from_string(
            p_Node["struct_type"].as<String>());
        RTTI::StructInfo &l_Info = get_struct_info(l_Identifier);

        Node &l_Fields = p_Node["fields"];
        for (const RTTI::StructFieldInfo &i_Field : l_Info.fields) {
          if (l_Fields[i_Field.name.c_str()]) {
            deserialize_field(l_Fields[i_Field.name.c_str()], i_Field,
                              p_Instance);
          }
        }
      }
    } // namespace Serial
  }   // namespace Util
} // namespace Low
