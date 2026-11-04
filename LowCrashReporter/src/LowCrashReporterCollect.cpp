#include "LowCrashReporter.h"

#include "LowUtilYaml.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <DbgHelp.h>
#include <psapi.h>
#include <tlhelp32.h>

#include <cstdio>
#include <ctime>
#include <string>

#if !defined(_M_X64)
#error "The crash reporter only supports x64 processes"
#endif

namespace Low {
  namespace CrashReporter {
    namespace {
      typedef Util::Yaml::Node YamlNode;

      struct ModuleRange
      {
        u64 base = 0;
        u64 size = 0;
        Util::String name;
        bool used = false;
      };

      struct ThreadHandle
      {
        u32 id = 0;
        HANDLE handle = nullptr;
        bool suspended = false;
      };

      struct ExceptionData
      {
        bool valid = false;
        bool hasContext = false;
        EXCEPTION_RECORD record = {};
        CONTEXT context = {};
      };

      Util::String narrow(const wchar_t *p_Text)
      {
        const int l_Length = lstrlenW(p_Text);
        if (l_Length <= 0) {
          return "";
        }

        const int l_Size = WideCharToMultiByte(
            CP_UTF8, 0, p_Text, l_Length, nullptr, 0, nullptr, nullptr);
        if (l_Size <= 0) {
          return "";
        }

        Util::String l_Result;
        l_Result.resize(l_Size);
        WideCharToMultiByte(CP_UTF8, 0, p_Text, l_Length,
                            l_Result.data(), l_Size, nullptr, nullptr);
        return l_Result;
      }

      Json hex_json(u64 p_Value)
      {
        char l_Buffer[32];
        snprintf(l_Buffer, sizeof(l_Buffer), "0x%llX",
                 static_cast<unsigned long long>(p_Value));
        return Json(l_Buffer);
      }

      Json now_iso()
      {
        const std::time_t l_Now = std::time(nullptr);
        std::tm l_Time = {};
        gmtime_s(&l_Time, &l_Now);

        char l_Buffer[32];
        std::strftime(l_Buffer, sizeof(l_Buffer), "%Y-%m-%dT%H:%M:%SZ",
                      &l_Time);
        return Json(l_Buffer);
      }

      bool read_memory(HANDLE p_Process, u64 p_Address, void *p_Buffer,
                       size_t p_Size)
      {
        SIZE_T l_Read = 0;
        return ReadProcessMemory(p_Process,
                                 reinterpret_cast<LPCVOID>(p_Address),
                                 p_Buffer, p_Size, &l_Read) &&
               l_Read == p_Size;
      }

      // run_context.yaml. Versions are read as raw text only, the
      // numeric helpers are used for counts and sizes
      YamlNode yaml_child(const YamlNode &p_Node, const char *p_Key)
      {
        if (!p_Node.IsDefined() || !p_Node.IsMap()) {
          return YamlNode();
        }
        return p_Node[p_Key];
      }

      Util::String yaml_text(const YamlNode &p_Node, const char *p_Key)
      {
        const YamlNode l_Value = yaml_child(p_Node, p_Key);
        if (!l_Value.IsDefined() || !l_Value.IsScalar()) {
          return "";
        }
        return l_Value.as<std::string>().c_str();
      }

      Json yaml_string(const YamlNode &p_Node, const char *p_Key)
      {
        return Json(yaml_text(p_Node, p_Key).c_str());
      }

      Json yaml_number(const YamlNode &p_Node, const char *p_Key)
      {
        const YamlNode l_Value = yaml_child(p_Node, p_Key);
        if (!l_Value.IsDefined() || !l_Value.IsScalar()) {
          return Json(0);
        }
        return Json(l_Value.as<u64>(0));
      }

      Json yaml_bool(const YamlNode &p_Node, const char *p_Key)
      {
        const YamlNode l_Value = yaml_child(p_Node, p_Key);
        if (!l_Value.IsDefined() || !l_Value.IsScalar()) {
          return Json(false);
        }
        return Json(l_Value.as<bool>(false));
      }

