#include "LowUtilLogger.h"
#include "LowUtilVersion.h"

#include <iostream>
#include <stdio.h>
#include <chrono>
#include <ctime>
#include <string.h>
#include <string>
#include <time.h>
#include <thread>
#include <unordered_map>

#include "LowUtil.h"
#include "LowUtilHandle.h"
#include "LowUtilJobManager.h"
#include "LowUtilFileIO.h"

#ifdef _WIN32
#include <io.h>
#endif

namespace Low {
  namespace Util {
    namespace Log {
      List<LogCallback> g_Callbacks;

      JobManager::ThreadPool *g_ThreadPool;

      String g_LogFilePath;
      String g_ErrLogFilePath;
      Mutex g_FilePathMutex;

      Mutex g_PrintMutex;
      Mutex g_ThreadNameMutex;
      std::unordered_map<uint64_t, String> g_ThreadNames;
      bool g_ConsoleOutputEnabled = true;

      static uint64_t get_current_thread_id()
      {
        return static_cast<uint64_t>(
            std::hash<std::thread::id>{}(std::this_thread::get_id()));
      }

      static String get_thread_label(uint64_t p_ThreadId)
      {
        String l_Name = get_thread_name(p_ThreadId);
        if (!l_Name.empty()) {
          return l_Name;
        }

        return std::to_string(p_ThreadId).c_str();
      }

      static void clear_log(const String &p_LogPath,
                            const String &p_Title)
      {

        FileIO::File l_LogFile =
            FileIO::open(p_LogPath.c_str(), FileIO::FileMode::WRITE);

        String l_HeaderString =
            "LowEngine " + p_Title + "\nEngine version: ";
        l_HeaderString += LOW_VERSION_STRING;
        l_HeaderString += "\nEngine build: ";
        l_HeaderString += LOW_ENGINE_BUILD_ID;
        l_HeaderString += "\n----------------------\n";

        FileIO::write_sync(l_LogFile, l_HeaderString);
        FileIO::close(l_LogFile);
      }

      void initialize()
      {
        if (g_ThreadPool) {
          return;
        }

        set_current_thread_name("Main");
        g_ThreadPool = new JobManager::ThreadPool(1);
      }

      void enable_file_output(const String &p_LogFilePath,
                              const String &p_ErrLogFilePath,
                              bool p_Truncate)
      {
        if (p_Truncate) {
          if (!p_LogFilePath.empty()) {
            clear_log(p_LogFilePath, "log output");
          }
          if (!p_ErrLogFilePath.empty()) {
            clear_log(p_ErrLogFilePath, "error output");
          }
        }

        g_FilePathMutex.lock();
        g_LogFilePath = p_LogFilePath;
        g_ErrLogFilePath = p_ErrLogFilePath;
        g_FilePathMutex.unlock();
      }

      void cleanup()
      {
        if (g_ThreadPool) {
          delete g_ThreadPool;
          g_ThreadPool = nullptr;
        }
      }

      void register_log_callback(LogCallback p_Callback)
      {
        g_Callbacks.push_back(p_Callback);
      }

      void set_console_output_enabled(bool p_Enabled)
      {
        g_ConsoleOutputEnabled = p_Enabled;
      }

      void set_current_thread_name(const char *p_Name)
      {
        if (!p_Name || p_Name[0] == '\0') {
          return;
        }

        g_ThreadNameMutex.lock();
        g_ThreadNames[get_current_thread_id()] = p_Name;
        g_ThreadNameMutex.unlock();
      }

      String get_thread_name(uint64_t p_ThreadId)
      {
        String l_Name = "";

        g_ThreadNameMutex.lock();
        auto l_It = g_ThreadNames.find(p_ThreadId);
        if (l_It != g_ThreadNames.end()) {
          l_Name = l_It->second;
        }
        g_ThreadNameMutex.unlock();

        return l_Name;
      }

