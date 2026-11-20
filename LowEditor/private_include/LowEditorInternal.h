#pragma once

#include "LowUtilHandle.h"
namespace Low {
  namespace Editor {
    void cleanup_asset_metadata();

    const Util::Identifier
    find_matching_asset_type(const Util::String &p_Path);

    void start_asset_watcher();
    void tick_assets();

    void register_asset_type_metadata();
  } // namespace Editor
} // namespace Low