      Json context_to_json(const YamlNode &p_Context)
      {
        const YamlNode l_Run = yaml_child(p_Context, "run");
        const YamlNode l_Project = yaml_child(p_Context, "project");
        const YamlNode l_Paths = yaml_child(p_Context, "paths");
        const YamlNode l_System = yaml_child(p_Context, "system");

        Json l_Json = Json::object();

        l_Json["engine"] = Json::object(
            {{"version", yaml_string(p_Context, "low_version")},
             {"build_id", yaml_string(p_Context, "low_build_id")},
             {"source", yaml_string(l_Project, "engine_source")},
             {"build_config", yaml_string(l_Run, "build_config")}});

        Json l_Modules = Json::array();
        const YamlNode l_ModulesNode = yaml_child(l_Project, "modules");
        if (l_ModulesNode.IsDefined() && l_ModulesNode.IsSequence()) {
          for (std::size_t i = 0; i < l_ModulesNode.size(); ++i) {
            const YamlNode i_Module = l_ModulesNode[i];
            l_Modules.push_back(Json::object(
                {{"name", yaml_string(i_Module, "name")},
                 {"version", yaml_string(i_Module, "version")},
                 {"engine_version",
                  yaml_string(i_Module, "engine_version")},
                 {"engine_build_id",
                  yaml_string(i_Module, "engine_build_id")},
                 {"project_build_id",
                  yaml_string(i_Module, "project_build_id")}}));
          }
        }

        l_Json["project"] = Json::object(
            {{"name", yaml_string(l_Project, "name")},
             {"version", yaml_string(l_Project, "version")},
             {"root", yaml_string(l_Paths, "project_root")},
             {"modules", l_Modules}});

        l_Json["run"] = Json::object(
            {{"pid", yaml_number(l_Run, "pid")},
             {"started_at", yaml_string(l_Run, "started_at")},
             {"stage", yaml_string(l_Run, "stage")},
             {"exe_path", yaml_string(l_Run, "exe_path")},
             {"command_line", yaml_string(l_Run, "command_line")}});

        const YamlNode l_Os = yaml_child(l_System, "os");
        const YamlNode l_Cpu = yaml_child(l_System, "cpu");
        const YamlNode l_Ram = yaml_child(l_System, "ram");

        Json l_Displays = Json::array();
        const YamlNode l_DisplaysNode =
            yaml_child(l_System, "displays");
        if (l_DisplaysNode.IsDefined() && l_DisplaysNode.IsSequence()) {
          for (std::size_t i = 0; i < l_DisplaysNode.size(); ++i) {
            const YamlNode i_Display = l_DisplaysNode[i];
            l_Displays.push_back(Json::object(
                {{"width", yaml_number(i_Display, "width")},
                 {"height", yaml_number(i_Display, "height")},
                 {"refresh_rate",
                  yaml_number(i_Display, "refresh_rate")},
                 {"primary", yaml_bool(i_Display, "primary")}}));
          }
        }

        l_Json["system"] = Json::object(
            {{"os",
              Json::object(
                  {{"name", yaml_string(l_Os, "name")},
                   {"version", yaml_string(l_Os, "version")},
                   {"build", yaml_number(l_Os, "build")},
                   {"display_version",
                    yaml_string(l_Os, "display_version")}})},
             {"cpu", Json::object(
                         {{"name", yaml_string(l_Cpu, "name")},
                          {"logical_cores",
                           yaml_number(l_Cpu, "logical_cores")}})},
             {"ram",
              Json::object({{"total_bytes",
                             yaml_number(l_Ram, "total_bytes")}})},
             {"displays", l_Displays}});

        return l_Json;
      }

      i64 process_creation_unix(HANDLE p_Process)
      {
        FILETIME l_Creation;
        FILETIME l_Exit;
        FILETIME l_Kernel;
        FILETIME l_User;
        if (!GetProcessTimes(p_Process, &l_Creation, &l_Exit, &l_Kernel,
                             &l_User)) {
          return 0;
        }

        ULARGE_INTEGER l_Value;
        l_Value.LowPart = l_Creation.dwLowDateTime;
        l_Value.HighPart = l_Creation.dwHighDateTime;
        return static_cast<i64>(l_Value.QuadPart / 10000000ULL) -
               11644473600LL;
      }

      // A file left over from an earlier process with the same pid was
      // started before this process existed
      bool context_matches(const YamlNode &p_Context, u32 p_Pid,
                           i64 p_CreationUnix)
      {
        const YamlNode l_Run = yaml_child(p_Context, "run");
        if (yaml_number(l_Run, "pid").get<u64>() != p_Pid) {
          return false;
        }

        if (p_CreationUnix == 0) {
          return true;
        }

        const Util::String l_StartedAt = yaml_text(l_Run, "started_at");
        std::tm l_Time = {};
        if (sscanf_s(l_StartedAt.c_str(), "%d-%d-%dT%d:%d:%dZ",
                     &l_Time.tm_year, &l_Time.tm_mon, &l_Time.tm_mday,
                     &l_Time.tm_hour, &l_Time.tm_min,
                     &l_Time.tm_sec) != 6) {
          return false;
        }
        l_Time.tm_year -= 1900;
        l_Time.tm_mon -= 1;

        const i64 l_StartedUnix = static_cast<i64>(_mkgmtime(&l_Time));
        return l_StartedUnix >= p_CreationUnix - 2;
      }

