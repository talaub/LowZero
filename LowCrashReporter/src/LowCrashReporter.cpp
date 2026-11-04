#include "LowCrashReporter.h"

#include "LowAppHost.h"
#include <imgui.h>

#include "LowGui.h"
#include "LowGuiButtons.h"
#include "LowGuiFonts.h"
#include "LowGuiIcons.h"
#include "LowGuiThemes.h"

#include "LowMath.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <atomic>
#include <thread>

namespace Low {
  namespace CrashReporter {
    const Math::Vector2 g_WindowSize = Math::Vector2(530, 800);

    const float g_Margin = 18.0f;
    const int g_StepsMaxLength = 4096;

    enum class Screen
    {
      Form,
      Sending,
      Failed,
      Sent
    };

    enum UploadState
    {
      UPLOAD_IDLE = 0,
      UPLOAD_RUNNING = 1,
      UPLOAD_DONE = 2,
      UPLOAD_FAILED = 3
    };

    UploadTarget g_Target;
    std::atomic<int> g_UploadState{UPLOAD_IDLE};
    std::atomic<u64> g_UploadSent{0};
    std::atomic<u64> g_UploadTotal{0};
    std::atomic<bool> g_UploadCancel{false};
    Util::String g_UploadError;
    // The name the server gave the report, e.g. teal-brisk-otter
    Util::String g_FriendlyId;
    std::thread g_UploadThread;

    AppHost::Texture g_Logo;
    Screen g_Screen = Screen::Form;

    Util::String g_UserName;
    char g_Steps[g_StepsMaxLength] = {};
    bool g_IncludeLogs = true;
    bool g_IncludeDump = true;

    // Layout state. The steps box fills the space between the
    // sections above it and the footer, so the footer's real height is
    // measured every frame instead of guessed
    float g_FooterHeight = 94.0f;
    float g_StepsBoxEndY = 0.0f;
    bool g_DetailsOpen = false;
    const float g_CallstackHeight = 112.0f;
    int g_CurrentWindowHeight = static_cast<int>(g_WindowSize.y);

    struct InfoRow
    {
      const char *key;
      Util::String value;
    };

    Json g_Report;
    Util::String g_ReportFolder;

    InfoRow g_InfoRows[] = {
        {"Project", ""},
        {"Build", ""},
        {"Engine", ""},
        {"Error", ""},
    };
    Util::List<Util::String> g_Callstack;

    bool g_HasLogs = false;
    bool g_HasDump = false;
    Util::String g_LogsLabel;
    Util::String g_DumpLabel;

    static Util::String json_text(const Json &p_Node, const char *p_Key)
    {
      if (!p_Node.is_object()) {
        return "";
      }

      const auto l_It = p_Node.find(p_Key);
      if (l_It == p_Node.end() || !l_It->is_string()) {
        return "";
      }
      return l_It->get<std::string>().c_str();
    }

    static Util::String format_size(u64 p_Bytes)
    {
      char l_Buffer[32];
      if (p_Bytes >= 1024ull * 1024ull) {
        snprintf(l_Buffer, sizeof(l_Buffer), "%.1f MB",
                 static_cast<double>(p_Bytes) / (1024.0 * 1024.0));
      } else {
        snprintf(l_Buffer, sizeof(l_Buffer), "%llu KB",
                 static_cast<unsigned long long>((p_Bytes + 1023) /
                                                 1024));
      }
      return l_Buffer;
    }

    static u64 file_size(const char *p_Name)
    {
      for (const Json &i_File : g_Report["files"]) {
        if (json_text(i_File, "name") == p_Name) {
          return i_File.value("size", 0ull);
        }
      }
      return 0;
    }

