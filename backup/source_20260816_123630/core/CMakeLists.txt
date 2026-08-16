add_library(southwind_core STATIC
  src/version.cpp
  src/pinyin/PinyinParser.cpp
  src/dictionary/InMemoryDictionary.cpp
  src/candidate/CandidateEngine.cpp
  src/ranking/RankingEngine.cpp
  src/convert/VConverter.cpp
  src/convert/UConverter.cpp
  src/freq/FreqTracker.cpp
)
target_include_directories(southwind_core PUBLIC include)

enable_testing()
add_subdirectory(tests)
