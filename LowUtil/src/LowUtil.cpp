#include "LowUtil.h"

#include "LowUtilAssert.h"
#include "LowUtilLogger.h"
#include "LowUtilConfig.h"
#include "LowUtilHandle.h"
#include "LowUtilProfiler.h"
#include "LowUtilMemory.h"
#include "LowUtilJobManager.h"
#include "LowUtilFileSystem.h"
#include "LowUtilAssetManager.h"
#include "LowUtilSerialization.h"
#include "LowUtilFileIO.h"
#include "LowUtilYaml.h"
#include "LowUtilModuleInfo.h"
#include "LowUtilMachine.h"
#include "SDL_video.h"
#include "LowUtilVersion.h"

#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <SDL_syswm.h>
#include <SDL_vulkan.h>

#include <cstdio>
#include <ctime>
#include <filesystem>
#include <system_error>

#ifdef _WIN32
#include <windows.h>
#include <windowsx.h>
#else
#include <limits.h>
#include <unistd.h>
#endif

#if defined(_WIN32)
extern "C" __declspec(dllimport) int __stdcall IsDebuggerPresent();
#endif

namespace Low {
  namespace Util {
    Project g_Project;

    SettingsStore g_UserSettings;

    SettingsStore &user_settings()
    {
      return g_UserSettings;
    }

    Low::Util::Window g_MainWindow;
    bool g_MainWindowInitiallyHidden = false;
    bool g_MainWindowCreated = false;

#ifdef _WIN32
    static LRESULT CALLBACK custom_window_proc(HWND p_Hwnd,
                                               UINT p_Message,
                                               WPARAM p_WParam,
                                               LPARAM p_LParam)
    {
      if (p_Message == WM_NCCALCSIZE &&
          g_MainWindow.customDecorations &&
          p_Hwnd == static_cast<HWND>(g_MainWindow.nativeHandle)) {
        if (IsZoomed(p_Hwnd)) {
          // rgrc[0] comes first, so this is valid for both wParam values
          RECT *l_Rect = reinterpret_cast<RECT *>(p_LParam);

          MONITORINFO l_MonitorInfo{};
          l_MonitorInfo.cbSize = sizeof(MONITORINFO);
          if (GetMonitorInfo(
                  MonitorFromRect(l_Rect, MONITOR_DEFAULTTONEAREST),
                  &l_MonitorInfo)) {
            *l_Rect = l_MonitorInfo.rcWork;
          }
        }
        return 0;
      }

      if (p_Message == WM_NCHITTEST &&
          g_MainWindow.customDecorations &&
          p_Hwnd == static_cast<HWND>(g_MainWindow.nativeHandle)) {
        POINT l_Point{GET_X_LPARAM(p_LParam), GET_Y_LPARAM(p_LParam)};
        ScreenToClient(p_Hwnd, &l_Point);

        RECT l_ClientRect{};
        GetClientRect(p_Hwnd, &l_ClientRect);

        const int l_Width = l_ClientRect.right - l_ClientRect.left;
        const int l_Height = l_ClientRect.bottom - l_ClientRect.top;
        const int l_Border = g_MainWindow.customResizeBorder;

        if (l_Point.y < g_MainWindow.customTitleBarHeight &&
            l_Point.x >= g_MainWindow.customTitleBarControlsLeft) {
          return HTCLIENT;
        }

        const bool l_Resizable = !IsZoomed(p_Hwnd);
        const bool l_Left = l_Resizable && l_Point.x < l_Border;
        const bool l_Right =
            l_Resizable && l_Point.x >= l_Width - l_Border;
        const bool l_Top = l_Resizable && l_Point.y < l_Border;
        const bool l_Bottom =
            l_Resizable && l_Point.y >= l_Height - l_Border;

        if (l_Left && l_Top) {
          return HTTOPLEFT;
        }
        if (l_Right && l_Top) {
          return HTTOPRIGHT;
        }
        if (l_Left && l_Bottom) {
          return HTBOTTOMLEFT;
        }
        if (l_Right && l_Bottom) {
          return HTBOTTOMRIGHT;
        }
        if (l_Top) {
          return HTTOP;
        }
        if (l_Bottom) {
          return HTBOTTOM;
        }
        if (l_Left) {
          return HTLEFT;
        }
        if (l_Right) {
          return HTRIGHT;
        }

        if (l_Point.y < g_MainWindow.customTitleBarHeight &&
            l_Point.x >= g_MainWindow.customTitleBarInteractiveLeft &&
            l_Point.x < g_MainWindow.customTitleBarControlsLeft) {
          return HTCAPTION;
        }
      }

      WNDPROC l_Previous =
          reinterpret_cast<WNDPROC>(g_MainWindow.nativeWndProc);
      if (l_Previous) {
        return CallWindowProc(l_Previous, p_Hwnd, p_Message, p_WParam,
                              p_LParam);
      }
      return DefWindowProc(p_Hwnd, p_Message, p_WParam, p_LParam);
    }

