project(LowLode)

file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS "src/*.cpp")
file(GLOB_RECURSE INCLUDES CONFIGURE_DEPENDS "include/*.h" "private_include/*.h")

add_library(LowLode STATIC ${SOURCES} ${INCLUDES})

source_group("Header Files" FILES ${INCLUDES})

set(WINDOWS_SDK_PATH "C:/Program Files (x86)/Windows Kits/10")
set(DBGHELP_LIB_PATH "${WINDOWS_SDK_PATH}/Lib/10.0.22621.0/um/x64")

target_include_directories(LowLode
  PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include"
  PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/private_include"
)

target_compile_definitions(LowLode PRIVATE
  LOW_MODULE_NAME=lode
)


set_target_properties(LowLode PROPERTIES OUTPUT_NAME "lode")

target_link_libraries(LowLode PUBLIC
  LowUtil
  LowMath
)

if (LOW_BUILD_TESTS)
  add_subdirectory(tests)
endif()