      static bool should_print_to_console()
      {
        if (!g_ConsoleOutputEnabled) {
          return false;
        }
#ifdef _WIN32
        // A launcher can redirect stdout without attaching a console.
        const int l_StdoutFd = _fileno(stdout);
        if (l_StdoutFd < 0) {
          return false;
        }
        const auto l_Handle = _get_osfhandle(l_StdoutFd);
        return l_Handle != -1 && l_Handle != -2;
#else
        return true;
#endif
      }

      static void print_time(LogEntry &p_Entry)
      {
        struct tm *timeinfo;
        char buffer[80];
        timeinfo = localtime(&p_Entry.time);

        strftime(buffer, 80, "%F %X", timeinfo);

#ifdef LOW_COLOR_LOG
        printf("\x1B[90m%s\033[0m\t", buffer);
#else
        printf("%s\t", buffer);
#endif
      }

      static void print_thread(LogEntry &p_Entry)
      {
        String l_Label = p_Entry.threadName.empty()
                             ? get_thread_label(p_Entry.threadId)
                             : p_Entry.threadName;
#ifdef LOW_COLOR_LOG
        printf("\x1B[35m%s\033[0m\t", l_Label.c_str());
#else
        printf("%s\t", l_Label.c_str());
#endif
      }

      static void print_log_level(uint8_t p_LogLevel)
      {
#ifdef LOW_COLOR_LOG
        if (p_LogLevel == LogLevel::DEBUG) {
          printf("\x1B[96mDEBUG\033[0m\t");
        } else if (p_LogLevel == LogLevel::INFO) {
          printf("\x1B[92mINFO \033[0m\t");
        } else if (p_LogLevel == LogLevel::WARN) {
          printf("\x1B[33mWARN \033[0m\t");
        } else if (p_LogLevel == LogLevel::ERROR) {
          printf("\x1B[31mERROR \033[0m\t");
        } else if (p_LogLevel == LogLevel::FATAL) {
          printf("\x1B[31mFATAL \033[0m\t");
        } else if (p_LogLevel == LogLevel::PROFILE) {
          printf("\x1B[35mPRFLR\033[0m\t");
        } else if (p_LogLevel == LogLevel::TRACE) {
          printf("\x1B[94mTRACE\033[0m\t");
        }
#else
        if (p_LogLevel == LogLevel::DEBUG) {
          printf("DEBUG\t");
        } else if (p_LogLevel == LogLevel::INFO) {
          printf("INFO \t");
        } else if (p_LogLevel == LogLevel::WARN) {
          printf("WARN \t");
        } else if (p_LogLevel == LogLevel::ERROR) {
          printf("ERROR \t");
        } else if (p_LogLevel == LogLevel::FATAL) {
          printf("FATAL \t");
        } else if (p_LogLevel == LogLevel::PROFILE) {
          printf("PRFLR\t");
        } else if (p_LogLevel == LogLevel::TRACE) {
          printf("TRACE\t");
        }
#endif
      }

      static void print_module(LogEntry &p_Entry)
      {
        char l_ModBuffer[13];
        for (uint32_t i = 0u; i < 13; ++i) {
          l_ModBuffer[i] = '\0';
          if (i < 12) {
            l_ModBuffer[i] = ' ';
          }
        }

        for (uint32_t i = 0u; i < p_Entry.module.size(); ++i) {
          if (i == 12) {
            break;
          }
          l_ModBuffer[i] = p_Entry.module[i];
        }

#ifdef LOW_COLOR_LOG
        printf("\x1B[90m[%s]\033[0m ", l_ModBuffer);
#else
        printf("[%s] ", l_ModBuffer);
#endif
      }

      LogStream begin_dead_log(uint8_t p_LogLevel,
                               const char *p_Module, bool p_Terminate)
      {
        LogStream l_LogStream;
        l_LogStream.m_Entry = LogEntry();

        l_LogStream.m_Dead = true;

        l_LogStream.m_Entry.terminate = p_Terminate;
        if (p_LogLevel == LogLevel::ERR) {
          l_LogStream.m_Entry.level = LogLevel::ERROR;
        } else {
          l_LogStream.m_Entry.level = p_LogLevel;
        }
        l_LogStream.m_Entry.module = p_Module;
        time(&l_LogStream.m_Entry.time);

        l_LogStream.m_Entry.threadId = get_current_thread_id();
        l_LogStream.m_Entry.threadName =
            get_thread_label(l_LogStream.m_Entry.threadId);

        return l_LogStream;
      }