    static Util::String format_frame(const Json &p_Frame)
    {
      char l_Offset[32];
      const Util::String l_Module = json_text(p_Frame, "module");
      const Util::String l_Function = json_text(p_Frame, "function");

      if (!l_Function.empty()) {
        snprintf(l_Offset, sizeof(l_Offset), " + 0x%llX",
                 static_cast<unsigned long long>(
                     p_Frame.value("function_offset", 0ull)));
        return (l_Module.empty() ? Util::String("")
                                 : l_Module + "!") +
               l_Function + l_Offset;
      }

      if (!l_Module.empty()) {
        snprintf(l_Offset, sizeof(l_Offset), " + 0x%llX",
                 static_cast<unsigned long long>(
                     p_Frame.value("rva", 0ull)));
        return l_Module + l_Offset;
      }

      return json_text(p_Frame, "address");
    }

    static void build_view()
    {
      const Json &l_Project = g_Report["project"];
      Util::String l_ProjectText = json_text(l_Project, "name");
      if (l_ProjectText.empty()) {
        l_ProjectText = "Unknown project";
      }
      const Util::String l_ProjectVersion =
          json_text(l_Project, "version");
      if (!l_ProjectVersion.empty()) {
        l_ProjectText += " " + l_ProjectVersion;
      }
      g_InfoRows[0].value = l_ProjectText;

      Util::String l_Build = "unknown";
      if (l_Project.contains("modules") &&
          l_Project["modules"].is_array() &&
          !l_Project["modules"].empty()) {
        const Util::String l_BuildId =
            json_text(l_Project["modules"][0], "project_build_id");
        if (!l_BuildId.empty()) {
          l_Build = l_BuildId;
        }
      }
      g_InfoRows[1].value = l_Build;

      const Util::String l_EngineVersion =
          json_text(g_Report["engine"], "version");
      g_InfoRows[2].value =
          "LowEngine " +
          (l_EngineVersion.empty() ? Util::String("unknown")
                                   : l_EngineVersion);

      const Json &l_Exception = g_Report["exception"];
      if (l_Exception.is_object()) {
        g_InfoRows[3].value = json_text(l_Exception, "code_name") +
                              " (" + json_text(l_Exception, "code") +
                              ")";
      } else {
        g_InfoRows[3].value = "No exception (snapshot)";
      }

      g_Callstack.clear();
      const Json &l_Threads = g_Report["threads"];
      if (l_Threads.is_array() && !l_Threads.empty()) {
        for (const Json &i_Frame : l_Threads[0]["frames"]) {
          g_Callstack.push_back(format_frame(i_Frame));
        }
      }

      const u64 l_LogBytes =
          file_size("low.log") + file_size("lowerr.log");
      g_HasLogs = l_LogBytes > 0;
      g_LogsLabel =
          "Log files  (low.log, lowerr.log - " +
          format_size(l_LogBytes) + ")";

      const u64 l_DumpBytes = file_size("minidump.dmp");
      g_HasDump = l_DumpBytes > 0;
      g_DumpLabel =
          "Crash dump  (minidump.dmp - " + format_size(l_DumpBytes) +
          ")";

      if (g_Report.contains("user")) {
        g_UserName = json_text(g_Report["user"], "name");
        const Util::String l_Note = json_text(g_Report["user"], "note");
        snprintf(g_Steps, sizeof(g_Steps), "%s", l_Note.c_str());
      }
    }

    static ImVec4 to_vec4(const Math::Color &p_Color)
    {
      return Gui::color_to_imvec4(p_Color);
    }

    // Wrapped text in the theme's secondary color
    static void text_dim(const char *p_Text, float p_Size = 16.0f)
    {
      const Gui::Theme &l_Theme = Gui::theme_get_current();

      ImGui::PushFont(Gui::Fonts::UI(p_Size));
      ImGui::PushStyleColor(ImGuiCol_Text, to_vec4(l_Theme.subtext));
      ImGui::PushTextWrapPos(ImGui::GetCursorPos().x +
                             ImGui::GetContentRegionAvail().x);
      ImGui::TextUnformatted(p_Text);
      ImGui::PopTextWrapPos();
      ImGui::PopStyleColor();
      ImGui::PopFont();
    }

