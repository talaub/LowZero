#pragma once

#include "LowCoreApi.h"

#include "LowMath.h"
#include "LowUtilContainers.h"
#include "LowUtilHandle.h"
#include "LowUtilName.h"

#include <type_traits>

namespace Low {
  namespace Core {
    namespace Detail {
      template <typename T>
      inline constexpr bool always_false_v = false;

      template <typename TSignature> struct DelegateSignatureBuilder;

      template <typename T>
      concept HasStructTraits =
          requires { Util::RTTI::StructTraits<T>::identifier(); };

      template <typename T>
      concept HasEnumTraits =
          requires { Util::RTTI::EnumTraits<T>::identifier(); };

      template <typename T> struct DelegateContainerTraits
      {
        static constexpr Util::RTTI::ContainerType::Enum container =
            Util::RTTI::ContainerType::NONE;
        using Element = T;
      };

      template <typename U>
      struct DelegateContainerTraits<Util::List<U>>
      {
        static constexpr Util::RTTI::ContainerType::Enum container =
            Util::RTTI::ContainerType::LIST;
        using Element = U;
      };

      template <typename U>
      struct DelegateContainerTraits<Util::Set<U>>
      {
        static constexpr Util::RTTI::ContainerType::Enum container =
            Util::RTTI::ContainerType::SET;
        using Element = U;
      };
    } // namespace Detail

    struct LOW_CORE_API DelegateType
    {
      u32 type = Util::RTTI::PropertyType::UNKNOWN;
      Util::RTTI::ContainerType::Enum container =
          Util::RTTI::ContainerType::NONE;
      Util::TypeIdentifier identity;

      bool is_valid() const;

      bool is_compatible_with(const DelegateType &p_Other) const;

      Util::String to_string() const;

      // Identifiers are set at runtime, not usable in static init
      template <typename T> static DelegateType of()
      {
        using TPlain = std::remove_cv_t<std::remove_reference_t<T>>;
        using TContainer = Detail::DelegateContainerTraits<TPlain>;
        using TElement =
            std::remove_cv_t<typename TContainer::Element>;

        DelegateType l_Type;
        l_Type.container = TContainer::container;

        if constexpr (std::is_void_v<TElement>) {
          l_Type.type = Util::RTTI::PropertyType::VOID;
        } else if constexpr (std::is_same_v<TElement, bool>) {
          l_Type.type = Util::RTTI::PropertyType::BOOL;
        } else if constexpr (std::is_same_v<TElement, int>) {
          l_Type.type = Util::RTTI::PropertyType::INT;
        } else if constexpr (std::is_same_v<TElement, u8>) {
          l_Type.type = Util::RTTI::PropertyType::UINT8;
        } else if constexpr (std::is_same_v<TElement, u16>) {
          l_Type.type = Util::RTTI::PropertyType::UINT16;
        } else if constexpr (std::is_same_v<TElement, u32>) {
          l_Type.type = Util::RTTI::PropertyType::UINT32;
        } else if constexpr (std::is_same_v<TElement, u64>) {
          l_Type.type = Util::RTTI::PropertyType::UINT64;
        } else if constexpr (std::is_same_v<TElement, float>) {
          l_Type.type = Util::RTTI::PropertyType::FLOAT;
        } else if constexpr (std::is_same_v<TElement, Util::String>) {
          l_Type.type = Util::RTTI::PropertyType::STRING;
        } else if constexpr (std::is_same_v<TElement, Util::Name>) {
          l_Type.type = Util::RTTI::PropertyType::NAME;
        } else if constexpr (std::is_same_v<TElement,
                                            Math::Vector2>) {
          l_Type.type = Util::RTTI::PropertyType::VECTOR2;
        } else if constexpr (std::is_same_v<TElement,
                                            Math::Vector3>) {
          // Also covers Math::ColorRGB, which is the same C++ type.
          l_Type.type = Util::RTTI::PropertyType::VECTOR3;
        } else if constexpr (std::is_same_v<TElement,
                                            Math::Vector4>) {
          // Also covers Math::Color, which is the same C++ type.
          l_Type.type = Util::RTTI::PropertyType::VECTOR4;
        } else if constexpr (std::is_same_v<TElement,
                                            Math::Quaternion>) {
          l_Type.type = Util::RTTI::PropertyType::QUATERNION;
        } else if constexpr (std::is_base_of_v<Util::Handle,
                                               TElement>) {
          l_Type.type = Util::RTTI::PropertyType::HANDLE;
          if constexpr (!std::is_same_v<TElement, Util::Handle>) {
            l_Type.identity = TElement::IDENTIFIER;
          }
        } else if constexpr (std::is_enum_v<TElement>) {
          static_assert(Detail::HasEnumTraits<TElement>,
                        "Enum has no EnumTraits. Only LowLens "
                        "enums are supported in delegate "
                        "signatures.");
          l_Type.type = Util::RTTI::PropertyType::ENUM;
          l_Type.identity =
              Util::RTTI::EnumTraits<TElement>::identifier();
        } else if constexpr (Detail::HasStructTraits<TElement>) {
          l_Type.type = Util::RTTI::PropertyType::STRUCT;
          l_Type.identity =
              Util::RTTI::StructTraits<TElement>::identifier();
        } else {
          static_assert(Detail::always_false_v<TElement>,
                        "Type is not supported in a delegate "
                        "signature (yet).");
        }

        return l_Type;
      }
    };

    struct LOW_CORE_API DelegateSignature
    {
      DelegateType return_type;
      Util::List<DelegateType> parameters;

      DelegateSignature()
      {
        return_type.type = Util::RTTI::PropertyType::VOID;
      }

      bool is_valid() const;

      bool is_compatible_with(const DelegateSignature &p_Other) const;

      Util::String to_string() const;

      template <typename TSignature> static DelegateSignature of()
      {
        return Detail::DelegateSignatureBuilder<TSignature>::build();
      }
    };

    namespace Detail {
      // Primary template: anything that isn't a function type.
      template <typename TSignature> struct DelegateSignatureBuilder
      {
        static_assert(always_false_v<TSignature>,
                      "DelegateSignature::of<T>() expects a function "
                      "type like void(int, float).");
      };

      template <typename TReturn, typename... TArgs>
      struct DelegateSignatureBuilder<TReturn(TArgs...)>
      {
        static DelegateSignature build()
        {
          DelegateSignature l_Signature;
          l_Signature.return_type = DelegateType::of<TReturn>();
          (l_Signature.parameters.push_back(
               DelegateType::of<TArgs>()),
           ...);
          return l_Signature;
        }
      };
    } // namespace Detail

  } // namespace Core
} // namespace Low
