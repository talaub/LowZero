#include "LowUtilAssert.h"

#include "LowUtil.h"
#include "LowUtilLogger.h"

#include <mutex>
#include <string>
#include <vector>

namespace Low {
  namespace Util {
    namespace Assertion {
      void print_assert(uint8_t p_LogLevel, const char *p_Module,
                        const char *p_Message, const char *p_File, int p_Line,
                        const char *p_Function, bool p_Terminate)
      {
        std::string l_Message = "";
        l_Message += std::string("\x1B[31mASSERTION FAILED\033[0m - ") +
                     p_File + ":" + std::to_string(p_Line);

        if (p_Message) {
          l_Message += std::string(", Message: ") + p_Message;
        }

        Log::begin_log(p_LogLevel, p_Module, p_Terminate)
            << l_Message << LOW_LOG_END;
      }

      static std::mutex g_ExpectMutex;
      static std::vector<ExpectCallback> g_ExpectCallbacks;

      void register_expect_callback(ExpectCallback p_Callback)
      {
        std::lock_guard<std::mutex> l_Lock(g_ExpectMutex);
        g_ExpectCallbacks.push_back(p_Callback);
      }

      bool report_expect(const ExpectFailEvent &p_Event)
      {
        std::string l_Message = "";
        l_Message += std::string("\x1B[33mEXPECT FAILED\033[0m - ") +
                     p_Event.file.c_str() + ":" +
                     std::to_string(p_Event.line) + " (" +
                     p_Event.condition.c_str() + ")";

        if (!p_Event.message.empty()) {
          l_Message += std::string(": ") + p_Event.message.c_str();
        }

        Log::begin_log(Log::LogLevel::ERROR, p_Event.module.c_str(),
                       false)
            << l_Message << LOW_LOG_END;

        std::vector<ExpectCallback> l_Callbacks;
        {
          std::lock_guard<std::mutex> l_Lock(g_ExpectMutex);
          l_Callbacks = g_ExpectCallbacks;
        }

        for (ExpectCallback l_Callback : l_Callbacks) {
          l_Callback(p_Event);
        }

        return is_debugger_attached();
      }
    } // namespace Assertion
  }   // namespace Util
} // namespace Low
