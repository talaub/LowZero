#include "LowderCrashHandler.h"

#include "LowUtil.h"

#include <csignal>
#include <cstdlib>
#include <exception>

#ifdef _WIN32
#include <windows.h>
#include <intrin.h>
#endif

namespace Lowder {
  namespace CrashHandler {
#ifdef _WIN32
    namespace {
      const DWORD g_TerminateCode = 0xE04C4F57;
      const DWORD g_AbortCode = 0xE04C4F58;
      const DWORD g_WaitTimeoutMs = 120000;

      wchar_t g_ReporterPath[1024];
      wchar_t g_CommandLineBase[4096];
      wchar_t g_CommandLine[4352];

      HANDLE g_ReportEvent = nullptr;
      HANDLE g_TriggerEvent = nullptr;
      HANDLE g_DoneEvent = nullptr;
      HANDLE g_Thread = nullptr;

      volatile LONG g_Handling = 0;
      volatile LONG g_Stop = 0;
      bool g_Installed = false;

      EXCEPTION_POINTERS *g_CrashPointers = nullptr;
      DWORD g_CrashThreadId = 0;

      LPTOP_LEVEL_EXCEPTION_FILTER g_PreviousFilter = nullptr;
      std::terminate_handler g_PreviousTerminate = nullptr;

      bool widen_into(const char *p_Text, wchar_t *p_Buffer, int p_Size)
      {
        return MultiByteToWideChar(CP_UTF8, 0, p_Text, -1, p_Buffer,
                                   p_Size) > 0;
      }

      void name_current_thread(const wchar_t *p_Name)
      {
        typedef HRESULT(WINAPI * SetThreadDescriptionFn)(HANDLE,
                                                         PCWSTR);
        const SetThreadDescriptionFn l_Function =
            reinterpret_cast<SetThreadDescriptionFn>(GetProcAddress(
                GetModuleHandleW(L"kernel32.dll"),
                "SetThreadDescription"));
        if (l_Function) {
          l_Function(GetCurrentThread(), p_Name);
        }
      }

      // Runs on its own thread so a stack overflow in the crashed
      // thread can not take the launch down with it
      void run_reporter()
      {
        swprintf_s(g_CommandLine, L"%ls --exception 0x%llX --thread %lu",
                   g_CommandLineBase,
                   static_cast<unsigned long long>(
                       reinterpret_cast<ULONG_PTR>(g_CrashPointers)),
                   g_CrashThreadId);

        STARTUPINFOW l_Startup = {};
        l_Startup.cb = sizeof(l_Startup);
        PROCESS_INFORMATION l_Process = {};

        // The reporter has to outlive a job the engine was started in
        BOOL l_Created = CreateProcessW(
            g_ReporterPath, g_CommandLine, nullptr, nullptr, FALSE,
            CREATE_BREAKAWAY_FROM_JOB, nullptr, nullptr, &l_Startup,
            &l_Process);
        if (!l_Created) {
          l_Created = CreateProcessW(g_ReporterPath, g_CommandLine,
                                     nullptr, nullptr, FALSE, 0, nullptr,
                                     nullptr, &l_Startup, &l_Process);
        }
        if (!l_Created) {
          return;
        }

        CloseHandle(l_Process.hThread);

        // Done when the reporter finished its dump, or died trying
        HANDLE l_Handles[2] = {g_ReportEvent, l_Process.hProcess};
        WaitForMultipleObjects(2, l_Handles, FALSE, g_WaitTimeoutMs);
        CloseHandle(l_Process.hProcess);
      }

      DWORD WINAPI helper_thread(LPVOID)
      {
        name_current_thread(L"LowCrashHandler");

        while (true) {
          WaitForSingleObject(g_TriggerEvent, INFINITE);
          if (g_Stop) {
            return 0;
          }

          run_reporter();
          SetEvent(g_DoneEvent);
        }
      }

      // False if the crash should take its normal course
      bool handle_crash(EXCEPTION_POINTERS *p_Pointers)
      {
        if (!g_Installed || IsDebuggerPresent()) {
          return false;
        }

        // A second crash while the first is handled just waits
        if (InterlockedCompareExchange(&g_Handling, 1, 0) != 0) {
          Sleep(INFINITE);
          return false;
        }

        g_CrashPointers = p_Pointers;
        g_CrashThreadId = GetCurrentThreadId();

        SetEvent(g_TriggerEvent);
        WaitForSingleObject(g_DoneEvent, g_WaitTimeoutMs + 10000);
        return true;
      }

