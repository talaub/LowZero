#include "LowCrashReporter.h"

#include <fstream>

#ifdef _WIN32
#include <windows.h>
#endif

namespace Low {
  namespace CrashReporter {
    std::filesystem::path make_path(const Util::String &p_Path)
    {
#ifdef _WIN32
      const int l_Size = MultiByteToWideChar(
          CP_UTF8, 0, p_Path.c_str(), static_cast<int>(p_Path.size()),
          nullptr, 0);
      if (l_Size <= 0) {
        return std::filesystem::path();
      }

      std::wstring l_Wide;
      l_Wide.resize(static_cast<size_t>(l_Size));
      MultiByteToWideChar(CP_UTF8, 0, p_Path.c_str(),
                          static_cast<int>(p_Path.size()), l_Wide.data(),
                          l_Size);
      return std::filesystem::path(l_Wide);
#else
      return std::filesystem::path(p_Path.c_str());
#endif
    }

    bool load_report(const Util::String &p_Folder, Json &p_Report)
    {
      std::ifstream l_File(make_path(p_Folder + "/report.json"),
                           std::ios::binary);
      if (!l_File) {
        return false;
      }

      p_Report = Json::parse(l_File, nullptr, false);
      return !p_Report.is_discarded() && p_Report.is_object();
    }

    bool save_report(const Util::String &p_Folder, const Json &p_Report)
    {
      std::ofstream l_File(make_path(p_Folder + "/report.json"),
                           std::ios::binary);
      if (!l_File) {
        return false;
      }

      l_File << p_Report.dump(2, ' ', false,
                              Json::error_handler_t::replace);
      l_File.close();
      return !l_File.fail();
    }
  } // namespace CrashReporter
} // namespace Low