      LogStream begin_log(uint8_t p_LogLevel, const char *p_Module,
                          bool p_Terminate)
      {
        LogStream l_LogStream;
        l_LogStream.m_Entry = LogEntry();

        l_LogStream.m_Dead = false;

        l_LogStream.m_Entry.terminate = p_Terminate;
        if (p_LogLevel == LogLevel::ERR) {
          l_LogStream.m_Entry.level = LogLevel::ERROR;
        } else {
          l_LogStream.m_Entry.level = p_LogLevel;
        }
        l_LogStream.m_Entry.module = p_Module;
        time(&l_LogStream.m_Entry.time);

        l_LogStream.m_Entry.threadId = get_current_thread_id();
        l_LogStream.m_Entry.threadName =
            get_thread_label(l_LogStream.m_Entry.threadId);

        return l_LogStream;
      }

      static void log_to_file(LogEntry p_Entry)
      {
        if (p_Entry.level == LogLevel::TRACE) {
          return;
        }

        g_FilePathMutex.lock();
        const String l_LogFilePath = g_LogFilePath;
        const String l_ErrLogFilePath = g_ErrLogFilePath;
        g_FilePathMutex.unlock();

        // File output is not enabled (yet)
        if (l_LogFilePath.empty()) {
          return;
        }

        FileIO::File l_LogFile = FileIO::open(
            l_LogFilePath.c_str(), FileIO::FileMode::APPEND);

        struct tm *timeinfo;
        char buffer[80];
        timeinfo = localtime(&p_Entry.time);

        strftime(buffer, 80, "%F %X", timeinfo);

        String l_Content = "";
        l_Content += buffer;
        l_Content += "\t";
        l_Content += p_Entry.threadName.empty()
                         ? get_thread_label(p_Entry.threadId)
                         : p_Entry.threadName;
        l_Content += "\t";

        if (p_Entry.level == LogLevel::DEBUG) {
          l_Content += "DEBUG\t";
        } else if (p_Entry.level == LogLevel::INFO) {
          l_Content += "INFO \t";
        } else if (p_Entry.level == LogLevel::WARN) {
          l_Content += "WARN \t";
        } else if (p_Entry.level == LogLevel::ERROR) {
          l_Content += "ERROR \t";
        } else if (p_Entry.level == LogLevel::FATAL) {
          l_Content += "FATAL \t";
        } else if (p_Entry.level == LogLevel::PROFILE) {
          l_Content += "PRFLR\t";
        } else if (p_Entry.level == LogLevel::TRACE) {
          l_Content += "TRACE\t";
        }

        char l_ModBuffer[13];
        for (uint32_t i = 0u; i < 13; ++i) {
          l_ModBuffer[i] = '\0';
          if (i < 12) {
            l_ModBuffer[i] = ' ';
          }
        }

        for (uint32_t i = 0u; i < p_Entry.module.size(); ++i) {
          if (i == 12) {
            break;
          }
          l_ModBuffer[i] = p_Entry.module[i];
        }

        l_Content += "[";
        l_Content += l_ModBuffer;
        l_Content += "] - ";
        l_Content += p_Entry.message;

        l_Content += "\n";

        FileIO::write_sync(l_LogFile, l_Content);

        FileIO::close(l_LogFile);

        if (!l_ErrLogFilePath.empty() &&
            (p_Entry.level == LogLevel::ERROR ||
             p_Entry.level == LogLevel::FATAL ||
             p_Entry.level == LogLevel::ERR)) {
          FileIO::File l_LogFile = FileIO::open(
              l_ErrLogFilePath.c_str(), FileIO::FileMode::APPEND);
          FileIO::write_sync(l_LogFile, l_Content);

          FileIO::close(l_LogFile);
        }
      }

