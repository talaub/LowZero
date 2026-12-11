#pragma once

#include "LowUtilApi.h"
#include "LowUtilContainers.h"
#include "LowUtilName.h"

#include "LowMathVectorUtil.h"

#include <stdint.h>
#include <string>

#define LOW_STR_INNER(x) #x
#define LOW_STR(x) LOW_STR_INNER(x)

#define LOW_LOG_DEBUG                                                \
  Low::Util::Log::begin_log(Low::Util::Log::LogLevel::DEBUG,         \
                            LOW_STR(LOW_MODULE_NAME))
#define LOW_LOG_INFO                                                 \
  Low::Util::Log::begin_log(Low::Util::Log::LogLevel::INFO,          \
                            LOW_STR(LOW_MODULE_NAME))
#define LOW_LOG_WARN                                                 \
  Low::Util::Log::begin_log(Low::Util::Log::LogLevel::WARN,          \
                            LOW_STR(LOW_MODULE_NAME))
#define LOW_LOG_ERROR                                                \
  Low::Util::Log::begin_log(Low::Util::Log::LogLevel::ERROR,         \
                            LOW_STR(LOW_MODULE_NAME))
#define LOW_LOG_PROFILE                                              \
  Low::Util::Log::begin_log(Low::Util::Log::LogLevel::PROFILE,       \
                            LOW_STR(LOW_MODULE_NAME))
#define LOW_LOG_FATAL                                                \
  Low::Util::Log::begin_log(Low::Util::Log::LogLevel::FATAL,         \
                            LOW_STR(LOW_MODULE_NAME))
#define LOW_LOG_TRACE                                                \
  Low::Util::Log::begin_log(Low::Util::Log::LogLevel::TRACE,         \
                            LOW_STR(LOW_MODULE_NAME))

#define LOW_LOG_ERR                                                  \
  Low::Util::Log::begin_log(Low::Util::Log::LogLevel::ERR,           \
                            LOW_STR(LOW_MODULE_NAME))

#define LOW_LOG_END Low::Util::Log::LogLineEnd::LINE_END

#define LOW_NOT_IMPLEMENTED                                          \
  LOW_LOG_ERROR << "Function '" << __FUNCTION__                      \
                << "' not yet implemented." << LOW_LOG_END;

#define LOW_NOT_IMPLEMENTED_WARN                                     \
  LOW_LOG_WARN << "Function '" << __FUNCTION__                       \
               << "' not yet implemented." << LOW_LOG_END

namespace Low {
  namespace Util {
    struct LOW_EXPORT Handle;
    struct Identifier;
    namespace Log {
      namespace LogLevel {
        enum Enum
        {
          INFO,
          DEBUG,
          WARN,
          ERROR,
          ERR,
          PROFILE,
          FATAL,
          TRACE
        };
      }

      enum class LogLineEnd
      {
        LINE_END
      };

      struct LogStream;

      struct LogEntry
      {
        uint8_t level;
        String module;
        uint64_t threadId;
        String threadName;
        time_t time;
        String message;
        bool terminate;
      };

      typedef void (*LogCallback)(const LogEntry &);

      LOW_EXPORT LogStream begin_log(uint8_t p_LogLevel,
                                     const char *p_Module,
                                     bool p_Terminate = false);

      LOW_EXPORT LogStream begin_dead_log(uint8_t p_LogLevel,
                                          const char *p_Module,
                                          bool p_Terminate = false);

      struct LOW_EXPORT LogStream
      {
        friend LogStream begin_log(uint8_t, const char *, bool);
        friend LogStream begin_dead_log(uint8_t, const char *, bool);

        LogStream &operator<<(LogLineEnd p_End);
        LogStream &operator<<(String p_Message);
        LogStream &operator<<(const char *p_Message);
        LogStream &operator<<(std::string p_Message);
        LogStream &operator<<(const Identifier &p_Message);

        LogStream &operator<<(int p_Message);
        LogStream &operator<<(uint32_t p_Message);
        LogStream &operator<<(uint64_t p_Message);
        LogStream &operator<<(float p_Message);
        LogStream &operator<<(bool p_Message);

        LogStream &operator<<(Math::Vector2 p_Vec);
        LogStream &operator<<(Math::Vector3 p_Vec);
        LogStream &operator<<(Math::Vector4 p_Vec);
        LogStream &operator<<(Math::Quaternion p_Quat);
        LogStream &operator<<(Math::UVector2 p_Vec);
        LogStream &operator<<(Math::UVector3 p_Vec);

        LogStream &operator<<(Name p_Name);
        LogStream &operator<<(Handle p_Message);

        const String &get_message() const
        {
          return m_Entry.message;
        }

      private:
        LogEntry m_Entry;
        bool m_Dead = false;
      };

      LOW_EXPORT void register_log_callback(LogCallback p_Callback);
      LOW_EXPORT void set_console_output_enabled(bool p_Enabled);
      LOW_EXPORT void set_current_thread_name(const char *p_Name);
      LOW_EXPORT String get_thread_name(uint64_t p_ThreadId);

      // Sets up the logging thread. Safe to call more than once. Does
      // not write any log file on its own, until enable_file_output()
      // is called entries only go to the console and the callbacks
      LOW_EXPORT void initialize();

      // Starts writing log entries to the given files. An empty path
      // disables that file. With p_Truncate the files are reset
      // first, otherwise new entries are appended to what is already
      // there
      LOW_EXPORT void
      enable_file_output(const String &p_LogFilePath,
                         const String &p_ErrLogFilePath,
                         bool p_Truncate = true);

      void cleanup();

    } // namespace Log
  }   // namespace Util
} // namespace Low