      Json collect_process_stats(HANDLE p_Process, u32 p_ThreadCount,
                                 i64 p_CreationUnix)
      {
        Json l_Json = Json::object();

        PROCESS_MEMORY_COUNTERS_EX l_Memory = {};
        l_Memory.cb = sizeof(l_Memory);
        if (GetProcessMemoryInfo(
                p_Process,
                reinterpret_cast<PROCESS_MEMORY_COUNTERS *>(&l_Memory),
                sizeof(l_Memory))) {
          l_Json["memory"] = Json::object(
              {{"working_set_bytes",
                static_cast<u64>(l_Memory.WorkingSetSize)},
               {"peak_working_set_bytes",
                static_cast<u64>(l_Memory.PeakWorkingSetSize)},
               {"private_bytes",
                static_cast<u64>(l_Memory.PrivateUsage)}});
        }

        DWORD l_HandleCount = 0;
        if (GetProcessHandleCount(p_Process, &l_HandleCount)) {
          l_Json["handle_count"] = static_cast<u32>(l_HandleCount);
        }

        l_Json["thread_count"] = p_ThreadCount;

        if (p_CreationUnix != 0) {
          const i64 l_Uptime =
              static_cast<i64>(std::time(nullptr)) - p_CreationUnix;
          l_Json["uptime_seconds"] = l_Uptime > 0 ? l_Uptime : 0;
        }

        return l_Json;
      }

      Util::List<ThreadHandle> suspend_threads(u32 p_Pid)
      {
        Util::List<ThreadHandle> l_Threads;

        const HANDLE l_Snapshot =
            CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
        if (l_Snapshot == INVALID_HANDLE_VALUE) {
          return l_Threads;
        }

        THREADENTRY32 l_Entry = {};
        l_Entry.dwSize = sizeof(l_Entry);
        if (Thread32First(l_Snapshot, &l_Entry)) {
          do {
            if (l_Entry.th32OwnerProcessID != p_Pid) {
              continue;
            }

            const HANDLE i_Handle =
                OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT |
                               THREAD_QUERY_INFORMATION,
                           FALSE, l_Entry.th32ThreadID);
            if (!i_Handle) {
              continue;
            }

            ThreadHandle i_Thread;
            i_Thread.id = l_Entry.th32ThreadID;
            i_Thread.handle = i_Handle;
            i_Thread.suspended = SuspendThread(i_Handle) != 0xFFFFFFFF;
            l_Threads.push_back(i_Thread);
          } while (Thread32Next(l_Snapshot, &l_Entry));
        }

        CloseHandle(l_Snapshot);
        return l_Threads;
      }

      void resume_threads(Util::List<ThreadHandle> &p_Threads)
      {
        for (ThreadHandle &i_Thread : p_Threads) {
          if (i_Thread.suspended) {
            ResumeThread(i_Thread.handle);
          }
          CloseHandle(i_Thread.handle);
        }
        p_Threads.clear();
      }

      Util::String get_thread_name(HANDLE p_Thread)
      {
        typedef HRESULT(WINAPI * GetThreadDescriptionFn)(HANDLE,
                                                         PWSTR *);
        static const GetThreadDescriptionFn l_Function =
            reinterpret_cast<GetThreadDescriptionFn>(GetProcAddress(
                GetModuleHandleW(L"kernel32.dll"),
                "GetThreadDescription"));
        if (!l_Function) {
          return "";
        }

        PWSTR l_Name = nullptr;
        if (FAILED(l_Function(p_Thread, &l_Name)) || !l_Name) {
          return "";
        }

        const Util::String l_Result = narrow(l_Name);
        LocalFree(l_Name);
        return l_Result;
      }

      Util::String get_file_version(const std::wstring &p_Path)
      {
        DWORD l_Handle = 0;
        const DWORD l_Size =
            GetFileVersionInfoSizeW(p_Path.c_str(), &l_Handle);
        if (l_Size == 0) {
          return "";
        }

        Util::List<char> l_Data;
        l_Data.resize(l_Size);
        if (!GetFileVersionInfoW(p_Path.c_str(), 0, l_Size,
                                 l_Data.data())) {
          return "";
        }

        VS_FIXEDFILEINFO *l_Info = nullptr;
        UINT l_Length = 0;
        if (!VerQueryValueW(l_Data.data(), L"\\",
                            reinterpret_cast<LPVOID *>(&l_Info),
                            &l_Length) ||
            !l_Info) {
          return "";
        }

        char l_Version[64];
        snprintf(l_Version, sizeof(l_Version), "%u.%u.%u.%u",
                 HIWORD(l_Info->dwFileVersionMS),
                 LOWORD(l_Info->dwFileVersionMS),
                 HIWORD(l_Info->dwFileVersionLS),
                 LOWORD(l_Info->dwFileVersionLS));
        return l_Version;
      }