    // Single line of text centered horizontally
    static void text_centered(const char *p_Text, ImFont *p_Font,
                              const ImVec4 &p_Color)
    {
      ImGui::PushFont(p_Font);
      const float l_TextWidth = ImGui::CalcTextSize(p_Text).x;
      ImGui::SetCursorPosX(
          ImGui::GetCursorPosX() +
          (ImGui::GetContentRegionAvail().x - l_TextWidth) * 0.5f);
      ImGui::PushStyleColor(ImGuiCol_Text, p_Color);
      ImGui::TextUnformatted(p_Text);
      ImGui::PopStyleColor();
      ImGui::PopFont();
    }

    // Same width Gui::Button computes for its content
    static float button_width(const char *p_Label, bool p_HasIcon)
    {
      float l_Width = ImGui::CalcTextSize(p_Label).x + 20.0f;
      if (p_HasIcon) {
        l_Width += 15.0f + 7.0f;
      }
      return l_Width;
    }

    // A rounded panel, used for the crash summary
    static bool begin_card(const char *p_Id, float p_Height)
    {
      const Gui::Theme &l_Theme = Gui::theme_get_current();

      ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 6.0f);
      ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,
                          ImVec2(14.0f, 12.0f));
      ImGui::PushStyleColor(ImGuiCol_ChildBg,
                            to_vec4(l_Theme.menubar));
      ImGui::PushStyleColor(ImGuiCol_Border, to_vec4(l_Theme.border));

      const bool l_Visible = ImGui::BeginChild(
          p_Id, ImVec2(0.0f, p_Height), ImGuiChildFlags_Borders,
          ImGuiWindowFlags_NoScrollbar);

