#include "LowCoreDelegateSignature.h"

namespace Low {
  namespace Core {
    static u32 canonical_type(const u32 p_Type)
    {
      if (p_Type == Util::RTTI::PropertyType::COLORRGB) {
        return Util::RTTI::PropertyType::VECTOR3;
      }
      if (p_Type == Util::RTTI::PropertyType::COLOR) {
        return Util::RTTI::PropertyType::VECTOR4;
      }
      return p_Type;
    }

    static bool has_identity(const u32 p_Type)
    {
      return p_Type == Util::RTTI::PropertyType::HANDLE ||
             p_Type == Util::RTTI::PropertyType::STRUCT ||
             p_Type == Util::RTTI::PropertyType::ENUM;
    }

    static const char *type_name(const u32 p_Type)
    {
      switch (p_Type) {
      case Util::RTTI::PropertyType::VOID:
        return "void";
      case Util::RTTI::PropertyType::BOOL:
        return "bool";
      case Util::RTTI::PropertyType::INT:
        return "int";
      case Util::RTTI::PropertyType::UINT8:
        return "uint8";
      case Util::RTTI::PropertyType::UINT16:
        return "uint16";
      case Util::RTTI::PropertyType::UINT32:
        return "uint";
      case Util::RTTI::PropertyType::UINT64:
        return "uint64";
      case Util::RTTI::PropertyType::FLOAT:
        return "float";
      case Util::RTTI::PropertyType::STRING:
        return "string";
      case Util::RTTI::PropertyType::NAME:
        return "Name";
      case Util::RTTI::PropertyType::HANDLE:
        return "Handle";
      case Util::RTTI::PropertyType::VECTOR2:
        return "Vector2";
      case Util::RTTI::PropertyType::VECTOR3:
        return "Vector3";
      case Util::RTTI::PropertyType::VECTOR4:
        return "Vector4";
      case Util::RTTI::PropertyType::QUATERNION:
        return "Quaternion";
      case Util::RTTI::PropertyType::COLOR:
        return "Color";
      case Util::RTTI::PropertyType::COLORRGB:
        return "ColorRGB";
      case Util::RTTI::PropertyType::SHAPE:
        return "Shape";
      case Util::RTTI::PropertyType::ENUM:
        return "Enum";
      case Util::RTTI::PropertyType::STRUCT:
        return "Struct";
      default:
        return "?";
      }
    }

    bool DelegateType::is_valid() const
    {
      return type != Util::RTTI::PropertyType::UNKNOWN;
    }

    bool DelegateType::is_compatible_with(
        const DelegateType &p_Other) const
    {
      if (!is_valid() || !p_Other.is_valid()) {
        return false;
      }

      if (container != p_Other.container) {
        return false;
      }

      if (canonical_type(type) != canonical_type(p_Other.type)) {
        return false;
      }

      if (has_identity(type)) {
        // Strict: an untyped Handle (empty identity) only matches
        // another untyped Handle, a concrete handle, struct or enum
        // only matches the very same one.
        return static_cast<u64>(identity) ==
               static_cast<u64>(p_Other.identity);
      }

      return true;
    }

    Util::String DelegateType::to_string() const
    {
      Util::String l_Result = type_name(type);

      if (has_identity(type) && static_cast<u64>(identity) != 0) {
        l_Result += "(";
        l_Result += identity.operator Util::String();
        l_Result += ")";
      }

      if (container == Util::RTTI::ContainerType::LIST) {
        return "List<" + l_Result + ">";
      }
      if (container == Util::RTTI::ContainerType::SET) {
        return "Set<" + l_Result + ">";
      }

      return l_Result;
    }

    bool DelegateSignature::is_valid() const
    {
      if (!return_type.is_valid()) {
        return false;
      }

      for (const DelegateType &i_Parameter : parameters) {
        if (!i_Parameter.is_valid()) {
          return false;
        }
      }

      return true;
    }

    bool DelegateSignature::is_compatible_with(
        const DelegateSignature &p_Other) const
    {
      if (parameters.size() != p_Other.parameters.size()) {
        return false;
      }

      if (!return_type.is_compatible_with(p_Other.return_type)) {
        return false;
      }

      for (size_t i = 0; i < parameters.size(); ++i) {
        if (!parameters[i].is_compatible_with(
                p_Other.parameters[i])) {
          return false;
        }
      }

      return true;
    }

    Util::String DelegateSignature::to_string() const
    {
      Util::String l_Result = return_type.to_string();
      l_Result += "(";

      for (size_t i = 0; i < parameters.size(); ++i) {
        if (i > 0) {
          l_Result += ", ";
        }
        l_Result += parameters[i].to_string();
      }

      l_Result += ")";
      return l_Result;
    }

  } // namespace Core
} // namespace Low