      // Timestamp and the CodeView record (pdb name, guid, age) from
      // the image headers inside the process
      void read_image_info(HANDLE p_Process, u64 p_Base, Json &p_Module)
      {
        IMAGE_DOS_HEADER l_Dos = {};
        if (!read_memory(p_Process, p_Base, &l_Dos, sizeof(l_Dos)) ||
            l_Dos.e_magic != IMAGE_DOS_SIGNATURE) {
          return;
        }

        IMAGE_NT_HEADERS64 l_Nt = {};
        if (!read_memory(p_Process, p_Base + l_Dos.e_lfanew, &l_Nt,
                         sizeof(l_Nt)) ||
            l_Nt.Signature != IMAGE_NT_SIGNATURE ||
            l_Nt.OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC) {
          return;
        }

        p_Module["timestamp"] =
            static_cast<u32>(l_Nt.FileHeader.TimeDateStamp);

        const IMAGE_DATA_DIRECTORY &l_Directory =
            l_Nt.OptionalHeader
                .DataDirectory[IMAGE_DIRECTORY_ENTRY_DEBUG];
        if (l_Directory.VirtualAddress == 0 || l_Directory.Size == 0) {
          return;
        }

        unsigned char l_Entries[1024];
        const size_t l_EntriesSize =
            l_Directory.Size < sizeof(l_Entries) ? l_Directory.Size
                                                 : sizeof(l_Entries);
        if (!read_memory(p_Process, p_Base + l_Directory.VirtualAddress,
                         l_Entries, l_EntriesSize)) {
          return;
        }

        const size_t l_Count =
            l_EntriesSize / sizeof(IMAGE_DEBUG_DIRECTORY);
        for (size_t i = 0; i < l_Count; ++i) {
          IMAGE_DEBUG_DIRECTORY i_Debug;
          memcpy(&i_Debug, l_Entries + i * sizeof(IMAGE_DEBUG_DIRECTORY),
                 sizeof(i_Debug));
          if (i_Debug.Type != IMAGE_DEBUG_TYPE_CODEVIEW ||
              i_Debug.SizeOfData < 24 || i_Debug.SizeOfData > 1024) {
            continue;
          }

          unsigned char l_CodeView[1025] = {};
          if (!read_memory(p_Process, p_Base + i_Debug.AddressOfRawData,
                           l_CodeView, i_Debug.SizeOfData)) {
            continue;
          }

          // 'RSDS', guid, age, zero terminated pdb name
          DWORD l_Signature = 0;
          memcpy(&l_Signature, l_CodeView, sizeof(l_Signature));
          if (l_Signature != 0x53445352) {
            continue;
          }

          GUID l_Guid;
          DWORD l_Age = 0;
          memcpy(&l_Guid, l_CodeView + 4, sizeof(l_Guid));
          memcpy(&l_Age, l_CodeView + 20, sizeof(l_Age));

          char l_GuidText[40];
          snprintf(l_GuidText, sizeof(l_GuidText),
                   "%08lX-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X",
                   l_Guid.Data1, l_Guid.Data2, l_Guid.Data3,
                   l_Guid.Data4[0], l_Guid.Data4[1], l_Guid.Data4[2],
                   l_Guid.Data4[3], l_Guid.Data4[4], l_Guid.Data4[5],
                   l_Guid.Data4[6], l_Guid.Data4[7]);

          p_Module["pdb"] = Json::object(
              {{"name", Json(reinterpret_cast<const char *>(
                            l_CodeView + 24))},
               {"guid", Json(l_GuidText)},
               {"age", static_cast<u32>(l_Age)}});
          return;
        }
      }

