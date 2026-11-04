project(LowGui)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS "src/*.cpp")
file(GLOB_RECURSE INCLUDES CONFIGURE_DEPENDS "include/*.h")
file(GLOB_RECURSE PRIVATE_INCLUDES CONFIGURE_DEPENDS "private_include/*.h")

set(IMGUI_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../LowDependencies/imgui3")
set(ICON_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../LowDependencies/IconFontCppHeaders")

set(IMGUIZMO_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../LowDependencies/ImGuizmo")

SET(IMGUI_SOURCES
  "${IMGUI_PATH}/imgui.cpp"
  "${IMGUI_PATH}/imgui_draw.cpp"
  "${IMGUI_PATH}/imgui_demo.cpp"
  "${IMGUI_PATH}/imgui_tables.cpp"
  "${IMGUI_PATH}/imgui_widgets.cpp"
  "${IMGUI_PATH}/imgui_stacklayout.cpp"
  "${IMGUI_PATH}/backends/imgui_impl_sdl2.cpp"
)

SET(IMGUIZMO_SOURCES
  "${IMGUIZMO_PATH}/GraphEditor.cpp"
  "${IMGUIZMO_PATH}/ImCurveEdit.cpp"
  "${IMGUIZMO_PATH}/ImGradient.cpp"
  "${IMGUIZMO_PATH}/ImGuizmo.cpp"
  "${IMGUIZMO_PATH}/ImSequencer.cpp"
)
  
add_library(LowGui SHARED
  ${IMGUI_SOURCES}
  ${IMGUIZMO_SOURCES}
  ${SOURCES}
  ${INCLUDES}
  ${PRIVATE_INCLUDES}
)

source_group("Header Files" FILES "${INCLUDES}")

add_dependencies(LowGui 
  LowUtil 
  LowMath 
  freetype
)


set(LOWGUI_INCLUDE_DIRS
  "${CMAKE_CURRENT_SOURCE_DIR}/include"
)

set_target_properties(LowGui PROPERTIES OUTPUT_NAME "lowgui")

target_compile_definitions(LowGui PRIVATE
  LOW_MODULE_NAME="lowgui"
  lowgui_EXPORTS
)

target_compile_definitions(LowGui PUBLIC
  IMGUI_USER_CONFIG="${LOW_SOURCE_PATH}/LowGui/include/LowGuiImguiConfig.h"
)

if (MSVC)
  target_compile_options(LowGui PRIVATE /FS)
endif()

target_include_directories(LowGui PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/private_include
)

target_include_directories(LowGui PUBLIC
  ${LOWGUI_INCLUDE_DIRS}
)

target_include_directories(LowGui SYSTEM PUBLIC
  "${IMGUI_PATH}"
  "${IMGUI_PATH}/backends"
  "${IMGUIZMO_PATH}"
  "${ICON_PATH}"
)

target_link_libraries(LowGui PRIVATE
  LowUtil
  LowMath
  SDL2
)
