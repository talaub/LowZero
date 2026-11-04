#include "LowCrashReporter.h"

#include "LowUtilYaml.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winhttp.h>

#include <cstdio>
#include <exception>
#include <fstream>
#include <string>

namespace Low {
  namespace CrashReporter {
    namespace {
      const char *g_Boundary = "----LowCrashBoundary7MA4YWxkTrZu0gW";
      const size_t g_ChunkSize = 64 * 1024;

      struct Part
      {
        Util::String header;
        Util::String inlineData;
        std::filesystem::path filePath;
        u64 dataSize = 0;
        bool isFile = false;

        u64 total() const
        {
          return header.size() + dataSize + 2;
        }
      };

      struct WinHttpHandle
      {
        HINTERNET handle = nullptr;

        explicit WinHttpHandle(HINTERNET p_Handle) : handle(p_Handle)
        {
        }

        ~WinHttpHandle()
        {
          if (handle) {
            WinHttpCloseHandle(handle);
          }
        }
      };

      std::wstring widen(const Util::String &p_Text)
      {
        return make_path(p_Text).wstring();
      }

      Util::String disposition(const char *p_Name,
                               const Util::String &p_FileName)
      {
        Util::String l_Result =
            Util::String("--") + g_Boundary +
            "\r\nContent-Disposition: form-data; name=\"" + p_Name +
            "\"";
        if (!p_FileName.empty()) {
          l_Result += "; filename=\"" + p_FileName + "\"";
        }
        return l_Result;
      }

      Part make_field(const char *p_Name, const Util::String &p_Value)
      {
        Part l_Part;
        l_Part.header = disposition(p_Name, "") + "\r\n\r\n";
        l_Part.inlineData = p_Value;
        l_Part.dataSize = p_Value.size();
        return l_Part;
      }

      Part make_inline_file(const char *p_Name,
                            const Util::String &p_FileName,
                            const char *p_ContentType,
                            const Util::String &p_Data)
      {
        Part l_Part;
        l_Part.header = disposition(p_Name, p_FileName) +
                        "\r\nContent-Type: " + p_ContentType +
                        "\r\n\r\n";
        l_Part.inlineData = p_Data;
        l_Part.dataSize = p_Data.size();
        return l_Part;
      }

      Part make_file(const char *p_Name, const Util::String &p_FileName,
                     const std::filesystem::path &p_Path, u64 p_Size)
      {
        Part l_Part;
        l_Part.header = disposition(p_Name, p_FileName) +
                        "\r\nContent-Type: application/octet-stream"
                        "\r\n\r\n";
        l_Part.filePath = p_Path;
        l_Part.dataSize = p_Size;
        l_Part.isFile = true;
        return l_Part;
      }

      bool write_data(HINTERNET p_Request, const void *p_Data,
                      size_t p_Size, std::atomic<u64> &p_Sent)
      {
        DWORD l_Written = 0;
        if (!WinHttpWriteData(p_Request, p_Data,
                              static_cast<DWORD>(p_Size), &l_Written) ||
            l_Written != p_Size) {
          return false;
        }

        p_Sent += l_Written;
        return true;
      }

      Util::String last_error_text(const char *p_Prefix)
      {
        char l_Buffer[96];
        snprintf(l_Buffer, sizeof(l_Buffer), "%s (error %lu)", p_Prefix,
                 GetLastError());
        return l_Buffer;
      }

      Util::String read_response_text(HINTERNET p_Request)
      {
        char l_Buffer[256] = {};
        DWORD l_Read = 0;
        if (!WinHttpReadData(p_Request, l_Buffer, sizeof(l_Buffer) - 1,
                             &l_Read)) {
          return "";
        }

        Util::String l_Text = l_Buffer;
        while (!l_Text.empty() &&
               (l_Text.back() == '\r' || l_Text.back() == '\n')) {
          l_Text.pop_back();
        }
        return l_Text;
      }
    } // namespace