      Json collect_modules(HANDLE p_Process,
                           Util::List<ModuleRange> &p_Ranges)
      {
        Json l_Modules = Json::array();

        HMODULE l_Handles[1024];
        DWORD l_Needed = 0;
        if (!EnumProcessModulesEx(p_Process, l_Handles,
                                  sizeof(l_Handles), &l_Needed,
                                  LIST_MODULES_ALL)) {
          return l_Modules;
        }

        size_t l_Count = l_Needed / sizeof(HMODULE);
        if (l_Count > 1024) {
          l_Count = 1024;
        }

        for (size_t i = 0; i < l_Count; ++i) {
          MODULEINFO i_Info = {};
          wchar_t i_Path[MAX_PATH * 2] = {};
          if (!GetModuleInformation(p_Process, l_Handles[i], &i_Info,
                                    sizeof(i_Info)) ||
              GetModuleFileNameExW(p_Process, l_Handles[i], i_Path,
                                   MAX_PATH * 2) == 0) {
            continue;
          }

          const Util::String i_FullPath = narrow(i_Path);
          Util::String i_Name = i_FullPath;
          const size_t i_Slash = i_Name.find_last_of("\\/");
          if (i_Slash != Util::String::npos) {
            i_Name = i_Name.substr(i_Slash + 1);
          }

          ModuleRange i_Range;
          i_Range.base = reinterpret_cast<u64>(i_Info.lpBaseOfDll);
          i_Range.size = i_Info.SizeOfImage;
          i_Range.name = i_Name;
          p_Ranges.push_back(i_Range);

          Json i_Module = Json::object(
              {{"name", Json(i_Name.c_str())},
               {"path", Json(i_FullPath.c_str())},
               {"base", hex_json(i_Range.base)},
               {"size", static_cast<u32>(i_Info.SizeOfImage)},
               {"version", Json(get_file_version(i_Path).c_str())}});
          read_image_info(p_Process, i_Range.base, i_Module);
          l_Modules.push_back(i_Module);
        }

        return l_Modules;
      }

      int find_module(const Util::List<ModuleRange> &p_Ranges,
                      u64 p_Address)
      {
        for (size_t i = 0; i < p_Ranges.size(); ++i) {
          if (p_Address >= p_Ranges[i].base &&
              p_Address < p_Ranges[i].base + p_Ranges[i].size) {
            return static_cast<int>(i);
          }
        }
        return -1;
      }

      Json walk_stack(HANDLE p_Process, HANDLE p_Thread,
                      CONTEXT p_Context,
                      Util::List<ModuleRange> &p_Modules)
      {
        Json l_Frames = Json::array();

        STACKFRAME64 l_Frame = {};
        l_Frame.AddrPC.Offset = p_Context.Rip;
        l_Frame.AddrFrame.Offset = p_Context.Rbp;
        l_Frame.AddrStack.Offset = p_Context.Rsp;
        l_Frame.AddrPC.Mode = AddrModeFlat;
        l_Frame.AddrFrame.Mode = AddrModeFlat;
        l_Frame.AddrStack.Mode = AddrModeFlat;

        for (u32 i = 0; i < 128; ++i) {
          if (!StackWalk64(IMAGE_FILE_MACHINE_AMD64, p_Process,
                           p_Thread, &l_Frame, &p_Context, nullptr,
                           SymFunctionTableAccess64,
                           SymGetModuleBase64, nullptr)) {
            break;
          }

          const u64 l_Pc = l_Frame.AddrPC.Offset;
          if (l_Pc == 0) {
            break;
          }

          Json i_Json = Json::object();
          i_Json["address"] = hex_json(l_Pc);

          const int i_ModuleIndex = find_module(p_Modules, l_Pc);
          if (i_ModuleIndex >= 0) {
            ModuleRange &i_Module = p_Modules[i_ModuleIndex];
            i_Module.used = true;
            i_Json["module"] = i_Module.name.c_str();
            i_Json["rva"] = l_Pc - i_Module.base;
          }

          // Return addresses point behind the call
          const u64 i_Lookup = i == 0 ? l_Pc : l_Pc - 1;

          alignas(SYMBOL_INFO) char i_SymbolBuffer[sizeof(SYMBOL_INFO) +
                                                   MAX_SYM_NAME] = {};
          SYMBOL_INFO *i_Symbol =
              reinterpret_cast<SYMBOL_INFO *>(i_SymbolBuffer);
          i_Symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
          i_Symbol->MaxNameLen = MAX_SYM_NAME;
          DWORD64 i_Displacement = 0;
          if (SymFromAddr(p_Process, i_Lookup, &i_Displacement,
                          i_Symbol)) {
            i_Json["function"] = i_Symbol->Name;
            i_Json["function_offset"] =
                static_cast<u64>(i_Displacement);
          }

          IMAGEHLP_LINE64 i_Line = {};
          i_Line.SizeOfStruct = sizeof(i_Line);
          DWORD i_LineDisplacement = 0;
          if (SymGetLineFromAddr64(p_Process, i_Lookup,
                                   &i_LineDisplacement, &i_Line)) {
            i_Json["file"] = i_Line.FileName;
            i_Json["line"] = static_cast<u32>(i_Line.LineNumber);
          }

          l_Frames.push_back(i_Json);
        }

        return l_Frames;
      }

