add_library(southwind_core STATIC
  src/version.cpp
  src/pinyin/PinyinParser.cpp
)
target_include_directories(southwind_core PUBLIC include)

enable_testing()
add_subdirectory(tests)
