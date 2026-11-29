#include "LowEditorMainWindow.h"
#include "LowEditorThemeWidget.h"
#include "LowEditorUiWidgetEditor.h"
#include "LowUtilLogger.h"
#include "LowUtilVersion.h"

#include <iostream>

#include "LowMath.h"
#include "imgui.h"
#include "imgui_internal.h"

#include "IconsCodicons.h"
#include "IconsFontAwesome5.h"
#include "IconsLucide.h"

#include "LowGui.h"
#include "LowGuiIcons.h"
#include "LowGuiThemes.h"

#include "LowEditorLogWidget.h"
#include "LowEditorSettingsWidget.h"
#include "LowEditorRenderViewWidget.h"
#include "LowEditorDetailsWidget.h"
#include "LowEditorProfilerWidget.h"
#include "LowEditorEditingWidget.h"
#include "LowEditorAssetWidget.h"
#include "LowEditorThemeWidget.h"
#include "LowEditorSceneWidget.h"
#include "LowEditorChangeWidget.h"
#include "LowEditorRegionWidget.h"
#include "LowEditorGui.h"
#include "LowEditorResourceProcessorImage.h"
#include "LowEditorResourceProcessorMesh.h"
#include "LowEditorSaveHelper.h"
#include "LowEditorMetadata.h"
#include "LowEditorCommonOperations.h"
#include "LowEditorResourceWidget.h"
#include "LowEditorTypeManagerWidget.h"
#include "LowEditorScriptingErrorWidget.h"
#include "LowEditorScriptWidget.h"
#include "LowEditorVersionControlWidget.h"
#include "LowEditorEditWidget.h"
#include "LowEditorVisualScriptFileWidget.h"
#include "LowEditorRendererDebugWidget.h"
#include "LowEditorJobWidget.h"
#include "LowEditorNavigationDebugWidget.h"
#include "LowEditor.h"
#include "LowEditorAboutWidget.h"
#include "LowEditorNodeGraph.h"
#include "LowUtil.h"
#include "LowUtilContainers.h"
#include "LowUtilString.h"
#include "LowUtilJobManager.h"
#include "LowUtilFileIO.h"
#include "LowUtilProfiler.h"

#include "LowRenderer.h"
#include "LowRendererEditorImage.h"
#include "LowRendererResourceManager.h"

#include "LowCoreDebugGeometry.h"
#include "LowCoreRigidbody.h"
#include "LowCorePrefabInstance.h"

#include <array>
#include <cctype>
#include <chrono>
#include <cstddef>
#include <cfloat>
#include <cstdio>
#include <functional>
#include <future>
#include <filesystem>
#include <ctype.h>

