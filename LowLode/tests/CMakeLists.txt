file(GLOB_RECURSE TEST_SOURCES CONFIGURE_DEPENDS "*.cpp")

add_executable(LowLodeTests ${TEST_SOURCES})

target_include_directories(LowLodeTests PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/../private_include"
)
target_compile_definitions(LowLodeTests PRIVATE LOW_MODULE_NAME=lodetests)
target_link_libraries(LowLodeTests PRIVATE LowLode gtest_main)
set_target_properties(LowLodeTests PROPERTIES FOLDER "LowEngine")

include(GoogleTest)
gtest_discover_tests(LowLodeTests DISCOVERY_MODE PRE_TEST)