#include "LowAppHost.h"

#include "LowUtil.h"
#include "LowGuiFonts.h"
#include "LowGuiThemes.h"
#include "LowUtilName.h"

#include <stdlib.h>

#include <SDL.h>
#include <SDL_opengl.h>

#include <imgui.h>
#include <imgui_impl_sdl2.h>
#include <imgui_impl_opengl3.h>

#include <string>
#include <unordered_map>

// STB_IMAGE_STATIC keeps the implementation private to this file, the
// renderer has its own copy
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#include "../../LowDependencies/stb/stb_image.h"

void *operator new[](size_t size, const char *pName, int flags,
                     unsigned debugFlags, const char *file, int line)
{
  return malloc(size);
}

void *operator new[](size_t size, size_t alignment,
                     size_t alignmentOffset, const char *pName,
                     int flags, unsigned debugFlags, const char *file,
                     int line)
{
  return malloc(size);
}

namespace Low {
  namespace AppHost {
    static SDL_Window *g_Window = nullptr;
    static bool g_ShouldQuit = false;
    static std::unordered_map<std::string, Texture> g_Textures;

    static void free_textures()
    {
      for (auto &i_Entry : g_Textures) {
        const GLuint l_TextureId =
            static_cast<GLuint>(i_Entry.second.id);
        glDeleteTextures(1, &l_TextureId);
      }
      g_Textures.clear();
    }

    Texture load_texture(const Util::String &p_Path)
    {
      Texture l_Result;

      if (!g_Window) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
                     "LowAppHost: load_texture needs a running host "
                     "(call it from onInit or onFrame)");
        return l_Result;
      }

      const std::string l_Key = p_Path.c_str();
      const auto l_It = g_Textures.find(l_Key);
      if (l_It != g_Textures.end()) {
        return l_It->second;
      }

      // SDL_LoadFile takes utf-8 paths, plain fopen would not
      size_t l_FileSize = 0;
      void *l_FileData = SDL_LoadFile(p_Path.c_str(), &l_FileSize);
      if (!l_FileData) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
                     "LowAppHost: cannot read texture '%s': %s",
                     p_Path.c_str(), SDL_GetError());
        return l_Result;
      }

      int l_Width = 0;
      int l_Height = 0;
      int l_Channels = 0;
      stbi_uc *l_Pixels = stbi_load_from_memory(
          static_cast<const stbi_uc *>(l_FileData),
          static_cast<int>(l_FileSize), &l_Width, &l_Height,
          &l_Channels, 4);
      SDL_free(l_FileData);

      if (!l_Pixels) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
                     "LowAppHost: cannot decode texture '%s': %s",
                     p_Path.c_str(), stbi_failure_reason());
        return l_Result;
      }

      GLint l_LastTexture = 0;
      glGetIntegerv(GL_TEXTURE_BINDING_2D, &l_LastTexture);

      GLuint l_TextureId = 0;
      glGenTextures(1, &l_TextureId);
      glBindTexture(GL_TEXTURE_2D, l_TextureId);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER,
                      GL_LINEAR);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER,
                      GL_LINEAR);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S,
                      GL_CLAMP_TO_EDGE);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T,
                      GL_CLAMP_TO_EDGE);
      glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
      glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, l_Width, l_Height, 0,
                   GL_RGBA, GL_UNSIGNED_BYTE, l_Pixels);

      glBindTexture(GL_TEXTURE_2D,
                    static_cast<GLuint>(l_LastTexture));
      stbi_image_free(l_Pixels);

      l_Result.id = static_cast<ImTextureID>(l_TextureId);
      l_Result.width = l_Width;
      l_Result.height = l_Height;

      g_Textures[l_Key] = l_Result;
      return l_Result;
    }

    Texture load_engine_texture(const Util::String &p_RelativePath)
    {
      return load_texture(Util::get_project().engineDataPath + "/" +
                          p_RelativePath);
    }

    static void process_events()
    {
      SDL_Event l_Event;
      while (SDL_PollEvent(&l_Event) != 0) {
        ImGui_ImplSDL2_ProcessEvent(&l_Event);

        if (l_Event.type == SDL_QUIT) {
          g_ShouldQuit = true;
        }

        if (l_Event.type == SDL_WINDOWEVENT &&
            l_Event.window.event == SDL_WINDOWEVENT_CLOSE &&
            l_Event.window.windowID == SDL_GetWindowID(g_Window)) {
          g_ShouldQuit = true;
        }
      }
    }

    static int run_window(const Config &p_Config,
                          const Callbacks &p_Callbacks)
    {
      g_ShouldQuit = false;

      if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
                     "LowAppHost: SDL_Init failed: %s",
                     SDL_GetError());
        return 1;
      }

      // GL 3.3 core. Has to be set before the window is created
#if defined(__APPLE__)
      const char *l_GlslVersion = "#version 150";
      SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS,
                          SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
      SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,
                          SDL_GL_CONTEXT_PROFILE_CORE);
      SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
      SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 2);
#else
      const char *l_GlslVersion = "#version 330";
      SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,
                          SDL_GL_CONTEXT_PROFILE_CORE);
      SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
      SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
