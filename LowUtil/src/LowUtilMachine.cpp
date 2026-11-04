#include "LowUtilMachine.h"

#include <cstdio>

#ifdef _WIN32
#include <windows.h>
#endif

namespace Low {
  namespace Util {
    namespace Machine {
#ifdef _WIN32
      static String wide_to_utf8(const wchar_t *p_Wide, int p_Length)
      {
        if (!p_Wide || p_Length <= 0) {
          return "";
        }

        const int l_Size =
            WideCharToMultiByte(CP_UTF8, 0, p_Wide, p_Length, nullptr,
                                0, nullptr, nullptr);
        if (l_Size <= 0) {
          return "";
        }

        String l_Result;
        l_Result.resize(l_Size);
        WideCharToMultiByte(CP_UTF8, 0, p_Wide, p_Length,
                            l_Result.data(), l_Size, nullptr,
                            nullptr);
        return l_Result;
      }

      static String read_registry_string(HKEY p_Root,
                                         const wchar_t *p_Path,
                                         const wchar_t *p_Name)
      {
        wchar_t l_Buffer[256] = {};
        DWORD l_Size = sizeof(l_Buffer) - sizeof(wchar_t);
        if (RegGetValueW(p_Root, p_Path, p_Name, RRF_RT_REG_SZ,
                         nullptr, l_Buffer,
                         &l_Size) != ERROR_SUCCESS) {
          return "";
        }

        const String l_Result =
            wide_to_utf8(l_Buffer, lstrlenW(l_Buffer));

        // The CPU name is padded with spaces by some vendors
        const size_t l_First = l_Result.find_first_not_of(' ');
        if (l_First == String::npos) {
          return "";
        }
        return l_Result.substr(l_First);
      }

      static BOOL CALLBACK enum_display_callback(HMONITOR p_Monitor,
                                                 HDC, LPRECT,
                                                 LPARAM p_Data)
      {
        MONITORINFOEXW l_MonitorInfo = {};
        l_MonitorInfo.cbSize = sizeof(l_MonitorInfo);
        if (!GetMonitorInfoW(p_Monitor, &l_MonitorInfo)) {
          return TRUE;
        }

        // The device mode holds the real pixel size, the monitor rect
        // is scaled while the process is not DPI aware yet
        DEVMODEW l_Mode = {};
        l_Mode.dmSize = sizeof(l_Mode);
        if (!EnumDisplaySettingsW(l_MonitorInfo.szDevice,
                                  ENUM_CURRENT_SETTINGS, &l_Mode)) {
          return TRUE;
        }

        DisplayInfo l_Display;
        l_Display.width = static_cast<u32>(l_Mode.dmPelsWidth);
        l_Display.height = static_cast<u32>(l_Mode.dmPelsHeight);
        l_Display.refreshRate =
            static_cast<u32>(l_Mode.dmDisplayFrequency);
        l_Display.primary =
            (l_MonitorInfo.dwFlags & MONITORINFOF_PRIMARY) != 0;

        reinterpret_cast<List<DisplayInfo> *>(p_Data)->push_back(
            l_Display);
        return TRUE;
      }
#endif

      OsInfo get_os_info()
      {
        OsInfo l_Info;

#ifdef _WIN32
        // RtlGetVersion, GetVersionEx lies about the version for
        // programs without a manifest
        using RtlGetVersionFn = LONG(WINAPI *)(PRTL_OSVERSIONINFOW);
        const HMODULE l_Ntdll = GetModuleHandleW(L"ntdll.dll");
        const RtlGetVersionFn l_RtlGetVersion =
            l_Ntdll ? reinterpret_cast<RtlGetVersionFn>(
                          GetProcAddress(l_Ntdll, "RtlGetVersion"))
                    : nullptr;

        l_Info.name = "Windows";

        RTL_OSVERSIONINFOW l_VersionInfo = {};
        l_VersionInfo.dwOSVersionInfoSize = sizeof(l_VersionInfo);
        if (l_RtlGetVersion && l_RtlGetVersion(&l_VersionInfo) == 0) {
          // Windows 11 still reports 10.0, only the build tells them
          // apart
          if (l_VersionInfo.dwMajorVersion == 10) {
            l_Info.name = l_VersionInfo.dwBuildNumber >= 22000
                              ? "Windows 11"
                              : "Windows 10";
          }

          char l_Version[32];
          snprintf(l_Version, sizeof(l_Version), "%lu.%lu",
                   l_VersionInfo.dwMajorVersion,
                   l_VersionInfo.dwMinorVersion);
          l_Info.version = l_Version;
          l_Info.build =
              static_cast<u32>(l_VersionInfo.dwBuildNumber);
        }

        l_Info.displayVersion = read_registry_string(
            HKEY_LOCAL_MACHINE,
            L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion",
            L"DisplayVersion");
#endif

        return l_Info;
      }

      CpuInfo get_cpu_info()
      {
        CpuInfo l_Info;

#ifdef _WIN32
        l_Info.name = read_registry_string(
            HKEY_LOCAL_MACHINE,
            L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0",
            L"ProcessorNameString");

        SYSTEM_INFO l_SystemInfo = {};
        GetNativeSystemInfo(&l_SystemInfo);
        l_Info.logicalCores =
            static_cast<u32>(l_SystemInfo.dwNumberOfProcessors);
#endif

        return l_Info;
      }

      u64 get_total_ram_bytes()
      {
#ifdef _WIN32
        MEMORYSTATUSEX l_MemoryStatus = {};
        l_MemoryStatus.dwLength = sizeof(l_MemoryStatus);
        if (GlobalMemoryStatusEx(&l_MemoryStatus)) {
          return static_cast<u64>(l_MemoryStatus.ullTotalPhys);
        }
#endif

        return 0;
      }

      List<DisplayInfo> get_displays()
      {
        List<DisplayInfo> l_Displays;

#ifdef _WIN32
        EnumDisplayMonitors(nullptr, nullptr, &enum_display_callback,
                            reinterpret_cast<LPARAM>(&l_Displays));
#endif

        return l_Displays;
      }
    } // namespace Machine
  } // namespace Util
} // namespace Low