    static void install_custom_window_proc(Window &p_Window)
    {
      SDL_SysWMinfo l_Info;
      SDL_VERSION(&l_Info.version);
      if (!SDL_GetWindowWMInfo(p_Window.sdlwindow, &l_Info)) {
        return;
      }

      HWND l_Hwnd = l_Info.info.win.window;
      p_Window.nativeHandle = l_Hwnd;

      LONG_PTR l_Style = GetWindowLongPtr(l_Hwnd, GWL_STYLE);
      if (!p_Window.nativeStyle) {
        p_Window.nativeStyle = static_cast<std::intptr_t>(l_Style);
      }
      l_Style &= ~WS_POPUP;
      l_Style |= WS_OVERLAPPEDWINDOW;
      SetWindowLongPtr(l_Hwnd, GWL_STYLE, l_Style);

      if (!p_Window.nativeWndProc) {
        p_Window.nativeWndProc =
            reinterpret_cast<void *>(SetWindowLongPtr(
                l_Hwnd, GWLP_WNDPROC,
                reinterpret_cast<LONG_PTR>(custom_window_proc)));
      }

      SetWindowPos(l_Hwnd, nullptr, 0, 0, 0, 0,
                   SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                       SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    }

    static void restore_custom_window_proc(Window &p_Window)
    {
      if (!p_Window.nativeHandle || !p_Window.nativeWndProc) {
        return;
      }

      SetWindowLongPtr(
          static_cast<HWND>(p_Window.nativeHandle), GWLP_WNDPROC,
          reinterpret_cast<LONG_PTR>(p_Window.nativeWndProc));
      p_Window.nativeWndProc = nullptr;
      if (p_Window.nativeStyle) {
        SetWindowLongPtr(static_cast<HWND>(p_Window.nativeHandle),
                         GWL_STYLE,
                         static_cast<LONG_PTR>(p_Window.nativeStyle));
      }
    }
#endif

    static SDL_HitTestResult
    custom_window_hit_test(SDL_Window *p_Window,
                           const SDL_Point *p_Area, void *p_Data)
    {
      Window *l_Window = static_cast<Window *>(p_Data);
      if (!l_Window || !l_Window->customDecorations ||
          p_Window != l_Window->sdlwindow) {
        return SDL_HITTEST_NORMAL;
      }

      int l_Width = 0;
      int l_Height = 0;
      SDL_GetWindowSize(p_Window, &l_Width, &l_Height);

      const int l_Border = l_Window->customResizeBorder;

      if (p_Area->y < l_Window->customTitleBarHeight &&
          p_Area->x >= l_Window->customTitleBarControlsLeft) {
        return SDL_HITTEST_NORMAL;
      }

      const bool l_Resizable =
          (SDL_GetWindowFlags(p_Window) & SDL_WINDOW_MAXIMIZED) == 0;
      const bool l_Left = l_Resizable && p_Area->x < l_Border;
      const bool l_Right =
          l_Resizable && p_Area->x >= l_Width - l_Border;
      const bool l_Top = l_Resizable && p_Area->y < l_Border;
      const bool l_Bottom =
          l_Resizable && p_Area->y >= l_Height - l_Border;

      if (l_Left && l_Top) {
        return SDL_HITTEST_RESIZE_TOPLEFT;
      }
      if (l_Right && l_Top) {
        return SDL_HITTEST_RESIZE_TOPRIGHT;
      }
      if (l_Left && l_Bottom) {
        return SDL_HITTEST_RESIZE_BOTTOMLEFT;
      }
      if (l_Right && l_Bottom) {
        return SDL_HITTEST_RESIZE_BOTTOMRIGHT;
      }
      if (l_Top) {
        return SDL_HITTEST_RESIZE_TOP;
      }
      if (l_Bottom) {
        return SDL_HITTEST_RESIZE_BOTTOM;
      }
      if (l_Left) {
        return SDL_HITTEST_RESIZE_LEFT;
      }
      if (l_Right) {
        return SDL_HITTEST_RESIZE_RIGHT;
      }

      if (p_Area->y < l_Window->customTitleBarHeight &&
          p_Area->x >= l_Window->customTitleBarInteractiveLeft &&
          p_Area->x < l_Window->customTitleBarControlsLeft) {
        return SDL_HITTEST_DRAGGABLE;
      }

      return SDL_HITTEST_NORMAL;
    }

    void create_main_window()
    {
      SDL_Init(SDL_INIT_VIDEO);

      SDL_WindowFlags window_flags =
          (SDL_WindowFlags)(SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE);
      if (g_MainWindowInitiallyHidden) {
        window_flags =
            (SDL_WindowFlags)(window_flags | SDL_WINDOW_HIDDEN);
      }

      g_MainWindow.shouldClose = false;
      g_MainWindow.minimized = false;
      g_MainWindow.customResizeBorder = 10;
      g_MainWindow.sdlwindow = SDL_CreateWindow(
          "LowEngine", SDL_WINDOWPOS_UNDEFINED,
          SDL_WINDOWPOS_UNDEFINED, 1280, 720, window_flags);
      g_MainWindow.set_custom_decorations(true);

      g_MainWindowCreated = true;
    }

    static bool g_EngineInitialized = false;

    void initialize_engine()
    {
      if (g_EngineInitialized) {
        return;
      }
      g_EngineInitialized = true;

      Log::initialize();

      g_Project.engineRootPath =
          find_engine_root(&g_Project.engineSource);
      LOW_ASSERT(!g_Project.engineRootPath.empty(),
                 "Unable to find engine root.");
      g_Project.engineDataPath =
          g_Project.engineRootPath + "/LowData";

      Memory::initialize();
      Name::initialize();
    }

    bool is_engine_initialized()
    {
      return g_EngineInitialized;
    }

    void cleanup_engine()
    {
      if (!g_EngineInitialized) {
        return;
      }
      g_EngineInitialized = false;

      Name::cleanup();
      Memory::cleanup();

      Profiler::evaluate_memory_allocation();

      LOW_LOG_INFO << "Util shutdown" << LOW_LOG_END;
      Log::cleanup();
    }

#ifdef _WIN32
    static String wide_to_utf8(const wchar_t *p_Wide, int p_Length)
    {
      if (!p_Wide || p_Length <= 0) {
        return "";
      }

      const int l_Size = WideCharToMultiByte(
          CP_UTF8, 0, p_Wide, p_Length, nullptr, 0, nullptr, nullptr);
      if (l_Size <= 0) {
        return "";
      }

      String l_Result;
      l_Result.resize(l_Size);
      WideCharToMultiByte(CP_UTF8, 0, p_Wide, p_Length,
                          l_Result.data(), l_Size, nullptr, nullptr);
      return l_Result;
    }

#endif

    static u32 get_process_id()
    {
#ifdef _WIN32
      return static_cast<u32>(GetCurrentProcessId());
#else
      return static_cast<u32>(getpid());
#endif
    }

    static const char *get_started_at()
    {
      static char g_StartedAt[32] = {};
      if (g_StartedAt[0] == '\0') {
        const std::time_t l_Now = std::time(nullptr);
        std::tm l_Time = {};
#ifdef _WIN32
        gmtime_s(&l_Time, &l_Now);
#else
        gmtime_r(&l_Now, &l_Time);
#endif
        std::strftime(g_StartedAt, sizeof(g_StartedAt),
                      "%Y-%m-%dT%H:%M:%SZ", &l_Time);
      }
      return g_StartedAt;
    }

    static String get_executable_path()
    {
      String l_Path;

#ifdef _WIN32
      wchar_t l_WidePath[MAX_PATH * 4];
      const DWORD l_Length =
          GetModuleFileNameW(nullptr, l_WidePath, MAX_PATH * 4);
      if (l_Length == 0) {
        return "";
      }
      l_Path = wide_to_utf8(l_WidePath, static_cast<int>(l_Length));
#else
      char l_Buffer[PATH_MAX];
      const ssize_t l_Length =
          readlink("/proc/self/exe", l_Buffer, sizeof(l_Buffer) - 1);
      if (l_Length <= 0) {
        return "";
      }
      l_Path.assign(l_Buffer, l_Length);
#endif

      return PathHelper::normalize(l_Path);
    }

    static String get_command_line()
    {
#ifdef _WIN32
      const wchar_t *l_CommandLine = GetCommandLineW();
      return wide_to_utf8(l_CommandLine, lstrlenW(l_CommandLine));
#else
      return "";
#endif
    }

    static void fill_system_node(Util::Serial::Node &p_Node)
    {
      const Machine::OsInfo l_Os = Machine::get_os_info();
      Util::Serial::Node l_OsNode;
      l_OsNode["name"] = l_Os.name;
      l_OsNode["version"] = l_Os.version;
      l_OsNode["build"] = l_Os.build;
      if (!l_Os.displayVersion.empty()) {
        l_OsNode["display_version"] = l_Os.displayVersion;
      }
      p_Node["os"] = l_OsNode;

      const Machine::CpuInfo l_Cpu = Machine::get_cpu_info();
      Util::Serial::Node l_CpuNode;
      l_CpuNode["name"] = l_Cpu.name;
      l_CpuNode["logical_cores"] = l_Cpu.logicalCores;
      p_Node["cpu"] = l_CpuNode;

      Util::Serial::Node l_RamNode;
      l_RamNode["total_bytes"] = Machine::get_total_ram_bytes();
      p_Node["ram"] = l_RamNode;

      Util::Serial::Node l_DisplaysNode;
      for (const Machine::DisplayInfo &i_Display :
           Machine::get_displays()) {
        Util::Serial::Node i_DisplayNode;
        i_DisplayNode["width"] = i_Display.width;
        i_DisplayNode["height"] = i_Display.height;
        i_DisplayNode["refresh_rate"] = i_Display.refreshRate;
        i_DisplayNode["primary"] = i_Display.primary;
        l_DisplaysNode.push_back(i_DisplayNode);
      }
      if (l_DisplaysNode.size() > 0) {
        p_Node["displays"] = l_DisplaysNode;
      }
    }

    String get_run_context_path(const String &p_ProjectRoot)
    {
      char l_FileName[64];
      snprintf(l_FileName, sizeof(l_FileName), "/run_context_%u.yaml",
               get_process_id());
      return p_ProjectRoot + "/.low" + l_FileName;
    }

    static void remove_run_context()
    {
      if (g_Project.rootPath.empty()) {
        return;
      }

      std::error_code l_Error;
      std::filesystem::remove(
          get_run_context_path(g_Project.rootPath).c_str(), l_Error);
    }

    void write_context_yaml()
    {
      if (g_Project.rootPath.empty()) {
        return;
      }

      Util::Serial::Node l_Context;

      const Util::List<RegisteredModuleInfo> &l_Modules =
          get_module_infos();

      // Basing this field on the info available
      const char *l_Stage = "early";
      if (!l_Modules.empty()) {
        l_Stage = "modules_registered";
      } else if (!g_Project.name.empty()) {
        l_Stage = "project_loaded";
      }

      Util::Serial::Node l_RunNode;
      l_RunNode["pid"] = get_process_id();
      l_RunNode["started_at"] = get_started_at();
      l_RunNode["stage"] = l_Stage;
      l_RunNode["exe_path"] = get_executable_path();
      l_RunNode["command_line"] = get_command_line();
#ifdef NDEBUG
      l_RunNode["build_config"] = "Release";
#else
      l_RunNode["build_config"] = "Debug";
#endif
      l_Context["run"] = l_RunNode;

      Util::Serial::Node l_PathsNode;
      l_PathsNode["project_root"] = g_Project.rootPath;
      l_PathsNode["engine_root"] = g_Project.engineRootPath;
      l_PathsNode["engine_data"] = g_Project.engineDataPath;
      l_Context["paths"] = l_PathsNode;

      Util::Serial::Node l_SystemNode;
      fill_system_node(l_SystemNode);
      l_Context["system"] = l_SystemNode;

      Util::Serial::Node l_ProjectNode;
      l_ProjectNode["name"] = g_Project.name;
      l_ProjectNode["version"] = g_Project.version;

      l_ProjectNode["engine_source"] = "UNKNOWN";
      if (g_Project.engineSource == EngineSource::Source) {
        l_ProjectNode["engine_source"] = "SOURCE";
      } else if (g_Project.engineSource == EngineSource::Packaged) {
        l_ProjectNode["engine_source"] = "PACKAGED";
      }

      for (const RegisteredModuleInfo &i_Module : l_Modules) {
        Util::Serial::Node i_ModuleNode;
        i_ModuleNode["name"] = i_Module.name;
        i_ModuleNode["version"] = i_Module.version;
        i_ModuleNode["engine_version"] = i_Module.engineVersion;
        i_ModuleNode["engine_build_id"] = i_Module.engineBuildId;
        i_ModuleNode["project_build_id"] = i_Module.projectBuildId;

        l_ProjectNode["modules"].push_back(i_ModuleNode);
      }

      l_Context["project"] = l_ProjectNode;

      l_Context["low_version"] = LOW_VERSION_STRING;
      l_Context["low_build_id"] = LOW_ENGINE_BUILD_ID;

      std::error_code l_Error;
      std::filesystem::create_directories(
          (g_Project.rootPath + "/.low").c_str(), l_Error);

      // Write to a temp file first to avoid broken writes
      const Util::String l_OutputLocation =
          get_run_context_path(g_Project.rootPath);
      const Util::String l_TempLocation = l_OutputLocation + ".tmp";

      Util::Serial::write_yaml_file(l_TempLocation.c_str(),
                                    l_Context);
      std::filesystem::rename(l_TempLocation.c_str(),
                              l_OutputLocation.c_str(), l_Error);
    }

    void initialize(const Util::String &p_ProjectPath)
    {

      g_Project.dataPath = p_ProjectPath + "/data";
      g_Project.rootPath = p_ProjectPath;
      g_Project.assetCachePath = g_Project.dataPath + "/.asset_cache";
      g_Project.editorImagesPath =
          g_Project.dataPath + "/.editor_images";
      g_Project.managedPath = g_Project.dataPath + "/.managed";
      g_Project.visualScriptOut = g_Project.dataPath + "/.vs_out";
      g_Project.userPath = g_Project.rootPath + "/.user";
      write_context_yaml();

      std::filesystem::create_directories(g_Project.userPath.c_str());

      // The project owns its log files, the logger is set up first so
      // the engine init below is already written to them
      Log::initialize();
      Log::enable_file_output(g_Project.rootPath + "/low.log",
                              g_Project.rootPath + "/lowerr.log");

      initialize_engine();

      Config::initialize();
      JobManager::initialize();
      AssetManager::initialize();

      {
        const Serial::Node l_ProjectConfig = Serial::load_yaml_file(
            (g_Project.rootPath + "/project.yaml").c_str());

        if (l_ProjectConfig["settings"]) {
          g_Project.settings.initialize_from(
              l_ProjectConfig["settings"]);
        }
      }

      {
        // Raw yaml, the serial node would turn version: 1.10 into the
        // number 1.1
        const Yaml::Node l_RawConfig = Yaml::load_file(
            (g_Project.rootPath + "/project.yaml").c_str());

        g_Project.name = "Unnamed project";
        if (l_RawConfig["name"]) {
          g_Project.name =
              l_RawConfig["name"].as<std::string>().c_str();
        }

        g_Project.version = "0.0.0";
        if (l_RawConfig["version"]) {
          g_Project.version =
              l_RawConfig["version"].as<std::string>().c_str();
        }
      }

      write_context_yaml();

      LOW_LOG_INFO << "Util initialized" << LOW_LOG_END;
    }

    void set_main_window_initially_hidden(bool p_Hidden)
    {
      g_MainWindowInitiallyHidden = p_Hidden;
    }

    int execute_command(const String &p_Command, bool p_HideWindow,
                        String *p_Output)
    {
#ifdef _WIN32
      STARTUPINFOA l_StartupInfo = {};
      l_StartupInfo.cb = sizeof(l_StartupInfo);

      HANDLE l_ReadPipe = nullptr;
      HANDLE l_WritePipe = nullptr;

      if (p_Output) {
        SECURITY_ATTRIBUTES l_Sa = {};
        l_Sa.nLength = sizeof(l_Sa);
        l_Sa.bInheritHandle = TRUE;
        CreatePipe(&l_ReadPipe, &l_WritePipe, &l_Sa, 0);
        SetHandleInformation(l_ReadPipe, HANDLE_FLAG_INHERIT, 0);

        l_StartupInfo.dwFlags |= STARTF_USESTDHANDLES;
        l_StartupInfo.hStdOutput = l_WritePipe;
        l_StartupInfo.hStdError = l_WritePipe;
        l_StartupInfo.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
      }

      if (p_HideWindow) {
        l_StartupInfo.dwFlags |= STARTF_USESHOWWINDOW;
        l_StartupInfo.wShowWindow = SW_HIDE;
      }

      PROCESS_INFORMATION l_ProcessInfo = {};
      String l_Command = p_Command;
      if (!CreateProcessA(nullptr, l_Command.data(), nullptr, nullptr,
                          p_Output ? TRUE : FALSE,
                          p_HideWindow ? CREATE_NO_WINDOW : 0,
                          nullptr, nullptr, &l_StartupInfo,
                          &l_ProcessInfo)) {
        if (l_ReadPipe)
          CloseHandle(l_ReadPipe);
        if (l_WritePipe)
          CloseHandle(l_WritePipe);
        return -1;
      }

      if (p_Output) {
        CloseHandle(l_WritePipe);
        char l_Buf[4096];
        DWORD l_BytesRead;
        while (ReadFile(l_ReadPipe, l_Buf, sizeof(l_Buf) - 1,
                        &l_BytesRead, nullptr) &&
               l_BytesRead > 0) {
          l_Buf[l_BytesRead] = '\0';
          *p_Output += l_Buf;
        }
        CloseHandle(l_ReadPipe);
      }

      WaitForSingleObject(l_ProcessInfo.hProcess, INFINITE);

      DWORD l_ExitCode = 0;
      GetExitCodeProcess(l_ProcessInfo.hProcess, &l_ExitCode);
      CloseHandle(l_ProcessInfo.hThread);
      CloseHandle(l_ProcessInfo.hProcess);
      return static_cast<int>(l_ExitCode);
#else
      (void)p_HideWindow;
      if (p_Output) {
        FILE *l_Pipe = popen(p_Command.c_str(), "r");
        if (!l_Pipe)
          return -1;
        char l_Buf[4096];
        while (fgets(l_Buf, sizeof(l_Buf), l_Pipe)) {
          *p_Output += l_Buf;
        }
        return pclose(l_Pipe);
      }
      return system(p_Command.c_str());
#endif
    }

    void tick_handle_reference_resolvers(const float p_Delta);

    void tick(float p_Delta)
    {
      FileSystem::tick(p_Delta);
      AssetManager::tick(p_Delta);
      tick_handle_reference_resolvers(p_Delta);

      if (g_MainWindowCreated) {
        SDL_Event e;

        while (SDL_PollEvent(&e) != 0) {
          // close the window when user alt-f4s or clicks the X button
          if (e.type == SDL_QUIT)
            g_MainWindow.shouldClose = true;

          if (e.type == SDL_WINDOWEVENT) {
            if (e.window.event == SDL_WINDOWEVENT_MINIMIZED) {
              g_MainWindow.minimized = true;
            }
            if (e.window.event == SDL_WINDOWEVENT_RESTORED) {
              g_MainWindow.minimized = false;
            }
            if (e.window.event == SDL_WINDOWEVENT_CLOSE &&
                e.window.windowID ==
                    SDL_GetWindowID(g_MainWindow.sdlwindow)) {
              g_MainWindow.shouldClose = true;
            }
          }

          for (u32 i = 0;
               i < Window::get_main_window().eventCallbacks.size();
               ++i) {
            Window::get_main_window().eventCallbacks[i](&e);
          }
        }

        // do not draw if we are minimized
        if (g_MainWindow.minimized) {
          // throttle the speed to avoid the endless spinning
          std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
      }
    }

    void cleanup()
    {
      if (g_MainWindowCreated) {
        SDL_DestroyWindow(g_MainWindow.sdlwindow);
      }

      AssetManager::cleanup();
      JobManager::cleanup();

      cleanup_engine();

      // Reached only when the shutdown went through, a crash before
      // this leaves the file for the crash reporter
      remove_run_context();
    }

    const Project &get_project()
    {
      return g_Project;
    }

    String get_executable_directory()
    {
      const String l_Path = get_executable_path();
      if (l_Path.empty()) {
        return "";
      }

      const size_t l_LastSlash = l_Path.find_last_of('/');
      if (l_LastSlash == String::npos) {
        return "";
      }
      return l_Path.substr(0, l_LastSlash);
    }

    String find_engine_root(EngineSource *p_OutSource)
    {
      if (p_OutSource) {
        *p_OutSource = EngineSource::Unknown;
      }

      const String l_ExeDirectory = get_executable_directory();
      if (l_ExeDirectory.empty()) {
        return "";
      }

      // Installed and bundled engines keep their binaries in
      // <engine>/bin
      const size_t l_LastSlash = l_ExeDirectory.find_last_of('/');
      if (l_LastSlash == String::npos) {
        return "";
      }
      const String l_Parent = l_ExeDirectory.substr(0, l_LastSlash);
      if (FileIO::is_directory((l_Parent + "/LowData").c_str())) {
        if (p_OutSource) {
          *p_OutSource = EngineSource::Packaged;
        }
        return l_Parent;
      }

#ifdef LOW_ENGINE_SOURCE_ROOT
      if (p_OutSource) {
        *p_OutSource = EngineSource::Source;
      }
      return LOW_ENGINE_SOURCE_ROOT;
#else
      return "";
#endif
    }

    static std::filesystem::path to_path(StringView p_Path)
    {
      return std::filesystem::path(std::u8string(
          reinterpret_cast<const char8_t *>(p_Path.data()),
          p_Path.size()));
    }

    static String from_path(const std::filesystem::path &p_Path)
    {
      const std::u8string l_Path = p_Path.generic_u8string();
      return String(reinterpret_cast<const char *>(l_Path.data()),
                    l_Path.size());
    }

    static bool
    has_project_file(const std::filesystem::path &p_Directory)
    {
      std::error_code l_Error;
      return std::filesystem::is_regular_file(
          p_Directory / "project.yaml", l_Error);
    }

    String find_project_root(StringView p_StartDirectory)
    {
      std::error_code l_Error;
      std::filesystem::path l_Directory =
          std::filesystem::weakly_canonical(to_path(p_StartDirectory),
                                            l_Error);
      if (l_Error) {
        return "";
      }

      while (true) {
        if (has_project_file(l_Directory)) {
          return from_path(l_Directory);
        }
        // The root is its own parent
        const std::filesystem::path l_Parent =
            l_Directory.parent_path();
        if (l_Parent == l_Directory) {
          return "";
        }
        l_Directory = l_Parent;
      }
    }

    String to_project_relative_path(StringView p_Path)
    {
      const String l_Path = PathHelper::normalize(String(p_Path));
      const String l_RootPrefix = get_project().rootPath + "/";
      if (StringHelper::begins_with(l_Path, l_RootPrefix)) {
        return l_Path.substr(l_RootPrefix.size());
      }
      return l_Path;
    }

    String from_project_relative_path(StringView p_Path)
    {
      String l_Path = PathHelper::normalize(String(p_Path));
      if (l_Path.empty() || to_path(l_Path).is_absolute()) {
        return l_Path;
      }
      while (StringHelper::begins_with(l_Path, "./")) {
        l_Path = l_Path.substr(2);
      }
      return get_project().rootPath + "/" + l_Path;
    }

    bool is_inside_project(StringView p_Path)
    {
      return StringHelper::begins_with(
          from_project_relative_path(p_Path),
          get_project().rootPath + "/");
    }

    String resolve_project_path(StringView p_Path)
    {
      std::error_code l_Error;
      std::filesystem::path l_Path =
          std::filesystem::weakly_canonical(to_path(p_Path), l_Error);
      if (l_Error) {
        return "";
      }

      if (l_Path.filename() == "project.yaml") {
        l_Path = l_Path.parent_path();
      }
      if (!has_project_file(l_Path)) {
        return "";
      }
      return from_path(l_Path);
    }

    ConfigSettings &get_project_settings()
    {
      return g_Project.settings;
    }

    bool save_project_settings()
    {
      const String l_ProjectConfigPath =
          g_Project.rootPath + "/project.yaml";
      // Raw yaml so keys like engine: 2026.6 stay untouched
      Yaml::Node l_ProjectConfig =
          Yaml::load_file(l_ProjectConfigPath.c_str());

      l_ProjectConfig["settings"] =
          g_Project.settings.to_serial_node();
      Yaml::write_file(l_ProjectConfigPath.c_str(), l_ProjectConfig);

      return true;
    }

    namespace {
      static String trim_path_separators(const String &p_Path)
      {
        if (p_Path.empty()) {
          return p_Path;
        }

        u32 l_Start = 0;
        u32 l_End = (u32)p_Path.size();

        while (l_Start < l_End &&
               (p_Path[l_Start] == '/' || p_Path[l_Start] == '\\')) {
          ++l_Start;
        }

        while (l_End > l_Start && (p_Path[l_End - 1] == '/' ||
                                   p_Path[l_End - 1] == '\\')) {
          --l_End;
        }

        return p_Path.substr(l_Start, l_End - l_Start);
      }
    } // namespace

    ProjectPathBuilder::ProjectPathBuilder(String p_RootPath)
    {
      String l_Root = p_RootPath;
      while (!l_Root.empty() &&
             (l_Root.back() == '/' || l_Root.back() == '\\')) {
        l_Root.pop_back();
      }

      m_Builder.append(l_Root);
      m_HasPath = !l_Root.empty();
    }

    ProjectPathBuilder &
    ProjectPathBuilder::join(const String &p_PathPart)
    {
      String l_Part = trim_path_separators(p_PathPart);
      if (l_Part.empty()) {
        return *this;
      }

      if (m_HasPath) {
        m_Builder.append("/");
      }

      m_Builder.append(l_Part);
      m_HasPath = true;
      return *this;
    }

    ProjectPathBuilder &
    ProjectPathBuilder::join(const char *p_PathPart)
    {
      return join(String(p_PathPart));
    }

    String ProjectPathBuilder::get() const
    {
      return m_Builder.get();
    }

    ProjectPathBuilder::operator String() const
    {
      return get();
    }

    ProjectPathBuilder project_data_path()
    {
      return ProjectPathBuilder(get_project().dataPath);
    }

    ProjectPathBuilder project_managed_path()
    {
      return ProjectPathBuilder(get_project().managedPath);
    }

    ProjectPathBuilder project_visual_script_out_path()
    {
      return ProjectPathBuilder(get_project().visualScriptOut);
    }

    ProjectPathBuilder project_root_path()
    {
      return ProjectPathBuilder(get_project().rootPath);
    }

    ProjectPathBuilder project_asset_cache_path()
    {
      return ProjectPathBuilder(get_project().assetCachePath);
    }

    ProjectPathBuilder project_editor_images_path()
    {
      return ProjectPathBuilder(get_project().editorImagesPath);
    }

    ProjectPathBuilder engine_root_path()
    {
      return ProjectPathBuilder(get_project().engineRootPath);
    }

    ProjectPathBuilder engine_data_path()
    {
      return ProjectPathBuilder(get_project().engineDataPath);
    }

    String project_data_path(const String &p_RelativePath)
    {
      return project_data_path().join(p_RelativePath).get();
    }

    String project_root_path(const String &p_RelativePath)
    {
      return project_root_path().join(p_RelativePath).get();
    }

    String project_managed_path(const String &p_RelativePath)
    {
      return project_managed_path().join(p_RelativePath).get();
    }

    String project_asset_cache_path(const String &p_RelativePath)
    {
      return project_asset_cache_path().join(p_RelativePath).get();
    }

    String project_editor_images_path(const String &p_RelativePath)
    {
      return project_editor_images_path().join(p_RelativePath).get();
    }

    String
    project_visual_script_out_path(const String &p_RelativePath)
    {
      return project_visual_script_out_path()
          .join(p_RelativePath)
          .get();
    }

    String engine_root_path(const String &p_RelativePath)
    {
      return engine_root_path().join(p_RelativePath).get();
    }

    String engine_data_path(const String &p_RelativePath)
    {
      return engine_data_path().join(p_RelativePath).get();
    }

    Window &Window::get_main_window()
    {
      return g_MainWindow;
    }

    void Window::get_size(int *p_Width, int *p_Height)
    {
      SDL_GetWindowSize(sdlwindow, p_Width, p_Height);
    }

    void Window::set_custom_decorations(bool p_Enabled)
    {
      customDecorations = p_Enabled;
#ifndef _WIN32
      SDL_SetWindowBordered(sdlwindow,
                            p_Enabled ? SDL_FALSE : SDL_TRUE);
#endif
#ifdef _WIN32
      if (p_Enabled) {
        install_custom_window_proc(*this);
      } else {
        restore_custom_window_proc(*this);
      }
#endif
      SDL_SetWindowHitTest(
          sdlwindow, p_Enabled ? custom_window_hit_test : nullptr,
          p_Enabled ? this : nullptr);
    }

    void Window::set_custom_title_bar_hit_zones(int p_Height,
                                                int p_InteractiveLeft,
                                                int p_ControlsLeft)
    {
      customTitleBarHeight = p_Height;
      customTitleBarInteractiveLeft = p_InteractiveLeft;
      customTitleBarControlsLeft = p_ControlsLeft;
    }

    void Window::minimize()
    {
#ifdef _WIN32
      if (nativeHandle) {
        SendMessage(static_cast<HWND>(nativeHandle), WM_SYSCOMMAND,
                    SC_MINIMIZE, 0);
        return;
      }
#endif
      SDL_MinimizeWindow(sdlwindow);
    }

    void Window::maximize_or_restore()
    {
#ifdef _WIN32
      if (nativeHandle) {
        HWND l_Hwnd = static_cast<HWND>(nativeHandle);
        SendMessage(l_Hwnd, WM_SYSCOMMAND,
                    IsZoomed(l_Hwnd) ? SC_RESTORE : SC_MAXIMIZE, 0);
        return;
      }
#endif
      if ((SDL_GetWindowFlags(sdlwindow) & SDL_WINDOW_MAXIMIZED) !=
          0) {
        SDL_RestoreWindow(sdlwindow);
      } else {
        SDL_MaximizeWindow(sdlwindow);
      }
    }

    void Window::request_close()
    {
#ifdef _WIN32
      if (nativeHandle) {
        PostMessage(static_cast<HWND>(nativeHandle), WM_CLOSE, 0, 0);
      }
#endif
      shouldClose = true;
    }

    void Window::show()
    {
      SDL_ShowWindow(sdlwindow);
    }

    void Window::hide()
    {
      SDL_HideWindow(sdlwindow);
    }

    bool is_debugger_attached()
    {
#ifdef _WIN32
      return IsDebuggerPresent() != 0;
#else
      return false;
#endif
    }
  } // namespace Util
} // namespace Low
