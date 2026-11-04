#pragma once

#include "LowUtilContainers.h"

#include <imgui.h>

struct SDL_Window;

namespace Low {
  namespace AppHost {
    struct Config
    {
      const char *title = "LowEngine Tool";
      int width = 1280;
      int height = 720;
      bool resizable = true;
      bool vsync = true;

      bool useImguiIni = false;

      bool fullWindow = false;

      bool loadEngineFonts = true;
      float defaultFontSize = 17.0f;
      Util::List<float> fontSizes = {17.0f};

      float clearColor[4] = {0.10f, 0.10f, 0.12f, 1.0f};
    };

    struct Callbacks
    {
      // Called once after the window, GL context and ImGui are ready
      Util::Function<void()> onInit;

      // Called once per frame between ImGui::NewFrame and
      // ImGui::Render. Draw the tool's ImGui content here
      Util::Function<void()> onFrame;

      // Called once after the loop ended, before ImGui is shut down
      Util::Function<void()> onShutdown;
    };

    struct Texture
    {
      ImTextureID id = 0;
      int width = 0;
      int height = 0;

      bool valid() const
      {
        return id != 0;
      }
    };

    Texture load_texture(const Util::String &p_Path);

    Texture load_engine_texture(const Util::String &p_RelativePath);

    int run(const Config &p_Config, const Callbacks &p_Callbacks);

    void request_quit();

    SDL_Window *get_window();

    // Resizes the window while run() is active. Works for windows
    // created with resizable = false as well
    void set_window_size(int p_Width, int p_Height);
  } // namespace AppHost
} // namespace Low