      LogStream &LogStream::operator<<(LogLineEnd p_LineEnd)
      {
        if (m_Dead) {
          return *this;
        }
        g_PrintMutex.lock();
        if (should_print_to_console()) {
          print_time(m_Entry);
          print_thread(m_Entry);
          print_log_level(m_Entry.level);
          print_module(m_Entry);
          printf("- %s\n", m_Entry.message.c_str());
          fflush(stdout);
        }

        for (uint32_t i = 0u; i < g_Callbacks.size(); ++i) {
          g_Callbacks[i](m_Entry);
        }

        g_PrintMutex.unlock();

        LogEntry l_Entry = m_Entry;
        g_ThreadPool->enqueue([l_Entry] { log_to_file(l_Entry); });

        if (m_Entry.terminate) {
          delete g_ThreadPool;
          g_ThreadPool = nullptr;
        }

        return *this;
      }

      LogStream &LogStream::operator<<(String p_Message)
      {
        m_Entry.message += p_Message;
        return *this;
      }

      LogStream &LogStream::operator<<(const char *p_Message)
      {
        return *this << String(p_Message);
      }

      LogStream &LogStream::operator<<(std::string p_Message)
      {
        return *this << String(p_Message.c_str());
      }

      LogStream &LogStream::operator<<(Name p_Name)
      {
        return *this << p_Name.c_str();
      }

      LogStream &
      LogStream::operator<<(const TypeIdentifier &p_Message)
      {
        return *this << static_cast<String>(p_Message);
      }

      LogStream &LogStream::operator<<(Handle p_Message)
      {
        if (Handle::is_registered_type(p_Message.get_type())) {
          RTTI::TypeInfo &l_TypeInfo =
              Handle::get_type_info(p_Message.get_type());
          return *this << l_TypeInfo.name
                       << "(Index: " << p_Message.get_index()
                       << ", Generation: "
                       << p_Message.get_generation() << ", Alive: "
                       << l_TypeInfo.is_alive(p_Message) << ")";
        } else {
          return *this << "Handle"
                       << "(Index: " << p_Message.get_index()
                       << ", Generation: "
                       << p_Message.get_generation()
                       << ", Type: " << p_Message.get_type() << ")";
        }
      }

      LogStream &LogStream::operator<<(int p_Message)
      {
        return *this << std::to_string(p_Message);
      }

      LogStream &LogStream::operator<<(uint32_t p_Message)
      {
        return *this << std::to_string(p_Message);
      }

      LogStream &LogStream::operator<<(uint64_t p_Message)
      {
        return *this << std::to_string(p_Message);
      }

      LogStream &LogStream::operator<<(float p_Message)
      {
        return *this << std::to_string(p_Message);
      }

      LogStream &LogStream::operator<<(bool p_Message)
      {
        if (p_Message) {
          return *this << "true";
        } else {
          return *this << "false";
        }
      }

      LogStream &LogStream::operator<<(Math::Vector2 p_Vec)
      {
        return *this << "Vector2(" << p_Vec.x << ", " << p_Vec.y
                     << ")";
      }

      LogStream &LogStream::operator<<(Math::Vector3 p_Vec)
      {
        return *this << "Vector3(" << p_Vec.x << ", " << p_Vec.y
                     << ", " << p_Vec.z << ")";
      }

      LogStream &LogStream::operator<<(Math::Vector4 p_Vec)
      {
        return *this << "Vector4(" << p_Vec.x << ", " << p_Vec.y
                     << ", " << p_Vec.z << ", " << p_Vec.w << ")";
      }

      LogStream &LogStream::operator<<(Math::Quaternion p_Quat)
      {
        return *this << "Quaternion(" << p_Quat.x << ", " << p_Quat.y
                     << ", " << p_Quat.z << ", " << p_Quat.w << ")";
      }

      LogStream &LogStream::operator<<(Math::UVector2 p_Vec)
      {
        return *this << "UVector2(" << p_Vec.x << ", " << p_Vec.y
                     << ")";
      }

      LogStream &LogStream::operator<<(Math::UVector3 p_Vec)
      {
        return *this << "UVector3(" << p_Vec.x << ", " << p_Vec.y
                     << ", " << p_Vec.z << ")";
      }
    } // namespace Log
  }   // namespace Util
} // namespace Low
