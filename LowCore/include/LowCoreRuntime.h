#pragma once

#include "LowCoreApi.h"

#include "LowCoreGameMode.h"
#include "LowCoreGameplaySystem.h"

namespace Low {
  namespace Core {
    LOW_FUNCTION(scripting, bind_namespace = "Runtime",
                 vs = (category = "Runtime",
                       title = "Is in playmode?"))
    bool is_playmode();
    LOW_FUNCTION(scripting, bind_namespace = "Runtime",
                 vs = (category = "Runtime", title = "Push GameMode"))
    LOW_CORE_API void push_gamemode(LOW_PARAM(in)
                                        GameMode p_GameMode);
    LOW_CORE_API void push_gamemode(
        GameMode p_GameMode,
        const Util::Map<Util::Name, Util::Variant> &p_Arguments);

    LOW_FUNCTION(scripting, bind_namespace = "Runtime",
                 vs = (category = "Runtime", title = "Pop GameMode"))
    void pop_gamemode();

    GameplaySystemInstance
    find_first_gameplay_system_instance(const Util::Name p_Name);
  } // namespace Core
} // namespace Low
