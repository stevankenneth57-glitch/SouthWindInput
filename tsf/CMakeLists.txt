add_library(southwind_tsf SHARED
  dllmain.cpp
  TextService.cpp
  TSFRegister.cpp
  app.rc
  southwind.def
)
set_target_properties(southwind_tsf PROPERTIES OUTPUT_NAME SouthWindInput)
target_include_directories(southwind_tsf PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}
  ${PROJECT_SOURCE_DIR}/core/include
)
target_link_libraries(southwind_tsf PRIVATE southwind_core ole32 advapi32 uuid)
target_compile_definitions(southwind_tsf PRIVATE UNICODE _UNICODE)

# 注册校验小工具（验证 TSF 系统能看到语言档案）
add_executable(tsf_check tsf_check.cpp)
target_include_directories(tsf_check PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${PROJECT_SOURCE_DIR}/core/include)
target_link_libraries(tsf_check PRIVATE ole32 advapi32 uuid)
target_compile_definitions(tsf_check PRIVATE UNICODE _UNICODE)
