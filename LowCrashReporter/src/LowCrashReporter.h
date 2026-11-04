#pragma once

#include "LowUtilContainers.h"

#include "LowMath.h"

#include <atomic>
#include <filesystem>
#include <nlohmann/json.hpp>

namespace Low {
  namespace CrashReporter {
    using Json = nlohmann::json;

    struct Args
    {
      Util::String contextPath;
      u32 pid = 0;
      u64 exceptionPointers = 0;
      u32 threadId = 0;
      Util::String eventName;
      Util::String reportFolder;
    };

    Json collect_report(const Args &p_Args,
                        Util::String &p_OutFolder);

    bool load_report(const Util::String &p_Folder, Json &p_Report);
    bool save_report(const Util::String &p_Folder,
                     const Json &p_Report);

    struct UploadTarget
    {
      Util::String url;
      Util::String token;

      bool valid() const
      {
        return !url.empty() && !token.empty();
      }
    };

    UploadTarget
    load_upload_target(const Util::String &p_ProjectRoot);

    bool
    upload_report(const UploadTarget &p_Target,
                  const Util::String &p_Folder, const Json &p_Report,
                  const Util::List<Util::String> &p_FileNames,
                  std::atomic<u64> &p_Sent, std::atomic<u64> &p_Total,
                  const std::atomic<bool> &p_Cancel,
                  Util::String &p_Error, Util::String &p_FriendlyId);

    std::filesystem::path make_path(const Util::String &p_Path);
  } // namespace CrashReporter
} // namespace Low
