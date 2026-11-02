#pragma once

#include "LowUtilHandle.h"
#include "LowUtilLogger.h"
#include "LowUtilAssert.h"

namespace Low {
  namespace Util {
    struct LOW_EXPORT SettingsStore
    {
      struct Entry
      {
        String title = "";
        RTTI::StructInfo struct_info;
        void *ptr = nullptr;
      };

      template <typename T>
      void register_setting_struct(const Name p_Name,
                                   const String &p_Title,
                                   const Name p_Category)
      {
        auto l_Pos = stored_entries.find(p_Name);

        LOW_ASSERT(l_Pos == stored_entries.end(),
                   "Setting name already registered.");

        categories[p_Category].push_back(p_Name);

        const TypeIdentifier l_StructIdentifier =
            RTTI::StructTraits<T>::identifier();

        Entry l_Entry;
        l_Entry.struct_info = get_struct_info(l_StructIdentifier);
        l_Entry.ptr = ::new T;
        l_Entry.title = p_Title;

        stored_entries[p_Name] = l_Entry;
      }

      void serialize(Serial::Node &p_Node);
      void deserialize(const Serial::Node &p_Node);

      Map<Name, Entry> stored_entries;
      Map<Name, List<Name>> categories;
    };
    using SettingsEntry = SettingsStore::Entry;

  } // namespace Util
} // namespace Low