#if defined(_WIN32)
extern "C" __declspec(dllimport) int __stdcall IsDebuggerPresent();
#endif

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
  namespace Editor {
    const int g_DockSpaceId = 4785;
    bool g_CentralDockOpen = true;

    bool g_GizmosDragged = false;

    Widget *g_FocusedWidget;

    EditingWidget *g_MainViewportWidget;
    DetailsWidget *g_DetailsWidget;
    ScriptWidget *g_ScriptWidget;

    Low::Util::Map<Util::Handle, EditWidget *> g_EditWidgets;
    Low::Util::Map<Util::String, VisualScriptFileWidget *>
        g_VSFileWidgets;

    Low::Util::Map<Util::String, EditorWidget> g_Widgets;

    struct MenuEntry
    {
      Low::Util::String title;
      Low::Util::List<MenuEntry> submenus;
      Low::Util::List<Util::String> widgets;
    };

    Low::Util::List<MenuEntry> g_MenuEntries;

    Helper::SphericalBillboardMaterials g_SphericalBillboardMaterials;

    bool is_debugger_attached()
    {
#ifdef _WIN32
      return IsDebuggerPresent() != 0;
#else
      return false;
#endif
    }

    static Util::String trim_status_text(const Util::String &p_Text)
    {
      size_t l_Begin = 0;
      while (
          l_Begin < p_Text.size() &&
          std::isspace(static_cast<unsigned char>(p_Text[l_Begin]))) {
        l_Begin++;
      }

      size_t l_End = p_Text.size();
      while (l_End > l_Begin &&
             std::isspace(
                 static_cast<unsigned char>(p_Text[l_End - 1]))) {
        l_End--;
      }

      return p_Text.substr(l_Begin, l_End - l_Begin);
    }

    static Util::String
    quote_command_argument(const Util::String &p_Text)
    {
      Util::String l_Result = "\"";
      for (char i_Char : p_Text) {
        if (i_Char == '"') {
          l_Result += "\\\"";
        } else {
          l_Result += i_Char;
        }
      }
      l_Result += "\"";
      return l_Result;
    }

    static Util::String
    run_status_command(const Util::String &p_Command)
    {
#ifdef _WIN32
      Util::String l_Result;
      const int l_Status =
          Util::execute_command(p_Command, true, &l_Result);
      if (l_Status != 0) {
        return "";
      }

      return l_Result;
#else
      std::array<char, 256> l_Buffer;
      Util::String l_Result;

      FILE *l_Pipe = popen(p_Command.c_str(), "r");
      if (!l_Pipe) {
        return "";
      }

      while (fgets(l_Buffer.data(), static_cast<int>(l_Buffer.size()),
                   l_Pipe)) {
        l_Result += l_Buffer.data();
      }

      pclose(l_Pipe);

      return l_Result;
#endif
    }

    struct StatusBarGitInfo
    {
      Util::String branch;
      uint32_t modified = 0;
      uint32_t added = 0;
      uint32_t deleted = 0;

      bool has_changes() const
      {
        return modified > 0 || added > 0 || deleted > 0;
      }
    };

    static Util::String get_project_data_pathspec()
    {
      std::filesystem::path l_DataPath(
          Util::get_project().dataPath.c_str());
      std::filesystem::path l_RootPath(
          Util::get_project().rootPath.c_str());
      std::error_code l_Error;
      l_DataPath = std::filesystem::absolute(l_DataPath, l_Error);
      l_RootPath = std::filesystem::absolute(l_RootPath, l_Error);
      std::filesystem::path l_Relative =
          std::filesystem::relative(l_DataPath, l_RootPath, l_Error);

      if (!l_Error && !l_Relative.empty()) {
        return l_Relative.generic_string().c_str();
      }

      return "data";
    }

    static void
    count_status_bar_git_change(const Util::String &p_Status,
                                StatusBarGitInfo &p_Info)
    {
      if (p_Status == "??" ||
          p_Status.find('A') != Util::String::npos) {
        p_Info.added++;
        return;
      }

      if (p_Status.find('D') != Util::String::npos) {
        p_Info.deleted++;
        return;
      }

      if (p_Status.find('M') != Util::String::npos ||
          p_Status.find('R') != Util::String::npos ||
          p_Status.find('U') != Util::String::npos) {
        p_Info.modified++;
      }
    }

    static StatusBarGitInfo refresh_project_git_status()
    {
      StatusBarGitInfo l_Info;
      const Util::String l_ProjectRoot = Util::get_project().rootPath;
      if (l_ProjectRoot.empty()) {
        return l_Info;
      }

      const Util::String l_Command =
          Util::StringBuilder()
              .append("git -C ")
              .append(quote_command_argument(l_ProjectRoot))
              .append(" status --short --branch -- ")
              .append(
                  quote_command_argument(get_project_data_pathspec()))
              .get();
      const Util::String l_Output = run_status_command(l_Command);
      if (l_Output.empty()) {
        return l_Info;
      }

      size_t l_LineStart = 0;
      bool l_ReadBranch = false;
      Util::String l_Branch = "";

      while (l_LineStart < l_Output.size()) {
        size_t l_LineEnd = l_Output.find('\n', l_LineStart);
        if (l_LineEnd == Util::String::npos) {
          l_LineEnd = l_Output.size();
        }

        Util::String l_Line = trim_status_text(
            l_Output.substr(l_LineStart, l_LineEnd - l_LineStart));
        if (!l_Line.empty()) {
          if (!l_ReadBranch && l_Line.rfind("## ", 0) == 0) {
            l_Branch = l_Line.substr(3);
            const size_t l_TrackingStart = l_Branch.find("...");
            if (l_TrackingStart != Util::String::npos) {
              l_Branch = l_Branch.substr(0, l_TrackingStart);
            }

            const size_t l_StatusStart = l_Branch.find(" [");
            if (l_StatusStart != Util::String::npos) {
              l_Branch = l_Branch.substr(0, l_StatusStart);
            }

            l_Branch = trim_status_text(l_Branch);
            l_ReadBranch = true;
          } else {
            count_status_bar_git_change(l_Line.substr(0, 2), l_Info);
          }
        }

        l_LineStart = l_LineEnd + 1;
      }

      if (l_Branch.empty()) {
        return l_Info;
      }

      l_Info.branch = l_Branch;

      return l_Info;
    }

    static StatusBarGitInfo get_project_git_status(float p_Delta)
    {
      static float l_RefreshTimer = 10.0f;
      static StatusBarGitInfo l_CachedStatus;
      static std::future<StatusBarGitInfo> l_PendingRefresh;

      if (l_PendingRefresh.valid() &&
          l_PendingRefresh.wait_for(std::chrono::seconds(0)) ==
              std::future_status::ready) {
        l_CachedStatus = l_PendingRefresh.get();
      }

      l_RefreshTimer += p_Delta;
      if (l_RefreshTimer >= 10.0f && !l_PendingRefresh.valid()) {
        l_RefreshTimer = 0.0f;
        l_PendingRefresh = std::async(std::launch::async, [] {
          return refresh_project_git_status();
        });
      }

      return l_CachedStatus;
    }

    Util::Map<Util::String, EditorWidget> &get_editor_widgets()
    {
      return g_Widgets;
    }

    void open_editor_widget(Widget *p_Widget)
    {
      for (auto it = g_Widgets.begin(); it != g_Widgets.end(); ++it) {
        if (it->second.widget == p_Widget) {
          it->second.open = true;
        }
      }
      save_user_settings();
    }

    void close_editor_widget(Widget *p_Widget)
    {
      for (auto it = g_Widgets.begin(); it != g_Widgets.end(); ++it) {
        if (it->second.widget == p_Widget) {
          it->second.open = false;
        }
      }
      save_user_settings();
    }

    static MenuEntry *
    find_menu_entry(Util::List<Util::String> p_Parts,
                    MenuEntry *p_MenuEntry, bool p_Create = false)
    {
      if (p_Parts.empty() && !p_MenuEntry) {
        return nullptr;
      }

      if (p_Parts.empty() && p_MenuEntry) {
        return p_MenuEntry;
      }

      Util::String l_Title = p_Parts.front();
      p_Parts.erase(p_Parts.begin());

      if (!p_MenuEntry) {
        for (u32 i = 0; i < g_MenuEntries.size(); ++i) {
          if (g_MenuEntries[i].title == l_Title) {
            return find_menu_entry(p_Parts, &g_MenuEntries[i]);
          }
        }
        MenuEntry l_MenuEntry;
        l_MenuEntry.title = l_Title;
        g_MenuEntries.push_back(l_MenuEntry);
        return find_menu_entry(p_Parts, &g_MenuEntries.back());
      }

      for (u32 i = 0; i < p_MenuEntry->submenus.size(); ++i) {
        if (p_MenuEntry->submenus[i].title == l_Title) {
          return find_menu_entry(p_Parts, &p_MenuEntry->submenus[i]);
        }
      }

      MenuEntry l_MenuEntry;
      l_MenuEntry.title = l_Title;
      p_MenuEntry->submenus.push_back(l_MenuEntry);
      return find_menu_entry(p_Parts, &p_MenuEntry->submenus.back());
    }

    static MenuEntry *find_menu_entry(Util::String p_Path,
                                      MenuEntry *p_MenuEntry,
                                      bool p_Create = false)
    {
      Util::List<Util::String> l_Parts;
      Util::StringHelper::split(p_Path, '/', l_Parts);

      return find_menu_entry(l_Parts, p_MenuEntry, p_Create);
    }

    static void render_title_bar_logo()
    {
      Renderer::EditorImage l_Logo =
          Renderer::EditorImage::find_by_name(N(lowlogo_36));
      const float l_MenuOffset = 50.0f;
      const float l_RowHeight = ImGui::GetFrameHeight();
      const ImVec2 l_BlockSize(l_MenuOffset,
                               (l_RowHeight * 2.0f) - 1.0f);
      const ImVec2 l_Size(36.0f, 36.0f);

      if (l_Logo.is_alive() &&
          l_Logo.get_state() == Renderer::TextureState::UNLOADED) {
        Renderer::ResourceManager::load_editor_image(l_Logo);
      }

      ImGuiViewport *l_Viewport = ImGui::GetMainViewport();
      ImDrawList *l_DrawList =
          ImGui::GetForegroundDrawList(l_Viewport);
      const float l_MenuHeight = l_RowHeight;
      ImVec2 l_BackgroundMin = l_Viewport->Pos;
      ImVec2 l_BackgroundMax = l_BackgroundMin + l_BlockSize;
      l_DrawList->AddRectFilled(
          l_BackgroundMin, l_BackgroundMax,
          ImGui::GetColorU32(ImGuiCol_MenuBarBg));
      const ImU32 l_BorderColor = ImGui::GetColorU32(ImGuiCol_Border);
      l_DrawList->AddLine(
          l_BackgroundMin,
          ImVec2(l_BackgroundMax.x, l_BackgroundMin.y),
          l_BorderColor);
      l_DrawList->AddLine(
          l_BackgroundMin,
          ImVec2(l_BackgroundMin.x, l_BackgroundMax.y),
          l_BorderColor);
      l_DrawList->AddLine(
          ImVec2(l_BackgroundMin.x, l_BackgroundMax.y),
          l_BackgroundMax, l_BorderColor);
      l_DrawList->AddLine(
          ImVec2(l_BackgroundMax.x, l_Viewport->Pos.y + l_MenuHeight),
          l_BackgroundMax, l_BorderColor);

      ImVec2 l_ImageMin =
          l_BackgroundMin +
          ImVec2((l_BlockSize.x - l_Size.x) * 0.5f,
                 (l_BlockSize.y - l_Size.y) * 0.5f + 1.0f);
      ImVec2 l_ImageMax = l_ImageMin + l_Size;

      if (l_Logo.is_alive() &&
          l_Logo.get_state() == Renderer::TextureState::LOADED &&
          l_Logo.get_gpu().is_imgui_texture_initialized()) {
        l_DrawList->AddImage(l_Logo.get_gpu().get_imgui_texture_id(),
                             l_ImageMin, l_ImageMax);
      } else {
        l_DrawList->AddRectFilled(l_ImageMin, l_ImageMax,
                                  ImGui::GetColorU32(ImGuiCol_Button),
                                  4.0f);
      }
      ImGui::Dummy(ImVec2(l_MenuOffset, 0.0f));
      ImGui::SameLine();
    }

    static void
    render_title_bar_window_button(const char *p_Label, bool p_Close,
                                   std::function<void()> p_OnClick)
    {
      ImVec4 l_Hover = p_Close ? ImVec4(0.75f, 0.12f, 0.12f, 1.0f)
                               : ImVec4(0.22f, 0.22f, 0.22f, 1.0f);
      ImVec4 l_Active = p_Close ? ImVec4(0.88f, 0.16f, 0.16f, 1.0f)
                                : ImVec4(0.28f, 0.28f, 0.28f, 1.0f);

      ImGui::PushStyleColor(ImGuiCol_Button,
                            ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
      ImGui::PushStyleColor(ImGuiCol_ButtonHovered, l_Hover);
      ImGui::PushStyleColor(ImGuiCol_ButtonActive, l_Active);
      ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 0.0f);
      ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
      if (ImGui::Button(p_Label, ImVec2(46.0f, 0.0f))) {
        p_OnClick();
      }
      ImGui::PopStyleVar(2);
      ImGui::PopStyleColor(3);
    }

    static void render_title_bar_window_controls()
    {
      Util::Window &l_Window = Util::Window::get_main_window();
      SDL_Window *l_SdlWindow = l_Window.sdlwindow;
      const Uint32 l_WindowFlags = SDL_GetWindowFlags(l_SdlWindow);
      const bool l_Maximized =
          (l_WindowFlags & SDL_WINDOW_MAXIMIZED) != 0;

      render_title_bar_window_button(ICON_LC_MINUS, false,
                                     [&] { l_Window.minimize(); });
      ImGui::SameLine(0.0f, 0.0f);
      render_title_bar_window_button(
          l_Maximized ? ICON_LC_MINIMIZE_2 : ICON_LC_MAXIMIZE_2,
          false, [&] { l_Window.maximize_or_restore(); });
      ImGui::SameLine(0.0f, 0.0f);
      render_title_bar_window_button(
          ICON_LC_X, true, [&] { l_Window.request_close(); });
    }

    void register_editor_widget(Low::Util::String p_Path,
                                Widget *p_Widget, bool p_DefaultOpen,
                                bool p_AddToViewMenu)
    {
      Util::List<Util::String> l_Parts;
      Util::StringHelper::split(p_Path, '/', l_Parts);

      EditorWidget l_Widget;
      l_Widget.path = p_Path;
      l_Widget.name = l_Parts.back().c_str();
      l_Widget.open = p_DefaultOpen;
      l_Widget.widget = p_Widget;
      l_Widget.viewMenu = p_AddToViewMenu;

      g_Widgets[p_Path] = l_Widget;

      l_Parts.pop_back();

      MenuEntry *l_MenuEntry =
          find_menu_entry(l_Parts, nullptr, true);
      if (l_MenuEntry) {
        l_MenuEntry->widgets.push_back(l_Widget.path);
        return;
      }

      bool l_Exists = false;
      for (u32 i = 0; i < g_MenuEntries.size(); ++i) {
        if (g_MenuEntries[i].title == "Widgets") {
          l_Exists = true;
          g_MenuEntries[i].widgets.push_back(l_Widget.path);
          break;
        }
      }

      if (!l_Exists) {
        MenuEntry l_MenuEntry;
        l_MenuEntry.title = "Widgets";
        l_MenuEntry.widgets.push_back(l_Widget.path);
        g_MenuEntries.push_back(l_MenuEntry);
      }
    }

    static void schedule_save_scene(Core::Scene p_Scene)
    {
      uint64_t l_SceneId = p_Scene.get_id();

      Util::String l_JobTitle = "Saving scene ";
      l_JobTitle += p_Scene.get_name().c_str();

      register_editor_job(l_JobTitle, [l_SceneId] {
        SaveHelper::save_scene(l_SceneId);
      });
    }

    static void schedule_import_image(Util::String p_Path)
    {
      Util::String l_JobTitle = "Importing image resource";

      register_editor_job(l_JobTitle, [p_Path] {
        ResourceProcessor::Image::Image2D l_Image;
        ResourceProcessor::Image::load_png(p_Path, l_Image);
        Util::String l_FileName = p_Path.substr(
            p_Path.find_last_of('\\') + 1,
            p_Path.find_last_of('.') - p_Path.find_last_of('\\') - 1);
        ResourceProcessor::Image::process(
            Util::get_project().dataPath + "/resources/img2d/" +
                l_FileName,
            l_Image);

        LOW_LOG_INFO << "Image file '" << l_FileName
                     << "' has been successfully imported."
                     << LOW_LOG_END;
      });
    }

    static void schedule_import_mesh(Util::String p_Path)
    {
      Util::String l_JobTitle = "Importing mesh resource";

      register_editor_job(l_JobTitle, [p_Path] {});
    }

    static void render_menu_entry(MenuEntry &p_MenuEntry)
    {
      if (ImGui::BeginMenu(p_MenuEntry.title.c_str())) {
        for (auto it = p_MenuEntry.widgets.begin();
             it != p_MenuEntry.widgets.end(); ++it) {
          EditorWidget &i_Widget = g_Widgets[*it];
          if (!i_Widget.viewMenu) {
            continue;
          }
          if (ImGui::MenuItem(i_Widget.name.c_str(), nullptr,
                              i_Widget.open)) {
            i_Widget.open = !i_Widget.open;
            save_user_settings();
          }
        }
        for (auto it = p_MenuEntry.submenus.begin();
             it != p_MenuEntry.submenus.end(); ++it) {
          render_menu_entry(*it);
        }
        ImGui::EndMenu();
      }
    }

    static void render_title_bar(float p_Delta)
    {
      const float topBarHeight = 40.0f; // Taller than default
      /*
      ImGui::SetNextWindowPos(ImVec2(0, 0));
      ImGui::SetNextWindowSize(
          ImVec2(ImGui::GetIO().DisplaySize.x, topBarHeight));
      ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
      ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
      */

      ImGui::PushStyleColor(
          ImGuiCol_ChildBg,
          Gui::color_to_imvec4(Gui::theme_get_current().menubar));
      ImGui::BeginChild(
          "TopBar", ImVec2(ImGui::GetContentRegionAvail().x, 40.0f),
          true, 0);

      ImGui::PopStyleColor();

      // ImGui::PopStyleVar(2);

      ImGui::BeginGroup();
      ImGui::SetCursorPosY((topBarHeight - 24.0f) *
                           0.5f); // Center icon vertically

      // Example: ImGui::Image for your logo
      /*
      ImGui::Image(Low::Renderer::get_default_texture_id(),
                   ImVec2(24, 24)); // Replace with your ID
      ImGui::SameLine();
      */
      // ImGui::Text("LowEngine"); // Optional name

      ImGui::EndGroup();

      ImGui::SameLine(); // Adjust spacing based on logo size

      // ImGui::SetCursorScreenPos(ImVec2(50, 24.0f));

      if (ImGui::BeginMenu("File")) {
        if (ImGui::MenuItem("Test")) {
        }
        ImGui::EndMenu();
      }
      ImGui::SameLine();
      if (ImGui::BeginMenu("Edit")) {
        if (ImGui::MenuItem("TestEdit")) {
        }
        ImGui::EndMenu();
      }

      ImGui::EndChild();
    }

    static void render_menu_bar(float p_Delta)
    {
      bool l_CreateScene = false;

      // ImGui::Dummy({0.0f, 20.0f});

      // Menu
      if (ImGui::BeginMainMenuBar()) {
        render_title_bar_logo();
        if (ImGui::BeginMenu("Edit")) {
          if (ImGui::MenuItem("Undo", "Ctrl+Z", nullptr)) {
            get_global_changelist().undo();
          }
          if (ImGui::MenuItem("Redo", "Ctrl+Y", nullptr)) {
            get_global_changelist().redo();
          }
          ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Scene")) {
          if (ImGui::MenuItem("New", NULL, nullptr)) {
            l_CreateScene = true;
          }
          if (ImGui::MenuItem("Save", NULL, nullptr)) {
            schedule_save_scene(Core::Scene::get_loaded_scene());
          }
          ImGui::Separator();
          for (auto it = Core::Scene::ms_LivingInstances.begin();
               it != Core::Scene::ms_LivingInstances.end(); ++it) {
            if (ImGui::MenuItem(it->get_name().c_str())) {
              if (!it->is_loaded()) {
                it->load();
                save_user_settings();
              }
            }
          }

          ImGui::EndMenu();
        }

        for (auto it = g_MenuEntries.begin();
             it != g_MenuEntries.end(); ++it) {
          render_menu_entry(*it);
        }

        const Util::Project &l_Project = Util::get_project();
        const bool l_IsSourceBuild =
            l_Project.engineSource == Util::EngineSource::Source;

        const Util::String l_VersionString =
            l_Project.name + " " + l_Project.version;

        const bool l_DebuggerAttached = is_debugger_attached();
        const char *l_SourceLabel = ICON_CI_CODE " SOURCE";
        const char *l_DebuggerLabel =
            ICON_CI_DEBUG_ALT_SMALL " DEBUGGER";
        const float l_SourceSpacing = l_IsSourceBuild ? 14.0f : 0.0f;
        const float l_DebuggerSpacing =
            l_DebuggerAttached ? 16.0f : 0.0f;
        const float l_VersionWidth =
            ImGui::CalcTextSize(l_VersionString.c_str()).x;
        const float l_SourceWidth =
            l_IsSourceBuild ? ImGui::CalcTextSize(l_SourceLabel).x
                            : 0.0f;
        const float l_DebuggerWidth =
            l_DebuggerAttached
                ? ImGui::CalcTextSize(l_DebuggerLabel).x
                : 0.0f;
        const float l_StatusWidth =
            l_VersionWidth + l_SourceSpacing + l_SourceWidth +
            l_DebuggerSpacing + l_DebuggerWidth;

        ImGuiViewport *l_Viewport = ImGui::GetMainViewport();
        ImVec2 l_Cursor = ImGui::GetCursorPos();
        const float l_ControlWidth = 46.0f * 3.0f;
        float l_PointToAchieve = l_Viewport->WorkSize.x -
                                 l_StatusWidth - 12.0f -
                                 l_ControlWidth;
        float l_CurrentMargin = l_Cursor.x;
        float l_Spacing = l_PointToAchieve - l_CurrentMargin;

        if (l_Spacing > 0.0f) {
          ImGui::Dummy({l_Spacing, 0.0f});
        }
        int l_GreyVal = 120;

        ImGui::PushStyleColor(
            ImGuiCol_Text,
            Gui::color_to_imvec4(Gui::theme_get_current().subtext));
        ImGui::PushFont(Gui::Fonts::UI(12));
        ImVec2 cursor = ImGui::GetCursorPos();
        ImGui::SetCursorPos(cursor + ImVec2(0.0f, 3.0f));
        ImGui::TextUnformatted(l_VersionString.c_str());
        ImGui::PopFont();
        ImGui::PopStyleColor();

        if (l_IsSourceBuild) {
          ImGui::SameLine(0.0f, l_SourceSpacing);
          ImGui::PushStyleColor(
              ImGuiCol_Text,
              Gui::color_to_imvec4(Gui::theme_get_current().debug));
          ImGui::PushFont(Gui::Fonts::UI(12));
          cursor = ImGui::GetCursorPos();
          ImGui::SetCursorPos(cursor + ImVec2(0.0f, 3.0f));
          ImGui::TextUnformatted(l_SourceLabel);
          ImGui::PopFont();
          ImGui::PopStyleColor();
        }

        if (l_DebuggerAttached) {
          ImGui::SameLine(0.0f, l_DebuggerSpacing);
          ImGui::PushStyleColor(
              ImGuiCol_Text,
              Gui::color_to_imvec4(Gui::theme_get_current().warning));
          ImGui::PushFont(Gui::Fonts::UI(12));
          cursor = ImGui::GetCursorPos();
          ImGui::SetCursorPos(cursor + ImVec2(0.0f, 3.0f));
          ImGui::TextUnformatted(l_DebuggerLabel);
          ImGui::PopFont();
          ImGui::PopStyleColor();
        }

        const float l_ControlsLeft = l_Viewport->WorkPos.x +
                                     l_Viewport->WorkSize.x -
                                     l_ControlWidth;
        ImGui::SameLine(l_ControlsLeft - l_Viewport->WorkPos.x, 0.0f);
        render_title_bar_window_controls();

        Util::Window::get_main_window()
            .set_custom_title_bar_hit_zones(
                static_cast<int>(ImGui::GetFrameHeight()),
                static_cast<int>(l_Cursor.x),
                static_cast<int>(l_ControlsLeft -
                                 l_Viewport->WorkPos.x));
        ImGui::EndMainMenuBar();
      }

      if (l_CreateScene) {
        ImGui::OpenPopup("Create scene");
      }

      if (ImGui::BeginPopupModal("Create scene")) {
        ImGui::Text("You are about to create a new scene. Please "
                    "select a name.");
        static char l_NameBuffer[255];
        ImGui::InputText("##name", l_NameBuffer, 255);

        ImGui::Separator();
        if (ImGui::Button("Cancel")) {
          ImGui::CloseCurrentPopup();
        }

        ImGui::SameLine();
        if (ImGui::Button("Create")) {
          Util::Name l_Name = LOW_NAME(l_NameBuffer);

          bool l_Ok = true;

          for (auto it = Core::Scene::ms_LivingInstances.begin();
               it != Core::Scene::ms_LivingInstances.end(); ++it) {
            if (l_Name == it->get_name()) {
              LOW_LOG_ERROR
                  << "Cannot create scene. The chosen name '"
                  << l_Name << "' is already in use" << LOW_LOG_END;
              l_Ok = false;
              break;
            }
          }

          if (l_Ok) {
            Core::Scene l_Scene = Core::Scene::make(l_Name);
            l_Scene.load();
            save_user_settings();
          }
          ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
      }
    }

    static Util::String build_status_bar_context()
    {
      Util::String l_Context;

      Core::Scene l_Scene = Core::Scene::get_loaded_scene();
      if (l_Scene.is_alive()) {
        l_Context += ICON_CI_SYMBOL_CLASS " ";
        l_Context += l_Scene.get_name().c_str();
      } else {
        l_Context += ICON_CI_SYMBOL_CLASS " No scene";
      }

      LOW_SELECTION(l_SelectedHandles);
      if (l_SelectedHandles.empty()) {
        l_Context += "    ";
        l_Context += ICON_CI_CIRCLE_SLASH " Nothing selected";
        return l_Context;
      }

      if (l_SelectedHandles.size() > 1) {
        l_Context += "    ";
        l_Context += ICON_CI_VARIABLE_GROUP " Multiple selected";
        return l_Context;
      }

      Util::Handle l_SelectedHandle = l_SelectedHandles[0];

      Util::RTTI::TypeInfo &l_TypeInfo =
          Util::Handle::get_type_info(l_SelectedHandle.get_type());

      if (!l_TypeInfo.is_alive(l_SelectedHandle)) {
        l_Context += "    ";
        l_Context += ICON_CI_CIRCLE_SLASH " Nothing selected";
        return l_Context;
      }

      l_Context += "    ";
      l_Context += ICON_CI_INSPECT " ";

      Core::Entity l_Entity = l_SelectedHandle.get_id();
      if (l_Entity.is_alive()) {
        l_Context += l_Entity.get_name().c_str();
        l_Context += "  ";
        l_Context += LOW_TO_STRING(l_Entity.get_components().size());
        l_Context += " components";
      } else {
        l_Context += l_TypeInfo.name.c_str();
      }

      return l_Context;
    }

    static Util::String build_status_bar_job_text()
    {
      Util::String l_ActiveJobName = get_active_editor_job_name();
      if (l_ActiveJobName.empty()) {
        l_ActiveJobName =
            Util::JobManager::Tracking::get_active_job_label();
      }

      return l_ActiveJobName;
    }

    static Util::String build_status_bar_system_text(float p_Delta)
    {
      static float l_UpdateTimer = 0.0f;
      static float l_AccumulatedDelta = 0.0f;
      static uint32_t l_AccumulatedFrames = 0;
      static float l_DisplayedFrameMs = 0.0f;
      static float l_DisplayedFps = 0.0f;

      l_UpdateTimer += p_Delta;
      l_AccumulatedDelta += p_Delta;
      l_AccumulatedFrames++;

      if (l_UpdateTimer >= 0.25f && l_AccumulatedDelta > 0.0f) {
        l_DisplayedFrameMs =
            (l_AccumulatedDelta /
             static_cast<float>(l_AccumulatedFrames)) *
            1000.0f;
        l_DisplayedFps = static_cast<float>(l_AccumulatedFrames) /
                         l_AccumulatedDelta;
        l_UpdateTimer = 0.0f;
        l_AccumulatedDelta = 0.0f;
        l_AccumulatedFrames = 0;
      }

      char l_FrameText[64];
      std::snprintf(l_FrameText, sizeof(l_FrameText),
                    "%5.1f ms  %4.0f FPS", l_DisplayedFrameMs,
                    l_DisplayedFps);

      return l_FrameText;
    }

    static void open_status_bar_version_control_widget()
    {
      auto l_It = g_Widgets.find(Util::String("Version control"));
      if (l_It == g_Widgets.end()) {
        return;
      }

      l_It->second.open = true;
      save_user_settings();
    }

    static void
    render_status_bar_git_segment(const StatusBarGitInfo &p_Info)
    {
      if (p_Info.branch.empty()) {
        return;
      }

      ImGui::BeginGroup();

      ImGui::PushStyleColor(
          ImGuiCol_Text,
          Gui::color_to_imvec4(Gui::theme_get_current().subtext));
      ImGui::Text(ICON_CI_GIT_BRANCH " %s", p_Info.branch.c_str());
      ImGui::PopStyleColor();

      if (p_Info.modified > 0) {
        ImGui::SameLine(0.0f, 8.0f);
        ImGui::PushStyleColor(
            ImGuiCol_Text,
            Gui::color_to_imvec4(Gui::theme_get_current().warning));
        ImGui::Text(ICON_LC_FILE_PEN " %u", p_Info.modified);
        ImGui::PopStyleColor();
      }

      if (p_Info.added > 0) {
        ImGui::SameLine(0.0f, 8.0f);
        ImGui::PushStyleColor(
            ImGuiCol_Text,
            Gui::color_to_imvec4(Gui::theme_get_current().add));
        ImGui::Text(ICON_LC_FILE_PLUS " %u", p_Info.added);
        ImGui::PopStyleColor();
      }

      if (p_Info.deleted > 0) {
        ImGui::SameLine(0.0f, 8.0f);
        ImGui::PushStyleColor(
            ImGuiCol_Text,
            Gui::color_to_imvec4(Gui::theme_get_current().remove));
        ImGui::Text(ICON_LC_FILE_MINUS " %u", p_Info.deleted);
        ImGui::PopStyleColor();
      }

      ImGui::EndGroup();

      if (ImGui::IsItemHovered()) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        ImGui::SetTooltip("Open version control");
      }

      if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
        open_status_bar_version_control_widget();
      }
    }

    static bool should_show_status_bar_spinner()
    {
      return is_editor_job_in_progress() ||
             Util::JobManager::Tracking::has_active_jobs();
    }

    static bool is_status_bar_job_active(
        const Util::JobManager::Tracking::JobSnapshot &p_Job)
    {
      using namespace Util::JobManager::Background;
      return p_Job.status == JobStatus::Pending ||
             p_Job.status == JobStatus::Running;
    }

    static void render_status_bar_job_popup()
    {
      Gui::Theme &l_Theme = Gui::theme_get_current();
      Util::List<Util::JobManager::Tracking::JobSnapshot> l_Jobs =
          Util::JobManager::Tracking::get_snapshot();

      uint32_t l_ActiveCount = is_editor_job_in_progress() ? 1u : 0u;
      for (const auto &i_Job : l_Jobs) {
        if (is_status_bar_job_active(i_Job)) {
          l_ActiveCount++;
        }
      }

      ImGui::PushFont(Gui::Fonts::UI(12));
      ImGui::PushStyleColor(ImGuiCol_Text,
                            Gui::color_to_imvec4(l_Theme.subtext));
      ImGui::Text("%u active %s", l_ActiveCount,
                  l_ActiveCount == 1 ? "job" : "jobs");
      ImGui::PopStyleColor();
      ImGui::PopFont();

      ImGui::Separator();

      if (l_ActiveCount == 0) {
        ImGui::TextDisabled("No active jobs");
        return;
      }

      if (is_editor_job_in_progress()) {
        ImGui::TextUnformatted(get_active_editor_job_name().c_str());
        ImGui::ProgressBar(-1.0f *
                               static_cast<float>(ImGui::GetTime()),
                           ImVec2(-FLT_MIN, 0.0f), "");
        ImGui::Spacing();
      }

      for (const auto &i_Job : l_Jobs) {
        if (!is_status_bar_job_active(i_Job)) {
          continue;
        }

        ImGui::TextUnformatted(i_Job.label.c_str());
        if (!i_Job.detail.empty()) {
          ImGui::PushStyleColor(
              ImGuiCol_Text, Gui::color_to_imvec4(l_Theme.subtext));
          ImGui::TextUnformatted(i_Job.detail.c_str());
          ImGui::PopStyleColor();
        }

        ImGui::PushStyleColor(ImGuiCol_PlotHistogram,
                              Gui::color_to_imvec4(l_Theme.info));
        ImGui::ProgressBar(i_Job.progress, ImVec2(-FLT_MIN, 0.0f),
                           "");
        ImGui::PopStyleColor();
        ImGui::Spacing();
      }
    }

    static inline void render_status_bar(float p_Delta)
    {
      float height = ImGui::GetFrameHeight();

      ImGui::BeginViewportSideBar(
          "Statusbar", ImGui::GetMainViewport(), ImGuiDir_Down,
          height,
          ImGuiWindowFlags_NoScrollbar |
              ImGuiWindowFlags_NoSavedSettings |
              ImGuiWindowFlags_MenuBar);
      if (ImGui::BeginMenuBar()) {
        const float l_TextYOffset = 2.0f;
        ImVec2 l_StatusCursor = ImGui::GetCursorPos();
        ImGui::SetCursorPos(
            {l_StatusCursor.x, l_StatusCursor.y + l_TextYOffset});

        ImGui::PushFont(Gui::Fonts::UI(12));
        ImGui::PushStyleColor(
            ImGuiCol_Text,
            Gui::color_to_imvec4(Gui::theme_get_current().subtext));
        const Util::String l_ContextText = build_status_bar_context();
        ImGui::TextUnformatted(l_ContextText.c_str());
        ImGui::PopStyleColor();

        const StatusBarGitInfo l_GitInfo =
            get_project_git_status(p_Delta);
        const Util::String l_SystemText =
            build_status_bar_system_text(p_Delta);
        const Util::String l_JobText = build_status_bar_job_text();
        const bool l_ShowSpinner = should_show_status_bar_spinner();
        const float l_GitWidth =
            l_GitInfo.branch.empty()
                ? 0.0f
                : ImGui::CalcTextSize(
                      (Util::String(ICON_CI_GIT_BRANCH " ") +
                       l_GitInfo.branch)
                          .c_str())
                          .x +
                      (l_GitInfo.modified > 0 ? 42.0f : 0.0f) +
                      (l_GitInfo.added > 0 ? 42.0f : 0.0f) +
                      (l_GitInfo.deleted > 0 ? 42.0f : 0.0f) + 20.0f;
        const float l_SystemWidth =
            ImGui::CalcTextSize(l_SystemText.c_str()).x;
        const float l_JobWidth =
            l_ShowSpinner ? ImGui::CalcTextSize(l_JobText.c_str()).x
                          : 0.0f;
        const float l_SpinnerWidth = l_ShowSpinner ? 18.0f : 0.0f;
        const float l_SeparatorWidth = l_ShowSpinner ? 16.0f : 0.0f;
        const float l_RightWidth = l_GitWidth + l_SystemWidth +
                                   l_SpinnerWidth + l_JobWidth +
                                   l_SeparatorWidth;
        const float l_RightPadding = 12.0f;
        const float l_RightX = ImGui::GetWindowContentRegionMax().x -
                               l_RightWidth - l_RightPadding;
        const float l_CurrentX = ImGui::GetCursorPosX();

        if (l_RightX > l_CurrentX) {
          ImGui::SameLine(l_RightX);
        } else {
          ImGui::SameLine();
        }
        l_StatusCursor = ImGui::GetCursorPos();
        ImGui::SetCursorPos(
            {l_StatusCursor.x, l_StatusCursor.y + l_TextYOffset});

        if (l_ShowSpinner) {
          const ImVec2 l_JobSegmentScreenPos =
              ImGui::GetCursorScreenPos();
          ImGui::BeginGroup();
          {
            Gui::spinner("StatusBarJobSpinner", 6.0f, 2.0f,
                         Math::Color(0.0f, 0.7f, 0.73f, 1.0f));
            ImGui::SameLine(0.0f, 6.0f);
            ImGui::PushStyleColor(
                ImGuiCol_Text, Gui::color_to_imvec4(
                                   Gui::theme_get_current().subtext));
            ImGui::TextUnformatted(l_JobText.c_str());
            ImGui::PopStyleColor();
          }
          ImGui::EndGroup();

          if (ImGui::IsItemHovered()) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
          }

          if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
            ImGui::OpenPopup("StatusBarJobsPopup");
          }

          ImGui::SetNextWindowPos(
              ImVec2(l_JobSegmentScreenPos.x,
                     l_JobSegmentScreenPos.y - 6.0f),
              ImGuiCond_Appearing, ImVec2(0.0f, 1.0f));
          ImGui::SetNextWindowSize(ImVec2(360.0f, 0.0f),
                                   ImGuiCond_Appearing);
          if (ImGui::BeginPopup("StatusBarJobsPopup")) {
            render_status_bar_job_popup();
            ImGui::EndPopup();
          }

          ImGui::SameLine(0.0f, 8.0f);
          Gui::VerticalSeparator(3.0f);
          ImGui::SameLine(0.0f, 8.0f);
        }

        render_status_bar_git_segment(l_GitInfo);
        if (!l_GitInfo.branch.empty()) {
          ImGui::SameLine(0.0f, 12.0f);
        }

        ImGui::PushStyleColor(
            ImGuiCol_Text,
            Gui::color_to_imvec4(Gui::theme_get_current().subtext));
        ImGui::TextUnformatted(l_SystemText.c_str());
        ImGui::PopStyleColor();
        ImGui::PopFont();
        ImGui::EndMenuBar();
      }

      ImGui::End();
    }

    static void render_central_docking_space(float p_Delta)
    {
      // We are using the ImGuiWindowFlags_NoDocking flag to make the
      // parent window not dockable into, because it would be
      // confusing to have two docking targets within each others.
      ImGuiWindowFlags window_flags = ImGuiWindowFlags_NoDocking;
      const ImGuiViewport *viewport = ImGui::GetMainViewport();
      static ImGuiDockNodeFlags dockspace_flags =
          ImGuiDockNodeFlags_None;

      ImGui::SetNextWindowPos(viewport->WorkPos);
      ImGui::SetNextWindowSize(viewport->WorkSize);
      ImGui::SetNextWindowViewport(viewport->ID);
      ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
      ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
      window_flags |=
          ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse |
          ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove;
      window_flags |= ImGuiWindowFlags_NoBringToFrontOnFocus |
                      ImGuiWindowFlags_NoNavFocus;

      if (dockspace_flags & ImGuiDockNodeFlags_PassthruCentralNode)
        window_flags |= ImGuiWindowFlags_NoBackground;

      ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,
                          ImVec2(0.0f, 0.0f));
      ImGui::Begin("DockSpace", &g_CentralDockOpen, window_flags);
      ImGui::PopStyleVar(3);
      // render_title_bar(p_Delta);

      ImGuiIO &io = ImGui::GetIO();
      ImGuiID dockspace_id = ImGui::GetID("MyDockSpace");
      ImGui::DockSpace(dockspace_id, ImVec2(0.0f, 0.0f),
                       dockspace_flags);

      ImGui::End();
    }

    static void initialize_spherical_billboard_materials()
    {
      Util::String l_DataPath = Util::get_project().dataPath;

      // TODO: Fix
      /*
      g_SphericalBillboardMaterials.sun =
          Core::DebugGeometry::create_spherical_billboard_material(
              l_DataPath +
              "/_internal/assets/editor_icons/ktx/sun.ktx");
      g_SphericalBillboardMaterials.bulb =
          Core::DebugGeometry::create_spherical_billboard_material(
              l_DataPath +
              "/_internal/assets/editor_icons/ktx/bulb.ktx");
      g_SphericalBillboardMaterials.camera =
          Core::DebugGeometry::create_spherical_billboard_material(
              l_DataPath +
              "/_internal/assets/editor_icons/ktx/camera.ktx");
      g_SphericalBillboardMaterials.region =
          Core::DebugGeometry::create_spherical_billboard_material(
              l_DataPath +
              "/_internal/assets/editor_icons/ktx/region.ktx");
              */
    }

    static void initialize_billboard_materials()
    {
      initialize_spherical_billboard_materials();
    }

    void initialize_main_window()
    {
      Gui::themes_load();

      initialize_billboard_materials();

      LogWidget::initialize();

      register_editor_widget("View/Themes", new ThemeWidget, false);
      g_MainViewportWidget = new EditingWidget();
      register_editor_widget("Viewport", g_MainViewportWidget, true);
      register_editor_widget("Log", new LogWidget(), true);
      register_editor_widget(
          "Edit/User preferences",
          new UserSettingsWidget("User preferences",
                                 Util::user_settings()),
          false);
      g_DetailsWidget = new DetailsWidget();
      register_editor_widget("Details", g_DetailsWidget, true);
      register_widget("Debug/Profiler", new ProfilerWidget());
      register_editor_widget("Assets", new AssetWidget(), true);
      register_editor_widget("Scene", new SceneWidget(), true);
      register_editor_widget("Regions", new RegionWidget(), true);
      register_editor_widget("History", new ChangeWidget());
      // register_editor_widget("Resources", new ResourceWidget());
      register_editor_widget("Scripting errors",

                             new ScriptingErrorWidget, false);
      g_ScriptWidget = new ScriptWidget;
      register_editor_widget("Tools/Code Editor", g_ScriptWidget,
                             false);
      register_editor_widget("Tools/Version control",
                             new VersionControlWidget, false);

      register_widget("Debug/Jobs", new JobWidget(), false);
      register_widget("Debug/Navigation", new NavigationDebugWidget(),
                      false);
      register_widget("Debug/Renderer Debug",
                      new RendererDebugWidget(), false);

      for (auto &it : get_type_metadata()) {
        if (it.second.editor.manager) {
          Util::String i_Path = it.second.name.c_str();
          if (!it.second.editor.managerWidgetPath.empty()) {
            i_Path = it.second.editor.managerWidgetPath;
          }
          register_editor_widget(
              i_Path, new TypeManagerWidget(it.second.typeId));
        }
        if (it.second.isAsset && !it.second.editor.no_asset_delete) {
          Util::StringBuilder i_DeleteActionName;
          i_DeleteActionName.append(it.second.module)
              .append("_")
              .append(it.second.name)
              .append("_delete");
          Low::Editor::TypeEditor::register_action(
              it.second.typeId,
              Low::Editor::TypeAction::init_delete_action(
                  Util::Name::from_string(i_DeleteActionName.get())));
        }
      }

      register_widget("Help/About LowEngine", new AboutWidget);
    }

    static void handle_shortcuts(float p_Delta)
    {
      if (ImGui::GetIO().KeyCtrl) {
        /*
        if (ImGui::IsKeyPressed(ImGuiKey_D)) {
          duplicate({get_selected_handle()});
        }
        */
        if (ImGui::IsKeyPressed(ImGuiKey_S)) {
          schedule_save_scene(Core::Scene::get_loaded_scene());
        }
        if (ImGui::IsKeyPressed(ImGuiKey_Z)) {
          get_global_changelist().undo();
        }
        if (ImGui::IsKeyPressed(ImGuiKey_Y)) {
          get_global_changelist().redo();
        }
      }
    }

    void render_main_window(float p_Delta, Util::EngineState p_State)
    {
      LOW_PROFILE_CPU("MainWindow", "Render");

      render_menu_bar(p_Delta);

      /*
      ImGui::Begin("TestWindow", nullptr, ImGuiWindowFlags_MenuBar);
      if (ImGui::BeginMenuBar()) {
        if (ImGui::BeginMenu("File")) {
          ImGui::MenuItem("New");
          ImGui::MenuItem("Open");
          ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Edit")) {
          ImGui::MenuItem("Undo");
          ImGui::EndMenu();
        }
        ImGui::EndMenuBar();
      }
      ImGui::Text("Content");
      ImGui::End();
      */

      render_status_bar(p_Delta);

      render_central_docking_space(p_Delta);

      static bool l_DisplayVersion = true;

      for (auto it = g_Widgets.begin(); it != g_Widgets.end(); ++it) {
        if (it->second.open) {
          it->second.widget->show(p_Delta);
        }
      }

      for (auto it = g_EditWidgets.begin();
           it != g_EditWidgets.end();) {
        if (it->second->handle_is_alive()) {
          it->second->show(p_Delta);
        }
        if (it->second->is_open()) {
          it++;
        } else {
          if (g_FocusedWidget == it->second) {
            _set_focused_widget(nullptr);
          }
          delete it->second;
          it = g_EditWidgets.erase(it);
        }
      }

      for (auto it = g_VSFileWidgets.begin();
           it != g_VSFileWidgets.end();) {
        it->second->show(p_Delta);
        if (it->second->is_open()) {
          it++;
        } else {
          if (g_FocusedWidget == it->second) {
            _set_focused_widget(nullptr);
          }
          delete it->second;
          it = g_VSFileWidgets.erase(it);
        }
      }

      if (!g_FocusedWidget ||
          !g_FocusedWidget->handle_shortcuts(p_Delta)) {
        handle_shortcuts(p_Delta);
      }
      // ImGui::ShowDemoWindow();

      // ImGui::ShowMetricsWindow();
    }

    Widget *_open_widget_for_handle(Util::Handle p_Handle)
    {
      for (auto it = g_EditWidgets.begin();
           it != g_EditWidgets.end();) {
        if (!it->second->handle_is_alive()) {
          delete it->second;

          it = g_EditWidgets.erase(it);
          continue;
        }

        if (it->first == p_Handle) {
          _set_focused_widget(it->second);
          return it->second;
        }

        it++;
      }

      EditWidget *l_NewWidget = new EditWidget(p_Handle);
      _set_focused_widget(l_NewWidget);
      g_EditWidgets[p_Handle] = l_NewWidget;
    }

    void _open_vs_file(const Util::String &p_Path)
    {
      for (auto &it : g_VSFileWidgets) {
        if (it.first == p_Path) {
          _set_focused_widget(it.second);
          return;
        }
      }

      VisualScriptFileWidget *l_Widget =
          new VisualScriptFileWidget(p_Path);
      _set_focused_widget(l_Widget);
      g_VSFileWidgets[p_Path] = l_Widget;
    }

    DetailsWidget *get_details_widget()
    {
      return g_DetailsWidget;
    }

    EditingWidget *get_editing_widget()
    {
      return g_MainViewportWidget;
    }

    ScriptWidget *get_script_widget()
    {
      return g_ScriptWidget;
    }

    void _set_focused_widget(Widget *p_Widget)
    {
      g_FocusedWidget = p_Widget;
    }

    bool get_gizmos_dragged()
    {
      return g_GizmosDragged;
    }

    void set_gizmos_dragged(bool p_Dragged)
    {
      g_GizmosDragged = p_Dragged;
    }

    void set_widget_open(Util::String p_Path, bool p_Open)
    {
      for (auto &it : g_Widgets) {
        if (it.first == p_Path) {
          it.second.open = p_Open;
        }
      }
    }

    namespace Helper {
      SphericalBillboardMaterials get_spherical_billboard_materials()
      {
        return g_SphericalBillboardMaterials;
      }

    } // namespace Helper
  }   // namespace Editor
} // namespace Low