      bool capture_and_handle(DWORD p_Code)
      {
        CONTEXT l_Context = {};
        RtlCaptureContext(&l_Context);

        EXCEPTION_RECORD l_Record = {};
        l_Record.ExceptionCode = p_Code;
        l_Record.ExceptionAddress =
            reinterpret_cast<PVOID>(l_Context.Rip);

        EXCEPTION_POINTERS l_Pointers = {&l_Record, &l_Context};
        return handle_crash(&l_Pointers);
      }

      LONG WINAPI unhandled_exception_filter(
          EXCEPTION_POINTERS *p_Pointers)
      {
        if (handle_crash(p_Pointers)) {
          return EXCEPTION_EXECUTE_HANDLER;
        }
        return EXCEPTION_CONTINUE_SEARCH;
      }

      void terminate_handler()
      {
        if (capture_and_handle(g_TerminateCode)) {
          TerminateProcess(GetCurrentProcess(), 3);
        }
        std::abort();
      }

      void abort_handler(int)
      {
        if (capture_and_handle(g_AbortCode)) {
          TerminateProcess(GetCurrentProcess(), 3);
        }

        if (IsDebuggerPresent()) {
          __debugbreak();
        }
      }
    } // namespace

    void initialize(const Low::Util::String &p_ProjectPath)
    {
      if (GetEnvironmentVariableW(L"LOW_NO_CRASH_REPORTER", nullptr,
                                  0) > 0) {
        return;
      }

      const Low::Util::String l_ReporterPath =
          Low::Util::get_executable_directory() +
          "/LowEngine_CrashReporter.exe";
      if (!widen_into(l_ReporterPath.c_str(), g_ReporterPath, 1024) ||
          GetFileAttributesW(g_ReporterPath) == INVALID_FILE_ATTRIBUTES) {
        return;
      }

      wchar_t l_ContextPath[1024];
      if (!widen_into(
              Low::Util::get_run_context_path(p_ProjectPath).c_str(),
              l_ContextPath, 1024)) {
        return;
      }

      const DWORD l_Pid = GetCurrentProcessId();
      wchar_t l_EventName[64];
      swprintf_s(l_EventName, L"Local\\LowCrash_%lu", l_Pid);

      g_ReportEvent = CreateEventW(nullptr, TRUE, FALSE, l_EventName);
      g_TriggerEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
      g_DoneEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
      if (!g_ReportEvent || !g_TriggerEvent || !g_DoneEvent) {
        return;
      }

      swprintf_s(g_CommandLineBase,
                 L"\"%ls\" --pid %lu --context \"%ls\" --event %ls",
                 g_ReporterPath, l_Pid, l_ContextPath, l_EventName);

      g_Thread = CreateThread(nullptr, 256 * 1024, &helper_thread,
                              nullptr, 0, nullptr);
      if (!g_Thread) {
        return;
      }

      g_Installed = true;
      g_PreviousFilter =
          SetUnhandledExceptionFilter(unhandled_exception_filter);
      g_PreviousTerminate = std::set_terminate(terminate_handler);
      signal(SIGABRT, abort_handler);

      // No CRT message box or Watson dialog before SIGABRT is raised
      _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    }

    void shutdown()
    {
      if (!g_Installed) {
        return;
      }
      g_Installed = false;

      SetUnhandledExceptionFilter(g_PreviousFilter);
      std::set_terminate(g_PreviousTerminate);
      signal(SIGABRT, SIG_DFL);

      g_Stop = 1;
      SetEvent(g_TriggerEvent);
      WaitForSingleObject(g_Thread, 2000);

      CloseHandle(g_Thread);
      CloseHandle(g_TriggerEvent);
      CloseHandle(g_DoneEvent);
      CloseHandle(g_ReportEvent);
    }
#else
    void initialize(const Low::Util::String &)
    {
    }

    void shutdown()
    {
    }
#endif
  } // namespace CrashHandler
} // namespace Lowder
