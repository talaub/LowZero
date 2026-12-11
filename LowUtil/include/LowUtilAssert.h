#pragma once

#include "LowUtilApi.h"

#include "LowUtilLogger.h"

#include <atomic>
#include <ctime>

#if defined(_MSC_VER) || defined(_WIN32)
// MSVC / clang-cl on Windows (also plain clang targeting Windows,
// which has no SIGTRAP)
#include <intrin.h>
#define DEBUG_BREAK() __debugbreak()

#elif defined(__has_builtin)
// Clang: prefer the explicit debugtrap if available
#if __has_builtin(__builtin_debugtrap)
#define DEBUG_BREAK() __builtin_debugtrap()
#elif __has_builtin(__builtin_trap)
#define DEBUG_BREAK() __builtin_trap()
#else
#include <signal.h>
#define DEBUG_BREAK() raise(SIGTRAP)
#endif

#elif defined(__GNUC__)
// GCC: use inline asm per-arch, fall back to SIGTRAP
#if defined(__i386__) || defined(__x86_64__)
#define DEBUG_BREAK() __asm__ __volatile__("int3")
#elif defined(__aarch64__)
#define DEBUG_BREAK() __asm__ __volatile__("brk #0")
#elif defined(__arm__)
#define DEBUG_BREAK()                                                \
  __asm__ __volatile__(".inst 0xe7f001f0") /* BKPT 0 */
#else
#include <signal.h>
#define DEBUG_BREAK() raise(SIGTRAP)
#endif

#else
// Very old/unknown compilers
#include <signal.h>
#define DEBUG_BREAK() raise(SIGTRAP)
#endif

namespace Low {
  namespace Util {
    namespace Assertion {
      LOW_EXPORT
      void print_assert(u8 p_LogLevel, const char *p_Module,
                        const char *p_Message, const char *p_File,
                        int p_Line, const char *p_Function,
                        bool p_Terminate);

      struct ExpectFailEvent
      {
        String module;
        String condition;
        String message;
        String file;
        int line;
        String function;
        time_t time;
      };

      typedef void (*ExpectCallback)(const ExpectFailEvent &);

      LOW_EXPORT void
      register_expect_callback(ExpectCallback p_Callback);

      LOW_EXPORT bool report_expect(const ExpectFailEvent &p_Event);

      struct ExpectSite
      {
        constexpr ExpectSite() : m_Fired(false)
        {
        }

        bool try_fire()
        {
          return !m_Fired.exchange(true, std::memory_order_relaxed);
        }

        std::atomic<bool> m_Fired;
      };

      struct ExpectFailure
      {
        ExpectFailure(ExpectSite &p_Site, const char *p_Module,
                      const char *p_Condition, const char *p_File,
                      int p_Line, const char *p_Function)
            : m_Active(p_Site.try_fire()),
              m_Stream(
                  Log::begin_dead_log(Log::LogLevel::ERROR, p_Module))
        {
          if (m_Active) {
            m_Event.module = p_Module;
            m_Event.condition = p_Condition;
            m_Event.file = p_File;
            m_Event.line = p_Line;
            m_Event.function = p_Function;
            time(&m_Event.time);
          }
        }

        ExpectFailure(const ExpectFailure &) = delete;
        ExpectFailure &operator=(const ExpectFailure &) = delete;

        template <typename T>
        ExpectFailure &operator<<(const T &p_Value)
        {
          if (m_Active) {
            m_Stream << p_Value;
          }
          return *this;
        }

        ~ExpectFailure()
        {
          if (!m_Active) {
            return;
          }
          m_Event.message = m_Stream.get_message();
          if (report_expect(m_Event)) {
            DEBUG_BREAK();
          }
        }

      private:
        bool m_Active;
        Log::LogStream m_Stream;
        ExpectFailEvent m_Event;
      };

      struct AssertFailure
      {
        AssertFailure(const char *p_Module, const char *p_File,
                      int p_Line, const char *p_Function)
            : m_Module(p_Module), m_File(p_File), m_Line(p_Line),
              m_Function(p_Function),
              m_Stream(
                  Log::begin_dead_log(Log::LogLevel::FATAL, p_Module))
        {
        }

        AssertFailure(const AssertFailure &) = delete;
        AssertFailure &operator=(const AssertFailure &) = delete;

        template <typename T>
        AssertFailure &operator<<(const T &p_Value)
        {
          m_Stream << p_Value;
          return *this;
        }

        ~AssertFailure()
        {
          print_assert(Log::LogLevel::FATAL, m_Module,
                       m_Stream.get_message().c_str(), m_File, m_Line,
                       m_Function, true);
          DEBUG_BREAK();
        }

