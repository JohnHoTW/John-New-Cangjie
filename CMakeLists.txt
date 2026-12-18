cmake_minimum_required(VERSION 3.15)
project(CangjieIME CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
  # 靜態連結 C 執行階段: 輸入法 DLL 會被載入到每一個程式,不能依賴 vcruntime DLL
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  add_compile_options(/utf-8 /W3)
  add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
endif()

# ---- 核心引擎(跨平台) ----
add_library(cj_engine STATIC engine/cj_engine.cpp engine/update_util.cpp)
target_include_directories(cj_engine PUBLIC engine)

# ---- 引擎測試 ----
add_executable(test_engine tests/test_engine.cpp)
target_link_libraries(test_engine PRIVATE cj_engine)

add_executable(test_update tests/test_update.cpp)
target_link_libraries(test_update PRIVATE cj_engine)

# ---- Windows TSF 輸入法 DLL ----
if(WIN32)
  add_library(CangjieIME SHARED
    tsf/Globals.cpp
    tsf/DisplayAttribute.cpp
    tsf/CandidateWindow.cpp
    tsf/CodeHintWindow.cpp
    tsf/LangBarItem.cpp
    tsf/Settings.cpp
    tsf/HistoryStore.cpp
    tsf/TextService.cpp
    tsf/DllMain.cpp
    tsf/CangjieIME.def
    tsf/CangjieIME.rc)
  target_compile_definitions(CangjieIME PRIVATE UNICODE _UNICODE NOMINMAX)
  target_link_libraries(CangjieIME PRIVATE cj_engine ole32 oleaut32 uuid user32 gdi32 advapi32 shell32)

  # ---- 設定視窗 / 安裝輔助程式 ----
  add_executable(CangjieSettings WIN32
    settings/SettingsApp.cpp
    settings/UpdateCheck.cpp
    tsf/Settings.cpp
    tsf/Globals.cpp
    tsf/CangjieIME.rc)
  target_compile_definitions(CangjieSettings PRIVATE UNICODE _UNICODE NOMINMAX)
  target_link_libraries(CangjieSettings PRIVATE cj_engine ole32 oleaut32 uuid user32 gdi32 advapi32 comctl32 shell32 winhttp)
endif()
