#include "LowEditorMetadata.h"

#include "LowUtilAssert.h"

namespace Low {
  namespace Editor {
    PropertyMetadata
    TypeMetadata::find_property_by_name(Util::Name p_Name) const
    {
      for (u32 i = 0; i < properties.size(); ++i) {
        if (properties[i].name == p_Name) {
          return properties[i];
        }
      }
      LOW_ASSERT(false,
                 "Could not find property metadata of name on type");
      return properties[0];
    }

    PropertyMetadataBase
    TypeMetadata::find_property_base_by_name(Util::Name p_Name) const
    {
      for (u32 i = 0; i < properties.size(); ++i) {
        if (properties[i].name == p_Name) {
          return properties[i];
        }
      }
      for (u32 i = 0; i < virtualProperties.size(); ++i) {
        if (virtualProperties[i].name == p_Name) {
          return virtualProperties[i];
        }
      }
      LOW_ASSERT(false,
                 "Could not find property metadata of name on type");
      return properties[0];
    }

    u64 TypeMetadata::get_unique_id(Util::Handle p_Handle)
    {
      LOW_ASSERT_MSG(hasUniqueId)
          << "Cannot get unique id if the requested type does not "
             "have a unique id"
          << LOW_LOG_END;

      PropertyMetadata l_Metadata =
          find_property_by_name(N(unique_id));

      u64 l_UniqueId = 0;
      l_Metadata.propInfo.get(p_Handle, &l_UniqueId);

      return l_UniqueId;
    }
  } // namespace Editor
} // namespace Low