      private:
        const char *m_Module;
        const char *m_File;
        int m_Line;
        const char *m_Function;
        Log::LogStream m_Stream;
      };

    } // namespace Assertion
  }   // namespace Util
} // namespace Low

#define LOW_ASSERT(cond, msg)                                        \
  {                                                                  \
    if (!(cond)) {                                                   \
      Low::Util::Assertion::print_assert(                            \
          Low::Util::Log::LogLevel::FATAL, LOW_STR(LOW_MODULE_NAME), \
          msg, __FILE__, __LINE__, __FUNCTION__, true);              \
      DEBUG_BREAK();                                                 \
    }                                                                \
  }

#define LOW_ASSERT_ERROR(cond, msg)                                  \
  {                                                                  \
    if (!(cond)) {                                                   \
      Low::Util::Assertion::print_assert(                            \
          Low::Util::Log::LogLevel::ERROR, LOW_STR(LOW_MODULE_NAME), \
          msg, __FILE__, __LINE__, __FUNCTION__, false);             \
    }                                                                \
  }

#define LOW_ASSERT_ERROR_RETURN_FALSE(cond, msg)                     \
  {                                                                  \
    if (!(cond)) {                                                   \
      Low::Util::Assertion::print_assert(                            \
          Low::Util::Log::LogLevel::ERROR, LOW_STR(LOW_MODULE_NAME), \
          msg, __FILE__, __LINE__, __FUNCTION__, false);             \
      return false;                                                  \
    }                                                                \
  }

#define LOW_ASSERT_ERROR_RETURN(cond, msg)                           \
  {                                                                  \
    if (!(cond)) {                                                   \
      Low::Util::Assertion::print_assert(                            \
          Low::Util::Log::LogLevel::ERROR, LOW_STR(LOW_MODULE_NAME), \
          msg, __FILE__, __LINE__, __FUNCTION__, false);             \
      return;                                                        \
    }                                                                \
  }

#define LOW_ASSERT_WARN(cond, msg)                                   \
  {                                                                  \
    if (!(cond)) {                                                   \
      Low::Util::Assertion::print_assert(                            \
          Low::Util::Log::LogLevel::WARN, LOW_STR(LOW_MODULE_NAME),  \
          msg, __FILE__, __LINE__, __FUNCTION__, false);             \
    }                                                                \
  }

#define _LOW_ASSERT(cond)                                            \
  {                                                                  \
    if (!(cond)) {                                                   \
      Low::Util::Assertion::print_assert(                            \
          Low::Util::Log::LogLevel::FATAL, LOW_STR(LOW_MODULE_NAME), \
          nullptr, __FILE__, __LINE__, __FUNCTION__, true);          \
      DEBUG_BREAK();                                                 \
    }                                                                \
  }

#define _LOW_ASSERT_WARN(cond)                                       \
  {                                                                  \
    if (!(cond)) {                                                   \
      Low::Util::Assertion::print_assert(                            \
          Low::Util::Log::LogLevel::WARN, LOW_STR(LOW_MODULE_NAME),  \
          nullptr, __FILE__, __LINE__, __FUNCTION__, false);         \
    }                                                                \
  }

#define LOW_ASSERT_MSG(cond)                                         \
  if (cond) {                                                        \
  } else                                                             \
    Low::Util::Assertion::AssertFailure(                             \
        LOW_STR(LOW_MODULE_NAME), __FILE__, __LINE__, __FUNCTION__)

#define _LOW_EXPECT_TEXT(cond, text)                                 \
  if (static Low::Util::Assertion::ExpectSite l_ExpectSite;          \
      (cond)) {                                                      \
  } else                                                             \
    Low::Util::Assertion::ExpectFailure(                             \
        l_ExpectSite, LOW_STR(LOW_MODULE_NAME), text, __FILE__,      \
        __LINE__, __FUNCTION__)

#define LOW_EXPECT(cond) _LOW_EXPECT_TEXT(cond, #cond)

#define LOW_UNEXPECTED() _LOW_EXPECT_TEXT(false, "unexpected")

#define LOW_EXPECT_RETURN(cond, msg)                                 \
  {                                                                  \
    const bool l_ExpectOk = (cond);                                  \
    _LOW_EXPECT_TEXT(l_ExpectOk, #cond) << msg;                      \
    if (!l_ExpectOk) {                                               \
      return;                                                        \
    }                                                                \
  }

#define LOW_EXPECT_RETURN_FALSE(cond, msg)                           \
  {                                                                  \
    const bool l_ExpectOk = (cond);                                  \
    _LOW_EXPECT_TEXT(l_ExpectOk, #cond) << msg;                      \
    if (!l_ExpectOk) {                                               \
      return false;                                                  \
    }                                                                \
  }