      ImGui::PopStyleColor(2);
      ImGui::PopStyleVar(2);
      return l_Visible;
    }

    static void end_card()
    {
      ImGui::EndChild();
    }

    static void draw_header()
    {
      const Gui::Theme &l_Theme = Gui::theme_get_current();
      const float l_LogoHeight = 64.0f;

      if (g_Logo.valid()) {
        const float l_LogoWidth =
            l_LogoHeight * (static_cast<float>(g_Logo.width) /
                            static_cast<float>(g_Logo.height));
        ImGui::Image(g_Logo.id, ImVec2(l_LogoWidth, l_LogoHeight));
        ImGui::SameLine(0.0f, 16.0f);
      }

      ImGui::BeginGroup();
      ImGui::Dummy(ImVec2(0.0f, 2.0f));

      ImGui::PushFont(
          Gui::Fonts::UI(30.0f, Gui::Fonts::Weight::Bold));
      ImGui::PushStyleColor(ImGuiCol_Text, to_vec4(l_Theme.error));
      ImGui::TextUnformatted(ICON_LC_TRIANGLE_ALERT);
      ImGui::PopStyleColor();
      ImGui::SameLine(0.0f, 10.0f);
      ImGui::TextUnformatted("LowEngine crashed");
      ImGui::PopFont();

      text_dim("Sorry about that. A crash report was saved on this "
               "computer.",
               15.0f);
      ImGui::EndGroup();

      ImGui::Dummy(ImVec2(0.0f, 4.0f));
    }

    static void draw_summary()
    {
      Gui::SectionHeader(ICON_LC_BUG, "WHAT HAPPENED");

      if (begin_card("##summary", 104.0f)) {
        const Gui::Theme &l_Theme = Gui::theme_get_current();

        for (const InfoRow &i_Row : g_InfoRows) {
          ImGui::PushStyleColor(ImGuiCol_Text,
                                to_vec4(l_Theme.subtext));
          ImGui::TextUnformatted(i_Row.key);
          ImGui::PopStyleColor();

          ImGui::SameLine(96.0f);
          ImGui::TextUnformatted(i_Row.value.c_str());
        }
      }
      end_card();

      ImGui::Dummy(ImVec2(0.0f, 4.0f));

      // Collapsed by default, most people do not care
      g_DetailsOpen = Gui::CollapsibleHeader(
          "Technical details", ICON_LC_CODE,
          Gui::theme_get_current().info, false);
      if (g_DetailsOpen) {
        const Gui::Theme &l_Theme = Gui::theme_get_current();

        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 4.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,
                            ImVec2(10.0f, 8.0f));
        ImGui::PushStyleColor(ImGuiCol_ChildBg,
                              to_vec4(l_Theme.input));
        if (ImGui::BeginChild("##callstack",
                              ImVec2(0.0f, g_CallstackHeight),
                              ImGuiChildFlags_None,
                              ImGuiWindowFlags_HorizontalScrollbar)) {
          ImGui::PushFont(Gui::Fonts::Code(14.0f));
          for (const Util::String &i_Line : g_Callstack) {
            ImGui::TextUnformatted(i_Line.c_str());
          }
          ImGui::PopFont();
        }
        ImGui::EndChild();
        ImGui::PopStyleColor();
        ImGui::PopStyleVar(2);
      }
    }

    static void draw_attachments()
    {
      Gui::SectionHeader(ICON_LC_PAPERCLIP, "ATTACHED TO THE REPORT");

      if (g_HasLogs) {
        Gui::Checkbox(g_LogsLabel.c_str(), &g_IncludeLogs);
      }
      if (g_HasDump) {
        Gui::Checkbox(g_DumpLabel.c_str(), &g_IncludeDump);
      }
    }

    static void draw_name()
    {
      Gui::SectionHeader(ICON_LC_USER, "YOUR NAME (OPTIONAL)");

      ImGui::PushItemWidth(-1.0f);
      Gui::InputText("crash_user_name", g_UserName, 128);
      ImGui::PopItemWidth();

      text_dim("So we know who to ask if we need more details.",
               14.0f);
    }

    static void draw_steps_input(float p_Height)
    {
      const Gui::Theme &l_Theme = Gui::theme_get_current();
      const ImVec2 l_FramePadding(12.0f, 10.0f);

      ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, l_FramePadding);
      ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 4.0f);
      ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
      ImGui::PushStyleColor(ImGuiCol_FrameBg, to_vec4(l_Theme.input));
      ImGui::PushStyleColor(ImGuiCol_FrameBgHovered,
                            to_vec4(l_Theme.input));
      ImGui::PushStyleColor(ImGuiCol_FrameBgActive,
                            to_vec4(l_Theme.input));
      ImGui::PushStyleColor(ImGuiCol_Border, to_vec4(l_Theme.button));

      ImGui::InputTextMultiline(
          "##crash_steps", g_Steps, sizeof(g_Steps),
          ImVec2(-FLT_MIN, p_Height), ImGuiInputTextFlags_None);

      const ImVec2 l_BoxMin = ImGui::GetItemRectMin();
      const float l_BoxWidth = ImGui::GetItemRectSize().x;
      const bool l_Active = ImGui::IsItemActive();

      ImGui::PopStyleColor(4);
      ImGui::PopStyleVar(3);

      // Placeholder with an example, shown while the box is empty
      if (g_Steps[0] == '\0' && !l_Active) {
        const char *l_Placeholder =
            "1. Opened the Level editor\n"
            "2. Selected the player entity\n"
            "3. Pressed Play and walked into the tavern\n"
            "4. The engine closed\n\n"
            "Does it happen every time?";

        ImGui::GetWindowDrawList()->AddText(
            ImGui::GetFont(), ImGui::GetFontSize(),
            ImVec2(l_BoxMin.x + l_FramePadding.x,
                   l_BoxMin.y + l_FramePadding.y),
            Gui::color_to_imcolor(l_Theme.textDisabled),
            l_Placeholder, nullptr,
            l_BoxWidth - (l_FramePadding.x * 2.0f));
      }
    }

    static void draw_steps()
    {
      Gui::SectionHeader(ICON_LC_MESSAGE_SQUARE_TEXT,
                         "WHAT WERE YOU DOING?");

      text_dim("The last few steps before the crash help us the "
               "most: what you clicked, what was open, and whether "
               "it happens every time.",
               15.0f);
      ImGui::Dummy(ImVec2(0.0f, 4.0f));

      // The box takes whatever space is left above the footer
      const float l_Height = LOW_MATH_MAX(
          160.0f, ImGui::GetContentRegionAvail().y - g_FooterHeight);
      draw_steps_input(l_Height);

      // Everything drawn after this point belongs to the footer
      g_StepsBoxEndY = ImGui::GetCursorPosY();

      // Character counter on the right, gentle nudge on the left
      const Gui::Theme &l_Theme = Gui::theme_get_current();
      const bool l_Empty = g_Steps[0] == '\0';

      char l_Counter[32];
      snprintf(l_Counter, sizeof(l_Counter), "%d / %d",
               static_cast<int>(strlen(g_Steps)),
               g_StepsMaxLength - 1);

      ImGui::PushFont(Gui::Fonts::UI(14.0f));
      ImGui::PushStyleColor(
          ImGuiCol_Text,
          to_vec4(l_Empty ? l_Theme.warning : l_Theme.subtext));
      ImGui::TextUnformatted(l_Empty ? "A few short steps are enough."
                                     : "Thank you!");
      ImGui::PopStyleColor();

      ImGui::SameLine();
      ImGui::SetCursorPosX(ImGui::GetCursorPosX() +
                           ImGui::GetContentRegionAvail().x -
                           ImGui::CalcTextSize(l_Counter).x);
      ImGui::PushStyleColor(ImGuiCol_Text,
                            to_vec4(l_Theme.textDisabled));
      ImGui::TextUnformatted(l_Counter);
      ImGui::PopStyleColor();
      ImGui::PopFont();
    }

    static Util::List<Util::String> selected_files()
    {
      Util::List<Util::String> l_Files;
      if (g_HasLogs && g_IncludeLogs) {
        l_Files.push_back("low.log");
        l_Files.push_back("lowerr.log");
      }
      if (g_HasDump && g_IncludeDump) {
        l_Files.push_back("minidump.dmp");
      }
      return l_Files;
    }

    static void begin_upload()
    {
      if (g_UploadThread.joinable()) {
        g_UploadThread.join();
      }

      g_UploadState = UPLOAD_RUNNING;
      g_UploadSent = 0;
      g_UploadTotal = 0;
      g_UploadCancel = false;
      g_FriendlyId = "";

      const Json l_Report = g_Report;
      const Util::List<Util::String> l_Files = selected_files();

      g_UploadThread = std::thread([l_Report, l_Files]() {
        Util::String l_Error;
        Util::String l_FriendlyId;
        const bool l_Success = upload_report(
            g_Target, g_ReportFolder, l_Report, l_Files, g_UploadSent,
            g_UploadTotal, g_UploadCancel, l_Error, l_FriendlyId);

        if (!l_Success) {
          g_UploadError = l_Error;
        } else {
          g_FriendlyId = l_FriendlyId;
        }
        g_UploadState = l_Success ? UPLOAD_DONE : UPLOAD_FAILED;
      });
    }

    static void start_send()
    {
      g_Report["user"] = Json::object(
          {{"name", std::string(g_UserName.c_str())},
           {"note", std::string(g_Steps)}});

      Json l_Attachments = Json::array();
      for (const Util::String &i_Name : selected_files()) {
        l_Attachments.push_back(i_Name.c_str());
      }
      g_Report["attachments"] = l_Attachments;

      if (!g_ReportFolder.empty()) {
        save_report(g_ReportFolder, g_Report);
      }

      if (!g_Target.valid()) {
        g_Screen = Screen::Sent;
        return;
      }

      g_Screen = Screen::Sending;
      begin_upload();
    }

    static void update_upload()
    {
      if (g_Screen != Screen::Sending) {
        return;
      }

      const int l_State = g_UploadState.load();
      if (l_State == UPLOAD_DONE) {
        g_Report["upload"] = Json::object(
            {{"status", "sent"},
             {"friendly_id", std::string(g_FriendlyId.c_str())}});
        save_report(g_ReportFolder, g_Report);
        g_Screen = Screen::Sent;
      } else if (l_State == UPLOAD_FAILED) {
        g_Screen = Screen::Failed;
      }
    }

    static void shutdown_upload()
    {
      g_UploadCancel = true;
      if (g_UploadThread.joinable()) {
        g_UploadThread.join();
      }
    }

    static void draw_footer()
    {
      const Gui::Theme &l_Theme = Gui::theme_get_current();

      ImGui::Dummy(ImVec2(0.0f, 6.0f));

      // Privacy note
      ImGui::PushFont(Gui::Fonts::UI(14.0f));
      ImGui::PushStyleColor(ImGuiCol_Text, to_vec4(l_Theme.subtext));
      ImGui::TextUnformatted(ICON_LC_LOCK);
      ImGui::SameLine(0.0f, 6.0f);
      ImGui::PushTextWrapPos(ImGui::GetCursorPos().x +
                             ImGui::GetContentRegionAvail().x);
      ImGui::TextUnformatted("Reports are only used to fix this "
                             "crash and are never shared.");
      ImGui::PopTextWrapPos();
      ImGui::PopStyleColor();
      ImGui::PopFont();

      ImGui::Dummy(ImVec2(0.0f, 8.0f));

      // Buttons, right aligned
      const float l_Spacing = 8.0f;
      const float l_SkipWidth = button_width("Skip", true);
      const float l_SendWidth = button_width("Send report", true);

      ImGui::SetCursorPosX(ImGui::GetCursorPosX() +
                           ImGui::GetContentRegionAvail().x -
                           (l_SkipWidth + l_SendWidth + l_Spacing));

      if (Gui::Button("Skip", false, ICON_LC_SKIP_FORWARD,
                      l_Theme.subtext)) {
        AppHost::request_quit();
      }

      ImGui::SameLine(0.0f, l_Spacing);

      if (Gui::Button("Send report", false, ICON_LC_SEND,
                      l_Theme.success)) {
        start_send();
      }
    }

    static void draw_form()
    {
      draw_header();
      draw_summary();
      draw_attachments();
      draw_name();
      draw_steps();
      draw_footer();

      // Counter + privacy note + buttons, used for the next frame
      g_FooterHeight = ImGui::GetCursorPosY() - g_StepsBoxEndY;
    }

    static void draw_sending()
    {
      const Gui::Theme &l_Theme = Gui::theme_get_current();

      ImGui::Dummy(ImVec2(0.0f, 150.0f));

      text_centered(
          ICON_LC_SEND,
          Gui::Fonts::UI(72.0f, Gui::Fonts::Weight::Regular),
          to_vec4(l_Theme.info));

      ImGui::Dummy(ImVec2(0.0f, 14.0f));
      text_centered("Sending report...",
                    Gui::Fonts::UI(30.0f, Gui::Fonts::Weight::Bold),
                    to_vec4(l_Theme.text));

      const u64 l_Sent = g_UploadSent.load();
      const u64 l_Total = g_UploadTotal.load();

      ImGui::Dummy(ImVec2(0.0f, 6.0f));
      text_centered(
          (format_size(l_Sent) + " of " + format_size(l_Total)).c_str(),
          Gui::Fonts::UI(16.0f), to_vec4(l_Theme.subtext));

      ImGui::Dummy(ImVec2(0.0f, 20.0f));
      const float l_BarWidth = 300.0f;
      ImGui::SetCursorPosX(
          ImGui::GetCursorPosX() +
          (ImGui::GetContentRegionAvail().x - l_BarWidth) * 0.5f);
      ImGui::ProgressBar(l_Total > 0 ? static_cast<float>(l_Sent) /
                                           static_cast<float>(l_Total)
                                     : 0.0f,
                         ImVec2(l_BarWidth, 8.0f), "");

      ImGui::Dummy(ImVec2(0.0f, 30.0f));
      const float l_CancelWidth = button_width("Cancel", true);
      ImGui::SetCursorPosX(
          ImGui::GetCursorPosX() +
          (ImGui::GetContentRegionAvail().x - l_CancelWidth) * 0.5f);
      if (Gui::Button("Cancel", false, ICON_LC_X, l_Theme.subtext)) {
        g_UploadCancel = true;
      }
    }

    static void draw_failed()
    {
      const Gui::Theme &l_Theme = Gui::theme_get_current();

      ImGui::Dummy(ImVec2(0.0f, 120.0f));

      text_centered(
          ICON_LC_TRIANGLE_ALERT,
          Gui::Fonts::UI(72.0f, Gui::Fonts::Weight::Regular),
          to_vec4(l_Theme.error));

      ImGui::Dummy(ImVec2(0.0f, 14.0f));
      text_centered("Could not send the report",
                    Gui::Fonts::UI(30.0f, Gui::Fonts::Weight::Bold),
                    to_vec4(l_Theme.text));

      ImGui::Dummy(ImVec2(0.0f, 10.0f));
      text_dim(g_UploadError.c_str(), 16.0f);

      ImGui::Dummy(ImVec2(0.0f, 10.0f));
      text_dim(("The report is saved on this computer:\n" +
                g_ReportFolder)
                   .c_str(),
               14.0f);

      ImGui::Dummy(ImVec2(0.0f, 30.0f));
      const float l_Spacing = 8.0f;
      const float l_RetryWidth = button_width("Retry", true);
      const float l_CloseWidth = button_width("Close", true);
      ImGui::SetCursorPosX(
          ImGui::GetCursorPosX() +
          (ImGui::GetContentRegionAvail().x -
           (l_RetryWidth + l_CloseWidth + l_Spacing)) *
              0.5f);

      if (Gui::Button("Retry", false, ICON_LC_SEND, l_Theme.success)) {
        g_Screen = Screen::Sending;
        begin_upload();
      }

      ImGui::SameLine(0.0f, l_Spacing);

      if (Gui::Button("Close", false, ICON_LC_X, l_Theme.subtext)) {
        AppHost::request_quit();
      }
    }

    static void draw_sent()
    {
      const Gui::Theme &l_Theme = Gui::theme_get_current();
      const bool l_Uploaded = g_Target.valid();

      ImGui::Dummy(ImVec2(0.0f, 150.0f));

      text_centered(
          ICON_LC_CIRCLE_CHECK,
          Gui::Fonts::UI(72.0f, Gui::Fonts::Weight::Regular),
          to_vec4(l_Theme.success));

      ImGui::Dummy(ImVec2(0.0f, 14.0f));
      text_centered(l_Uploaded ? "Thank you!" : "Report saved",
                    Gui::Fonts::UI(30.0f, Gui::Fonts::Weight::Bold),
                    to_vec4(l_Theme.text));

      ImGui::Dummy(ImVec2(0.0f, 6.0f));
      if (l_Uploaded) {
        text_centered("Your report helps us fix this crash.",
                      Gui::Fonts::UI(16.0f), to_vec4(l_Theme.subtext));

        // The name of the report, to quote when getting in touch
        if (!g_FriendlyId.empty()) {
          ImGui::Dummy(ImVec2(0.0f, 28.0f));
          text_centered("Your report is called",
                        Gui::Fonts::UI(15.0f), to_vec4(l_Theme.subtext));
          ImGui::Dummy(ImVec2(0.0f, 4.0f));
          text_centered(g_FriendlyId.c_str(),
                        Gui::Fonts::UI(26.0f, Gui::Fonts::Weight::Bold),
                        to_vec4(l_Theme.success));
        }
      } else {
        text_dim("The project has no crash_reporting address in its "
                 "project.yaml, so the report stays on this computer:\n",
                 15.0f);
        text_dim(g_ReportFolder.c_str(), 14.0f);
      }

      ImGui::Dummy(ImVec2(0.0f, 30.0f));
      const float l_CloseWidth = button_width("Close", true);
      ImGui::SetCursorPosX(
          ImGui::GetCursorPosX() +
          (ImGui::GetContentRegionAvail().x - l_CloseWidth) * 0.5f);
      if (Gui::Button("Close", false, ICON_LC_X, l_Theme.subtext)) {
        AppHost::request_quit();
      }
    }

    // Called every frame inside the host's full-window ImGui window.
    // Everything is drawn in a padded child so all widgets get the
    // same margin on the left and right
    void run()
    {
      ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,
                          ImVec2(g_Margin, 14.0f));
      // No scrollbar: the layout always fits the window. The window
      // itself grows when the technical details are open
      ImGui::BeginChild("##crash_root", ImVec2(0.0f, 0.0f),
                        ImGuiChildFlags_AlwaysUseWindowPadding,
                        ImGuiWindowFlags_NoScrollbar |
                            ImGuiWindowFlags_NoScrollWithMouse);
      ImGui::PopStyleVar();

      update_upload();

      if (g_Screen == Screen::Form) {
        draw_form();
      } else if (g_Screen == Screen::Sending) {
        draw_sending();
      } else if (g_Screen == Screen::Failed) {
        draw_failed();
      } else {
        draw_sent();
      }

      ImGui::EndChild();

      const int l_ExtraHeight =
          (g_Screen == Screen::Form && g_DetailsOpen)
              ? static_cast<int>(g_CallstackHeight +
                                 ImGui::GetStyle().ItemSpacing.y)
              : 0;
      const int l_TargetHeight =
          static_cast<int>(g_WindowSize.y) + l_ExtraHeight;
      if (l_TargetHeight != g_CurrentWindowHeight) {
        g_CurrentWindowHeight = l_TargetHeight;
        AppHost::set_window_size(static_cast<int>(g_WindowSize.x),
                                 l_TargetHeight);
      }
    }

    void init()
    {
      g_Logo = AppHost::load_engine_texture(
          "editor/images/lowlogo_90.png");
    }

    static Args parse_args(int p_Argc, char *p_Argv[])
    {
      Args l_Args;

      for (int i = 1; i < p_Argc - 1; ++i) {
        const char *i_Name = p_Argv[i];
        const char *i_Value = p_Argv[i + 1];

        if (strcmp(i_Name, "--context") == 0) {
          l_Args.contextPath = i_Value;
        } else if (strcmp(i_Name, "--pid") == 0) {
          l_Args.pid = static_cast<u32>(strtoul(i_Value, nullptr, 0));
        } else if (strcmp(i_Name, "--exception") == 0) {
          l_Args.exceptionPointers = strtoull(i_Value, nullptr, 0);
        } else if (strcmp(i_Name, "--thread") == 0) {
          l_Args.threadId =
              static_cast<u32>(strtoul(i_Value, nullptr, 0));
        } else if (strcmp(i_Name, "--event") == 0) {
          l_Args.eventName = i_Value;
        } else if (strcmp(i_Name, "--report") == 0) {
          l_Args.reportFolder = i_Value;
        } else {
          continue;
        }
        ++i;
      }

      return l_Args;
    }

    int start(const Args &p_Args)
    {
      if (!p_Args.reportFolder.empty()) {
        if (!load_report(p_Args.reportFolder, g_Report)) {
          fprintf(stderr, "Could not load a report from '%s'\n",
                  p_Args.reportFolder.c_str());
          return 1;
        }
        g_ReportFolder = p_Args.reportFolder;
      } else if (p_Args.pid != 0) {
        g_Report = collect_report(p_Args, g_ReportFolder);
      } else {
        fprintf(stderr,
                "Usage: LowEngine_CrashReporter --pid <pid> "
                "[--context <run_context.yaml>] [--exception <address>] "
                "[--thread <id>] [--event <name>]\n"
                "       LowEngine_CrashReporter --report <folder>\n");
        return 1;
      }

      build_view();
      g_Target = load_upload_target(json_text(g_Report["project"], "root"));

      AppHost::Config l_Config;
      l_Config.title = "Low Crash Reporter";
      l_Config.resizable = false;
      l_Config.fullWindow = true;
      l_Config.width = static_cast<int>(g_WindowSize.x);
      l_Config.height = static_cast<int>(g_WindowSize.y);

      AppHost::Callbacks l_Callbacks;
      l_Callbacks.onFrame = &run;
      l_Callbacks.onInit = &init;
      l_Callbacks.onShutdown = &shutdown_upload;

      return AppHost::run(l_Config, l_Callbacks);
    }

  } // namespace CrashReporter
} // namespace Low

int main(int argc, char *argv[])
{
  return Low::CrashReporter::start(
      Low::CrashReporter::parse_args(argc, argv));
}