      ExceptionData read_exception(HANDLE p_Process, u64 p_Pointers)
      {
        ExceptionData l_Data;
        if (p_Pointers == 0) {
          return l_Data;
        }

        EXCEPTION_POINTERS l_Pointers = {};
        if (!read_memory(p_Process, p_Pointers, &l_Pointers,
                         sizeof(l_Pointers)) ||
            !read_memory(p_Process,
                         reinterpret_cast<u64>(l_Pointers.ExceptionRecord),
                         &l_Data.record, sizeof(l_Data.record))) {
          return l_Data;
        }

        l_Data.valid = true;
        l_Data.hasContext =
            l_Pointers.ContextRecord &&
            read_memory(p_Process,
                        reinterpret_cast<u64>(l_Pointers.ContextRecord),
                        &l_Data.context, sizeof(l_Data.context));
        return l_Data;
      }

      const char *exception_name(DWORD p_Code)
      {
        switch (p_Code) {
        case 0xC0000005:
          return "EXCEPTION_ACCESS_VIOLATION";
        case 0xC0000006:
          return "EXCEPTION_IN_PAGE_ERROR";
        case 0xC0000008:
          return "STATUS_INVALID_HANDLE";
        case 0xC000001D:
          return "EXCEPTION_ILLEGAL_INSTRUCTION";
        case 0xC0000017:
          return "STATUS_NO_MEMORY";
        case 0xC0000025:
          return "EXCEPTION_NONCONTINUABLE_EXCEPTION";
        case 0xC0000094:
          return "EXCEPTION_INT_DIVIDE_BY_ZERO";
        case 0xC0000096:
          return "EXCEPTION_PRIV_INSTRUCTION";
        case 0xC00000FD:
          return "EXCEPTION_STACK_OVERFLOW";
        case 0xC000008E:
          return "EXCEPTION_FLT_DIVIDE_BY_ZERO";
        case 0xC0000374:
          return "STATUS_HEAP_CORRUPTION";
        case 0xC0000409:
          return "STATUS_STACK_BUFFER_OVERRUN";
        case 0xC0000420:
          return "STATUS_ASSERTION_FAILURE";
        case 0x80000003:
          return "EXCEPTION_BREAKPOINT";
        case 0xE06D7363:
          return "MSVC_CPP_EXCEPTION";
        case 0xE04C4F57:
          return "LOW_TERMINATE";
        case 0xE04C4F58:
          return "LOW_ABORT";
        default:
          return "UNKNOWN";
        }
      }

      Json exception_to_json(const ExceptionData &p_Data,
                             const Util::List<ModuleRange> &p_Modules)
      {
        const EXCEPTION_RECORD &l_Record = p_Data.record;

        char l_Code[32];
        snprintf(l_Code, sizeof(l_Code), "0x%08lX",
                 l_Record.ExceptionCode);

        const u64 l_Address =
            reinterpret_cast<u64>(l_Record.ExceptionAddress);

        Json l_Json = Json::object(
            {{"code", Json(l_Code)},
             {"code_name", exception_name(l_Record.ExceptionCode)},
             {"address", hex_json(l_Address)},
             {"is_stack_overflow", l_Record.ExceptionCode == 0xC00000FD}});

        const int l_ModuleIndex = find_module(p_Modules, l_Address);
        if (l_ModuleIndex >= 0) {
          l_Json["faulting_module"] =
              p_Modules[l_ModuleIndex].name.c_str();
          l_Json["faulting_rva"] =
              l_Address - p_Modules[l_ModuleIndex].base;
        }

        if ((l_Record.ExceptionCode == 0xC0000005 ||
             l_Record.ExceptionCode == 0xC0000006) &&
            l_Record.NumberParameters >= 2) {
          const ULONG_PTR l_Kind = l_Record.ExceptionInformation[0];
          l_Json["access"] = Json::object(
              {{"type", l_Kind == 0   ? "read"
                        : l_Kind == 1 ? "write"
                                      : "execute"},
               {"address", hex_json(l_Record.ExceptionInformation[1])}});
        }

        return l_Json;
      }