    UploadTarget load_upload_target(const Util::String &p_ProjectRoot)
    {
      UploadTarget l_Target;
      if (p_ProjectRoot.empty()) {
        return l_Target;
      }

      try {
        const Util::Yaml::Node l_Config = Util::Yaml::load_file(
            (p_ProjectRoot + "/project.yaml").c_str());
        const Util::Yaml::Node l_Node = l_Config["crash_reporting"];
        if (!l_Node.IsDefined() || !l_Node.IsMap()) {
          return l_Target;
        }

        if (l_Node["url"].IsDefined() && l_Node["url"].IsScalar()) {
          l_Target.url = l_Node["url"].as<std::string>().c_str();
        }
        if (l_Node["token"].IsDefined() && l_Node["token"].IsScalar()) {
          l_Target.token = l_Node["token"].as<std::string>().c_str();
        }
      } catch (const std::exception &) {
      }

      return l_Target;
    }

    bool upload_report(const UploadTarget &p_Target,
                       const Util::String &p_Folder, const Json &p_Report,
                       const Util::List<Util::String> &p_FileNames,
                       std::atomic<u64> &p_Sent, std::atomic<u64> &p_Total,
                       const std::atomic<bool> &p_Cancel,
                       Util::String &p_Error, Util::String &p_FriendlyId)
    {
      p_FriendlyId = "";

      Util::List<Part> l_Parts;
      l_Parts.push_back(make_field(
          "report_id",
          p_Report.value("report_id", std::string()).c_str()));
      l_Parts.push_back(make_inline_file(
          "report", "report.json", "application/json",
          p_Report.dump(-1, ' ', false, Json::error_handler_t::replace)
              .c_str()));

      for (const Util::String &i_Name : p_FileNames) {
        const std::filesystem::path i_Path =
            make_path(p_Folder + "/" + i_Name);
        std::error_code i_Error;
        const u64 i_Size = std::filesystem::file_size(i_Path, i_Error);
        if (i_Error) {
          continue;
        }
        l_Parts.push_back(make_file("files[]", i_Name, i_Path, i_Size));
      }

      const Util::String l_Closing =
          Util::String("--") + g_Boundary + "--\r\n";

      u64 l_Total = l_Closing.size();
      for (const Part &i_Part : l_Parts) {
        l_Total += i_Part.total();
      }
      p_Total = l_Total;
      p_Sent = 0;

      if (l_Total > 0xFFFFFFFFull) {
        p_Error = "The report is too large to upload";
        return false;
      }

      URL_COMPONENTS l_Components = {};
      wchar_t l_Host[256] = {};
      wchar_t l_Path[1024] = {};
      wchar_t l_Extra[512] = {};
      l_Components.dwStructSize = sizeof(l_Components);
      l_Components.lpszHostName = l_Host;
      l_Components.dwHostNameLength = 256;
      l_Components.lpszUrlPath = l_Path;
      l_Components.dwUrlPathLength = 1024;
      l_Components.lpszExtraInfo = l_Extra;
      l_Components.dwExtraInfoLength = 512;

      const std::wstring l_UrlWide = widen(p_Target.url);
      if (!WinHttpCrackUrl(l_UrlWide.c_str(), 0, 0, &l_Components)) {
        p_Error = "The crash upload URL in project.yaml is invalid";
        return false;
      }

      const std::wstring l_PathWide =
          std::wstring(l_Path, l_Components.dwUrlPathLength) +
          std::wstring(l_Extra, l_Components.dwExtraInfoLength);

      WinHttpHandle l_Session(WinHttpOpen(
          L"LowEngine Crash Reporter/1.0",
          WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME,
          WINHTTP_NO_PROXY_BYPASS, 0));
      if (!l_Session.handle) {
        p_Error = last_error_text("Could not start the upload");
        return false;
      }

      WinHttpHandle l_Connection(WinHttpConnect(
          l_Session.handle,
          std::wstring(l_Host, l_Components.dwHostNameLength).c_str(),
          l_Components.nPort, 0));
      if (!l_Connection.handle) {
        p_Error = last_error_text("Could not connect to the server");
        return false;
      }

      WinHttpHandle l_Request(WinHttpOpenRequest(
          l_Connection.handle, L"POST", l_PathWide.c_str(), nullptr,
          WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
          l_Components.nScheme == INTERNET_SCHEME_HTTPS
              ? WINHTTP_FLAG_SECURE
              : 0));
      if (!l_Request.handle) {
        p_Error = last_error_text("Could not create the upload request");
        return false;
      }

      WinHttpSetTimeouts(l_Request.handle, 10000, 15000, 60000, 60000);

      const std::wstring l_Headers = widen(
          Util::String("Content-Type: multipart/form-data; boundary=") +
          g_Boundary + "\r\nX-Low-Crash-Token: " + p_Target.token +
          "\r\n");

      if (!WinHttpSendRequest(l_Request.handle, l_Headers.c_str(),
                              static_cast<DWORD>(-1),
                              WINHTTP_NO_REQUEST_DATA, 0,
                              static_cast<DWORD>(l_Total), 0)) {
        p_Error = last_error_text("Could not reach the server");
        return false;
      }

      Util::List<char> l_Chunk;
      l_Chunk.resize(g_ChunkSize);

      for (const Part &i_Part : l_Parts) {
        if (!write_data(l_Request.handle, i_Part.header.c_str(),
                        i_Part.header.size(), p_Sent)) {
          p_Error = last_error_text("The upload was interrupted");
          return false;
        }

        if (i_Part.isFile) {
          std::ifstream i_File(i_Part.filePath, std::ios::binary);
          u64 i_Remaining = i_Part.dataSize;
          while (i_Remaining > 0) {
            if (p_Cancel.load()) {
              p_Error = "Cancelled";
              return false;
            }

            const size_t i_Want = i_Remaining < g_ChunkSize
                                      ? static_cast<size_t>(i_Remaining)
                                      : g_ChunkSize;
            i_File.read(l_Chunk.data(),
                        static_cast<std::streamsize>(i_Want));
            if (static_cast<size_t>(i_File.gcount()) != i_Want) {
              p_Error = "A report file changed while uploading";
              return false;
            }

            if (!write_data(l_Request.handle, l_Chunk.data(), i_Want,
                            p_Sent)) {
              p_Error = last_error_text("The upload was interrupted");
              return false;
            }
            i_Remaining -= i_Want;
          }
        } else if (!write_data(l_Request.handle,
                               i_Part.inlineData.c_str(),
                               i_Part.inlineData.size(), p_Sent)) {
          p_Error = last_error_text("The upload was interrupted");
          return false;
        }

        if (!write_data(l_Request.handle, "\r\n", 2, p_Sent)) {
          p_Error = last_error_text("The upload was interrupted");
          return false;
        }
      }

      if (!write_data(l_Request.handle, l_Closing.c_str(),
                      l_Closing.size(), p_Sent) ||
          !WinHttpReceiveResponse(l_Request.handle, nullptr)) {
        p_Error = last_error_text("The server did not answer");
        return false;
      }

      DWORD l_Status = 0;
      DWORD l_StatusSize = sizeof(l_Status);
      WinHttpQueryHeaders(
          l_Request.handle,
          WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
          WINHTTP_HEADER_NAME_BY_INDEX, &l_Status, &l_StatusSize,
          WINHTTP_NO_HEADER_INDEX);

      if (l_Status < 200 || l_Status >= 300) {
        char l_Message[64];
        snprintf(l_Message, sizeof(l_Message),
                 "The server answered with HTTP %lu", l_Status);
        p_Error = l_Message;

        const Util::String l_Body = read_response_text(l_Request.handle);
        if (!l_Body.empty()) {
          p_Error += ": " + l_Body;
        }
        return false;
      }

      // The server names the report ({"ok":true,"id":12,"friendly_id":"teal-brisk-otter"}).
      // An older server says nothing, then the player just gets no name
      const Util::String l_Answer = read_response_text(l_Request.handle);
      if (!l_Answer.empty()) {
        const Json l_Json = Json::parse(l_Answer.c_str(), nullptr, false);
        if (l_Json.is_object() && l_Json.contains("friendly_id") &&
            l_Json["friendly_id"].is_string()) {
          p_FriendlyId = l_Json["friendly_id"].get<std::string>().c_str();
        }
      }

      return true;
    }
  } // namespace CrashReporter
} // namespace Low
