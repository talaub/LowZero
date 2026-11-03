#pragma once

#include "LowGuiApi.h"

#ifdef IMGUI_API
#undef IMGUI_API
#endif
#define IMGUI_API LOW_GUI_API