      bool write_minidump(HANDLE p_Process, u32 p_Pid, u32 p_ThreadId,
                          u64 p_ExceptionPointers,
                          const Util::String &p_Path,
                          Util::String &p_Error)
      {
        const HANDLE l_File = CreateFileW(
            make_path(p_Path).c_str(), GENERIC_WRITE, 0, nullptr,
            CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (l_File == INVALID_HANDLE_VALUE) {
          p_Error = "Could not create the minidump file";
          return false;
        }

        MINIDUMP_EXCEPTION_INFORMATION l_ExceptionInfo = {};
        l_ExceptionInfo.ThreadId = p_ThreadId;
        l_ExceptionInfo.ExceptionPointers =
            reinterpret_cast<PEXCEPTION_POINTERS>(p_ExceptionPointers);
        l_ExceptionInfo.ClientPointers = TRUE;

        const MINIDUMP_TYPE l_Type = static_cast<MINIDUMP_TYPE>(
            MiniDumpWithIndirectlyReferencedMemory |
            MiniDumpWithThreadInfo | MiniDumpWithUnloadedModules |
            MiniDumpWithProcessThreadData | MiniDumpWithFullMemoryInfo);

        const BOOL l_Success = MiniDumpWriteDump(
            p_Process, p_Pid, l_File, l_Type,
            p_ExceptionPointers != 0 ? &l_ExceptionInfo : nullptr,
            nullptr, nullptr);
        CloseHandle(l_File);

        if (!l_Success) {
          char l_Message[96];
          snprintf(l_Message, sizeof(l_Message),
                   "MiniDumpWriteDump failed (error %lu)",
                   GetLastError());
          p_Error = l_Message;
        }
        return l_Success != FALSE;
      }

      void copy_logs(const Util::String &p_ProjectRoot,
                     const Util::String &p_Folder)
      {
        const char *l_Names[] = {"low.log", "lowerr.log"};
        for (const char *i_Name : l_Names) {
          std::error_code l_Error;
          std::filesystem::copy_file(
              make_path(p_ProjectRoot + "/" + i_Name),
              make_path(p_Folder + "/" + i_Name),
              std::filesystem::copy_options::overwrite_existing,
              l_Error);
        }
      }

      Json list_files(const Util::String &p_Folder)
      {
        Json l_Files = Json::array();

        std::error_code l_Error;
        for (const auto &i_Entry :
             std::filesystem::directory_iterator(make_path(p_Folder),
                                                 l_Error)) {
          if (!i_Entry.is_regular_file(l_Error) ||
              i_Entry.path().filename() == "report.json") {
            continue;
          }

          l_Files.push_back(Json::object(
              {{"name", i_Entry.path().filename().string()},
               {"size", static_cast<u64>(i_Entry.file_size(l_Error))}}));
        }

        return l_Files;
      }

      Util::String create_report_folder(const Util::String &p_ProjectRoot,
                                        u32 p_Pid)
      {
        SYSTEMTIME l_Time;
        GetLocalTime(&l_Time);

        char l_Id[64];
        snprintf(l_Id, sizeof(l_Id), "%04u%02u%02u_%02u%02u%02u_%u",
                 l_Time.wYear, l_Time.wMonth, l_Time.wDay, l_Time.wHour,
                 l_Time.wMinute, l_Time.wSecond, p_Pid);

        Util::String l_Base;
        if (!p_ProjectRoot.empty()) {
          l_Base = p_ProjectRoot + "/.low/crash_reports";
        } else {
          wchar_t l_Temp[MAX_PATH] = {};
          GetTempPathW(MAX_PATH, l_Temp);
          l_Base = narrow(l_Temp) + "LowCrashReports";
        }

        const Util::String l_Folder = l_Base + "/" + l_Id;
        std::error_code l_Error;
        std::filesystem::create_directories(make_path(l_Folder),
                                            l_Error);
        return l_Folder;
      }
    } // namespace

    Json collect_report(const Args &p_Args, Util::String &p_OutFolder)
    {
      Json l_Report = Json::object();
      Json l_Errors = Json::array();

      l_Report["schema_version"] = 1;
      l_Report["created_at"] = now_iso();

      const HANDLE l_Process =
          OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE,
                      p_Args.pid);
      if (!l_Process) {
        char l_Message[96];
        snprintf(l_Message, sizeof(l_Message),
                 "Could not open the crashed process (error %lu)",
                 GetLastError());
        l_Errors.push_back(l_Message);
      }

      const i64 l_CreationUnix =
          l_Process ? process_creation_unix(l_Process) : 0;

      Util::String l_ProjectRoot;
      Json l_Context = Json::object();
      if (!p_Args.contextPath.empty()) {
        try {
          const YamlNode l_ContextYaml =
              Util::Yaml::load_file(p_Args.contextPath.c_str());
          if (context_matches(l_ContextYaml, p_Args.pid,
                              l_CreationUnix)) {
            l_Context = context_to_json(l_ContextYaml);
            l_ProjectRoot = yaml_text(yaml_child(l_ContextYaml, "paths"),
                                      "project_root");
          } else {
            l_Errors.push_back(
                "The run context does not belong to this process");
          }
        } catch (const std::exception &) {
          l_Errors.push_back("Could not read the run context");
        }
      }

