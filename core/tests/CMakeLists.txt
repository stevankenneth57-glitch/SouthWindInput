include(FetchContent)
FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

add_executable(southwind_core_tests
  pinyin_parser_test.cpp
  candidate_engine_test.cpp
  ranking_test.cpp
  convert_test.cpp
)
target_link_libraries(southwind_core_tests PRIVATE southwind_core gtest_main)
include(GoogleTest)
gtest_discover_tests(southwind_core_tests)
