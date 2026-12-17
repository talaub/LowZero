#include "LodeNameTable.h"
#include "LowUtilAssert.h"
#include "LowUtilContainers.h"

#include <string.h>

namespace Lode {

  Low::Util::StringView
  NameTable::get_string(const NameId p_NameId) const
  {
    _LOW_ASSERT(p_NameId.is_valid());
    _LOW_ASSERT(p_NameId.index < entries.size());
    const Entry &l_Entry = entries[p_NameId.index];
    return Low::Util::StringView(
        &blocks[l_Entry.block_index]->bytes[l_Entry.start],
        l_Entry.length);
  }

  NameId NameTable::insert(const Low::Util::StringView p_Text)
  {
    _LOW_ASSERT(!p_Text.empty());

    auto l_Pos = lookup.find(p_Text);

    if (l_Pos != lookup.end()) {
      return l_Pos->second;
    }

    _LOW_ASSERT(p_Text.size() <= BLOCK_SIZE);

    if (blocks.empty() ||
        blocks.back()->used + p_Text.size() > BLOCK_SIZE) {
      blocks.push_back(Low::Util::UniquePtr<Block>(new Block()));
    }

    memcpy(&blocks.back()->bytes[blocks.back()->used], p_Text.data(),
           p_Text.size());

    Entry l_Entry{static_cast<u32>(blocks.size() - 1),
                  blocks.back()->used,
                  static_cast<u32>(p_Text.size())};

    entries.push_back(l_Entry);

    NameId l_Id;
    l_Id.index = static_cast<u32>(entries.size() - 1);

    blocks.back()->used += p_Text.size();

    lookup[Low::Util::StringView(
        &blocks[l_Entry.block_index]->bytes[l_Entry.start],
        l_Entry.length)] = l_Id;

    return l_Id;
  }
} // namespace Lode