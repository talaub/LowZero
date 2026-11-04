project(LowAppHost)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS "src/*.cpp")
file(GLOB_RECURSE INCLUDES CONFIGURE_DEPENDS "include/*.h")
file(GLOB_RECURSE PRIVATE_INCLUDES CONFIGURE_DEPENDS "private_include/*.h")


set(IMGUI_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../LowDependencies/imgui3")

# The SDL2 backend lives in LowGui. The OpenGL3 backend is compiled
# into this static library (imgui ships its own GL loader for it)
SET(IMGUI_SOURCES
  "${IMGUI_PATH}/backends/imgui_impl_opengl3.cpp"
)

find_package(OpenGL REQUIRED)

add_library(LowAppHost STATIC
  ${IMGUI_SOURCES}
  ${SOURCES}
  ${INCLUDES}
  ${PRIVATE_INCLUDES}
)

source_group("Header Files" FILES "${INCLUDES}")

add_dependencies(LowAppHost 
  LowUtil 
  LowMath 
  LowGui
)

set(LOWAPPHOST_INCLUDE_DIRS
  "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

set_target_properties(LowAppHost PROPERTIES OUTPUT_NAME "lowapphost")

# Tools provide their own main(); without this SDL.h renames it to
# SDL_main and the exe fails to link (we link SDL2, not SDL2main)
target_compile_definitions(LowAppHost PUBLIC
  SDL_MAIN_HANDLED
)

target_compile_definitions(LowAppHost PRIVATE
  LOW_MODULE_NAME="lowapphost"
  # Backend functions defined in this static lib must not be declared
  # dllimport (the default IMGUI_IMPL_API is IMGUI_API = LOW_GUI_API).
  # Tools should only call LowAppHost, not the backends directly
  IMGUI_IMPL_API=
)

if (MSVC)
  target_compile_options(LowAppHost PRIVATE /FS)
endif()

target_include_directories(LowAppHost PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/private_include
)

target_include_directories(LowAppHost PUBLIC
  ${LOWAPPHOST_INCLUDE_DIRS}
)

target_link_libraries(LowAppHost PUBLIC
  LowUtil
  LowMath
  LowGui
  SDL2
  OpenGL::GL
)