      for (const char *i_Key : {"engine", "project", "run", "system"}) {
        l_Report[i_Key] =
            l_Context.contains(i_Key) ? l_Context[i_Key] : Json::object();
      }
      l_Report["run"]["pid"] = p_Args.pid;

      const Util::String l_Folder =
          create_report_folder(l_ProjectRoot, p_Args.pid);
      p_OutFolder = l_Folder;

      l_Report["report_id"] =
          make_path(l_Folder).filename().string();
      l_Report["user"] =
          Json::object({{"name", ""}, {"note", ""}});
      l_Report["exception"] = nullptr;
      l_Report["threads"] = Json::array();
      l_Report["modules"] = Json::array();
      l_Report["process"] = Json::object();

      if (l_Process) {
        Util::List<ThreadHandle> l_Threads =
            suspend_threads(p_Args.pid);

        const ExceptionData l_Exception =
            read_exception(l_Process, p_Args.exceptionPointers);
        l_Report["kind"] = l_Exception.valid ? "exception" : "snapshot";

        Util::String l_DumpError;
        if (!write_minidump(l_Process, p_Args.pid, p_Args.threadId,
                            p_Args.exceptionPointers,
                            l_Folder + "/minidump.dmp", l_DumpError)) {
          l_Errors.push_back(l_DumpError.c_str());
        }

        Util::List<ModuleRange> l_Ranges;
        l_Report["modules"] = collect_modules(l_Process, l_Ranges);

        if (l_Exception.valid) {
          l_Report["exception"] =
              exception_to_json(l_Exception, l_Ranges);
        }

        SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS |
                      SYMOPT_LOAD_LINES | SYMOPT_FAIL_CRITICAL_ERRORS);
        SymInitialize(l_Process, nullptr, TRUE);

        Json l_CrashedThreads = Json::array();
        Json l_OtherThreads = Json::array();
        for (const ThreadHandle &i_Thread : l_Threads) {
          const bool i_Crashed = l_Exception.valid &&
                                 i_Thread.id == p_Args.threadId;

          CONTEXT i_Context = {};
          bool i_HasContext = false;
          if (i_Crashed && l_Exception.hasContext) {
            i_Context = l_Exception.context;
            i_HasContext = true;
          } else if (i_Thread.suspended) {
            i_Context.ContextFlags = CONTEXT_FULL;
            i_HasContext =
                GetThreadContext(i_Thread.handle, &i_Context) != FALSE;
          }

          Json i_Json = Json::object(
              {{"id", i_Thread.id},
               {"name", Json(get_thread_name(i_Thread.handle).c_str())},
               {"crashed", i_Crashed},
               {"frames", i_HasContext
                              ? walk_stack(l_Process, i_Thread.handle,
                                           i_Context, l_Ranges)
                              : Json::array()}});

          if (i_Crashed) {
            l_CrashedThreads.push_back(i_Json);
          } else {
            l_OtherThreads.push_back(i_Json);
          }
        }

        Json l_AllThreads = l_CrashedThreads;
        for (const Json &i_Json : l_OtherThreads) {
          l_AllThreads.push_back(i_Json);
        }
        l_Report["threads"] = l_AllThreads;

        Json &l_Modules = l_Report["modules"];
        for (size_t i = 0; i < l_Ranges.size(); ++i) {
          if (!l_Ranges[i].used) {
            continue;
          }

          IMAGEHLP_MODULE64 i_Info = {};
          i_Info.SizeOfStruct = sizeof(i_Info);
          const char *i_Type = "none";
          if (SymGetModuleInfo64(l_Process, l_Ranges[i].base, &i_Info)) {
            if (i_Info.SymType == SymPdb) {
              i_Type = "pdb";
            } else if (i_Info.SymType == SymExport) {
              i_Type = "export";
            }
          }
          l_Modules[i]["symbols"] = i_Type;
        }

        SymCleanup(l_Process);

        l_Report["process"] = collect_process_stats(
            l_Process, static_cast<u32>(l_Threads.size()),
            l_CreationUnix);

        copy_logs(l_ProjectRoot, l_Folder);

        resume_threads(l_Threads);
        CloseHandle(l_Process);
      }

      if (!p_Args.eventName.empty()) {
        const HANDLE l_Event =
            OpenEventW(EVENT_MODIFY_STATE, FALSE,
                       make_path(p_Args.eventName).c_str());
        if (l_Event) {
          SetEvent(l_Event);
          CloseHandle(l_Event);
        }
      }

      l_Report["errors"] = l_Errors;
      l_Report["files"] = list_files(l_Folder);
      save_report(l_Folder, l_Report);
      return l_Report;
    }
  } // namespace CrashReporter
} // namespace Low
