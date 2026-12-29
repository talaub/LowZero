#pragma once

#include "LowMath.h"

namespace Lode {
  struct TypeId
  {
    static constexpr u32 INVALID = 0xFFFFFFFF;

    u32 index = INVALID;

    bool is_valid() const
    {
      return index != INVALID;
    }

    bool operator==(const TypeId &p_Other) const
    {
      return index == p_Other.index;
    }

    bool operator!=(const TypeId &p_Other) const
    {
      return index != p_Other.index;
    }
  };

  inline constexpr TypeId g_TypeError{0};
  inline constexpr TypeId g_TypeNever{1};
  inline constexpr TypeId g_TypeVoid{2};
  inline constexpr TypeId g_TypeInt{3};
  inline constexpr TypeId g_TypeBool{4};
  inline constexpr TypeId g_TypeFloat{5};
  inline constexpr TypeId g_TypeName{6};

} // namespace Lode