#endif
      SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

      Uint32 l_WindowFlags =
          SDL_WINDOW_OPENGL | SDL_WINDOW_ALLOW_HIGHDPI;
      if (p_Config.resizable) {
        l_WindowFlags |= SDL_WINDOW_RESIZABLE;
      }

      g_Window =
          SDL_CreateWindow(p_Config.title, SDL_WINDOWPOS_CENTERED,
                           SDL_WINDOWPOS_CENTERED, p_Config.width,
                           p_Config.height, l_WindowFlags);
      if (!g_Window) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
                     "LowAppHost: SDL_CreateWindow failed: %s",
                     SDL_GetError());
        SDL_Quit();
        return 1;
      }

      SDL_GLContext l_GlContext = SDL_GL_CreateContext(g_Window);
      if (!l_GlContext) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION,
                     "LowAppHost: SDL_GL_CreateContext failed: %s",
                     SDL_GetError());
        SDL_DestroyWindow(g_Window);
        g_Window = nullptr;
        SDL_Quit();
        return 1;
      }

      SDL_GL_MakeCurrent(g_Window, l_GlContext);
      SDL_GL_SetSwapInterval(p_Config.vsync ? 1 : 0);

      IMGUI_CHECKVERSION();
      ImGui::CreateContext();
      ImGuiIO &l_Io = ImGui::GetIO();
      if (!p_Config.useImguiIni) {
        l_Io.IniFilename = nullptr;
      }

      ImGui::StyleColorsDark();

      ImGui_ImplSDL2_InitForOpenGL(g_Window, l_GlContext);
      ImGui_ImplOpenGL3_Init(l_GlslVersion);

      if (p_Config.loadEngineFonts) {
        Gui::Fonts::set_default_paths(
            Util::get_project().engineDataPath);
        Gui::Fonts::set_preset_sizes(p_Config.fontSizes);
        Gui::Fonts::initialize(
            ImGui_ImplSDL2_GetContentScaleForWindow(g_Window));

        l_Io.FontDefault = Gui::Fonts::UI(p_Config.defaultFontSize);
      }

      Gui::themes_load();
      Gui::theme_apply(LOW_NAME("low2025"));

      if (p_Callbacks.onInit) {
        p_Callbacks.onInit();
      }

      while (!g_ShouldQuit) {
        process_events();

        if (g_ShouldQuit) {
          break;
        }

        // Nothing visible to draw, don't burn a core
        if (SDL_GetWindowFlags(g_Window) & SDL_WINDOW_MINIMIZED) {
          SDL_Delay(10);
          continue;
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();

        if (p_Config.fullWindow) {
          const ImGuiViewport *l_Viewport = ImGui::GetMainViewport();
          ImGui::SetNextWindowPos(l_Viewport->WorkPos);
          ImGui::SetNextWindowSize(l_Viewport->WorkSize);

          const ImGuiWindowFlags l_RootFlags =
              ImGuiWindowFlags_NoDecoration |
              ImGuiWindowFlags_NoMove |
              ImGuiWindowFlags_NoSavedSettings |
              ImGuiWindowFlags_NoBringToFrontOnFocus |
              ImGuiWindowFlags_NoNavFocus;

          ImGui::Begin("##LowAppHostRoot", nullptr, l_RootFlags);
        }

        if (p_Callbacks.onFrame) {
          p_Callbacks.onFrame();
        }

        if (p_Config.fullWindow) {
          ImGui::End();
        }

        ImGui::Render();

        int l_Width = 0;
        int l_Height = 0;
        SDL_GL_GetDrawableSize(g_Window, &l_Width, &l_Height);
        glViewport(0, 0, l_Width, l_Height);
        glClearColor(p_Config.clearColor[0], p_Config.clearColor[1],
                     p_Config.clearColor[2], p_Config.clearColor[3]);
        glClear(GL_COLOR_BUFFER_BIT);

        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        SDL_GL_SwapWindow(g_Window);
      }

      if (p_Callbacks.onShutdown) {
        p_Callbacks.onShutdown();
      }

      free_textures();

      ImGui_ImplOpenGL3_Shutdown();
      ImGui_ImplSDL2_Shutdown();
      ImGui::DestroyContext();

      SDL_GL_DeleteContext(l_GlContext);
      SDL_DestroyWindow(g_Window);
      g_Window = nullptr;
      SDL_Quit();

      return 0;
    }

    int run(const Config &p_Config, const Callbacks &p_Callbacks)
    {
      const bool l_InitializedEngine = !Util::is_engine_initialized();
      Util::initialize_engine();

      const int l_Result = run_window(p_Config, p_Callbacks);

      if (l_InitializedEngine) {
        Util::cleanup_engine();
      }

      return l_Result;
    }

    void request_quit()
    {
      g_ShouldQuit = true;
    }

    SDL_Window *get_window()
    {
      return g_Window;
    }

    void set_window_size(int p_Width, int p_Height)
    {
      if (g_Window) {
        SDL_SetWindowSize(g_Window, p_Width, p_Height);
      }
    }
  } // namespace AppHost
} // namespace Low
