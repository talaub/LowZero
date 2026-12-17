#pragma once

#include "LowUtilContainers.h"

#include "LowMath.h"

namespace Lode {
  struct NameId
  {
    static constexpr u32 INVALID = 0xFFFFFFFF;

    u32 index = INVALID;

    bool is_valid() const
    {
      return index != INVALID;
    }

    bool operator==(const NameId &p_Other) const
    {
      return index == p_Other.index;
    }

    bool operator!=(const NameId &p_Other) const
    {
      return index != p_Other.index;
    }
  };

  struct NameTable
  {
    NameId insert(const Low::Util::StringView p_Text);
    Low::Util::StringView get_string(const NameId p_NameId) const;

  private:
    static constexpr u32 BLOCK_SIZE = 64 * 1024;

    struct Entry
    {
      u32 block_index;
      u32 start;
      u32 length;
    };

    struct Block
    {
      Low::Util::Array<char, BLOCK_SIZE> bytes;
      u32 used = 0;
    };

    Low::Util::List<Low::Util::UniquePtr<Block>> blocks;
    Low::Util::List<Entry> entries;
    Low::Util::UnorderedMap<Low::Util::StringView, NameId> lookup;
  };
} // namespace Lode