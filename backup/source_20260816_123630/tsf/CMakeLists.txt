add_library(southwind_tsf SHARED
  dllmain.cpp
  TextService.cpp
  TSFRegister.cpp
  CandidateWindow.cpp
  StatusBar.cpp
  app.rc
  southwind.def
)
set_target_properties(southwind_tsf PROPERTIES OUTPUT_NAME SouthWindInput)
target_include_directories(southwind_tsf PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}
  ${PROJECT_SOURCE_DIR}/core/include
)
target_link_libraries(southwind_tsf PRIVATE southwind_core ole32 oleaut32 advapi32 uuid)
target_compile_definitions(southwind_tsf PRIVATE UNICODE _UNICODE)

# 构建后把词库复制到 DLL 同目录（运行时查找路径 1）
add_custom_command(TARGET southwind_tsf POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
          ${PROJECT_SOURCE_DIR}/core/src/dictionary/basic_dict.csv
          $<TARGET_FILE_DIR:southwind_tsf>/basic_dict.csv
  COMMENT "Copy basic_dict.csv next to DLL")

# 注册校验小工具（验证 TSF 系统能看到语言档案）
add_executable(tsf_check tsf_check.cpp)
target_include_directories(tsf_check PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/core/include)
target_link_libraries(tsf_check PRIVATE ole32 advapi32 uuid)
target_compile_definitions(tsf_check PRIVATE UNICODE _UNICODE)

# 集成模拟测试（无 UI 验证 nihao→你好；需先注册 DLL）
add_executable(tsf_sim_test tsf_sim_test.cpp)
target_include_directories(tsf_sim_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/core/include)
target_link_libraries(tsf_sim_test PRIVATE ole32 uuid)
target_compile_definitions(tsf_sim_test PRIVATE UNICODE _UNICODE)

# 调试探针（隔离 StartComposition 问题）
add_executable(tsf_probe tsf_probe.cpp)
target_include_directories(tsf_probe PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(tsf_probe PRIVATE ole32 uuid)
target_compile_definitions(tsf_probe PRIVATE UNICODE _UNICODE)

# 候选窗演示/自检（显示 + 模拟点击）
add_executable(tsf_cw_demo tsf_cw_demo.cpp CandidateWindow.cpp)
target_include_directories(tsf_cw_demo PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/core/include)
target_link_libraries(tsf_cw_demo PRIVATE user32 gdi32)
target_compile_definitions(tsf_cw_demo PRIVATE UNICODE _UNICODE)
