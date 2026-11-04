project(LowCrashReporter)

file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS "src/*.cpp")
file(GLOB_RECURSE INCLUDES CONFIGURE_DEPENDS "include/*.h")
set(WINDOWS_RESOURCES "")
if(WIN32)
  set(WINDOWS_RESOURCES "resources/LowCrashReporter.rc")
endif()

add_executable(LowCrashReporter ${SOURCES} ${INCLUDES} ${WINDOWS_RESOURCES})

source_group("Header Files" FILES ${INCLUDES})

set(WINDOWS_SDK_PATH "C:/Program Files (x86)/Windows Kits/10")
set(DBGHELP_LIB_PATH "${WINDOWS_SDK_PATH}/Lib/10.0.22621.0/um/x64")

add_dependencies(LowCrashReporter
  LowAppHost
)

target_compile_definitions(LowCrashReporter PRIVATE
  LOW_MODULE_NAME="lowcrashreporter"
  LOW_HIDE_WINDOWS_CONSOLE=$<IF:$<BOOL:${LOW_HIDE_CONSOLE}>,1,0>
)

set_target_properties(LowCrashReporter PROPERTIES OUTPUT_NAME "LowEngine_CrashReporter")

target_link_libraries(LowCrashReporter PRIVATE
LowAppHost
)

if(WIN32)
  target_link_libraries(LowCrashReporter PRIVATE Dbghelp.lib)
  target_link_libraries(LowCrashReporter PRIVATE Psapi.lib)
  target_link_libraries(LowCrashReporter PRIVATE Version.lib)
  target_link_libraries(LowCrashReporter PRIVATE Gdiplus.lib)
  target_link_libraries(LowCrashReporter PRIVATE Winhttp.lib)
endif()


install(TARGETS LowCrashReporter RUNTIME DESTINATION bin COMPONENT editor)
