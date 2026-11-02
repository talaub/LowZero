#include "LowUtilSettings.h"

namespace Low {
  namespace Util {

    void SettingsStore::serialize(Serial::Node &p_Node)
    {
      for (auto &[i_Name, i_Entry] : stored_entries) {
        Serial::Node i_EntryNode;
        i_Entry.struct_info.serialize(i_EntryNode, i_Entry.ptr);
        p_Node[i_Name.c_str()] = i_EntryNode["fields"];
      }
    }

    void SettingsStore::deserialize(const Serial::Node &p_Node)
    {
      for (auto &[i_Name, i_Entry] : stored_entries) {
        if (p_Node[i_Name.c_str()]) {
          Serial::Node i_EntryNode;
          i_EntryNode["struct_type"] = i_Entry.struct_info.identifier;
          i_EntryNode["fields"] = p_Node[i_Name.c_str()];
          i_Entry.struct_info.deserialize(i_EntryNode, i_Entry.ptr);
        }
      }
    }
  } // namespace Util
} // namespace Low
