#pragma once

#include "LowGuiApi.h"

#include "imgui.h"
#include "LowUtilContainers.h"

namespace Low {
  namespace Gui {
    namespace Fonts {

      enum class Family
      {
        Roboto,
        FiraCode,
        Unbounded,
        Grotesk
      };
      enum class Weight
      {
        Regular,
        Medium,
        Bold,
        Light
      };

      // Describe a font you want.
      struct Spec
      {
        Family family;
        Weight weight;
        float size_px; // request in logical (pre-DPI) pixels
        // Optional: stylistic tweaks per spec if you like
        bool operator==(const Spec &o) const
        {
          return family == o.family && weight == o.weight &&
                 size_px == o.size_px;
        }
      };

      // Hash for Spec (so it can be a key)
      struct SpecHash
      {
        size_t operator()(const Spec &s) const
        {
          size_t h = 1469598103934665603ull;
          auto mix = [&](uint64_t v) {
            h ^= v;
            h *= 1099511628211ull;
          };
          mix((uint64_t)s.family);
          mix((uint64_t)s.weight);
          mix(*(uint32_t *)&s.size_px);
          return h;
        }
      };

      LOW_GUI_API void initialize(float base_dpi_scale = 1.0f);
      LOW_GUI_API void rebuild(); // call if DPI or theme changes
      LOW_GUI_API ImFont *get(const Spec &spec);

      // Optional convenience
      inline ImFont *UI(float size_px = 19.0f,
                        Weight w = Weight::Regular)
      {
        return get({Family::Roboto, w, size_px});
      }

      inline ImFont *Title(float size_px = 23.0f,
                           Weight w = Weight::Bold)
      {
        return get({Family::Unbounded, w, size_px});
      }

      inline ImFont *Heading(float size_px = 21.0f,
                             Weight w = Weight::Bold)
      {
        return get({Family::Grotesk, w, size_px});
      }

      inline ImFont *Code(float size_px = 16.0f,
                          Weight w = Weight::Regular)
      {
        return get({Family::FiraCode, w, size_px});
      }

      // Let callers choose which sizes you bake up-front
      LOW_GUI_API void
      set_preset_sizes(const Util::List<float> &sizes);

      // Call once per frame if you support multi-viewport DPI changes
      LOW_GUI_API void tick_dpi(float new_dpi_scale);

      // Config
      struct Paths
      {
        Util::String roboto_regular_ttf;
        Util::String roboto_medium_ttf;
        Util::String roboto_bold_ttf;
        Util::String roboto_light_ttf;

        Util::String firacode_regular_ttf;
        Util::String firacode_medium_ttf;
        Util::String firacode_bold_ttf;
        Util::String firacode_light_ttf;

        Util::String unbounded_regular_ttf;
        Util::String unbounded_medium_ttf;
        Util::String unbounded_bold_ttf;
        Util::String unbounded_light_ttf;

        Util::String grotesk_regular_ttf;
        Util::String grotesk_medium_ttf;
        Util::String grotesk_bold_ttf;
        Util::String grotesk_light_ttf;

        Util::String codicons_ttf; // IconFontCppHeaders: Codicons
        Util::String lucide_ttf;   // If you have a Lucide TTF
      };
      LOW_GUI_API void set_paths(const Paths &);

      // Points all fonts at the standard files in <engine data
      // path>/fonts (Roboto, FiraCode, Codicons, Lucide). Pass the
      // engine's LowData folder
      LOW_GUI_API void
      set_default_paths(const Util::String &p_EngineDataPath);
    } // namespace Fonts
  } // namespace Gui
} // namespace Low
