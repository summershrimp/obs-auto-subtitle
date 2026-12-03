cmake_minimum_required(VERSION 3.28...3.30)

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/common/bootstrap.cmake" NO_POLICY_SCOPE)

project(${_name} VERSION ${_version})

option(AUTOSUB_AUTO_FETCH_OBS "Download and build the pinned OBS SDK on Windows and macOS" ON)
option(AUTOSUB_BUILD_TESTS "Build the OBS module integration test" OFF)

include(compilerconfig)
include(defaults)
include(helpers)

add_library(${CMAKE_PROJECT_NAME} MODULE)

find_package(libobs 33 REQUIRED CONFIG)
find_package(Qt6 REQUIRED COMPONENTS Core Network Widgets)
target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE OBS::libobs Qt6::Core Qt6::Network Qt6::Widgets)
set_target_properties(${CMAKE_PROJECT_NAME} PROPERTIES AUTOMOC ON)
if(APPLE)
  # Xcode exports deployment targets for several SDKs; avoid the standalone moc compiler probe.
  set_target_properties(${CMAKE_PROJECT_NAME} PROPERTIES AUTOMOC_COMPILER_PREDEFINES OFF)
endif()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/cmake/Modules")

# Find WebSocket++
find_package(websocketpp REQUIRED)

# Find Asio
find_package(Asio REQUIRED)

# Find OpenSSL
if(WIN32 OR APPLE)
  set(OPENSSL_USE_STATIC_LIBS TRUE)
endif()
find_package(OpenSSL REQUIRED)

include(FetchContent)
FetchContent_Declare(
  cpr
  URL https://codeload.github.com/summershrimp/cpr/tar.gz/refs/tags/1.10.5-1
  URL_HASH SHA256=8264839949f3724f7766a31bb4473692ac6b5e334b989bd520dac2cb0bd4bcbb
  EXCLUDE_FROM_ALL)
set(CPR_USE_SYSTEM_CURL ON)
set(BUILD_SHARED_LIBS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
FetchContent_MakeAvailable(cpr)

target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE OpenSSL::SSL OpenSSL::Crypto websocketpp::websocketpp Asio::Asio
                                                    cpr::cpr)

target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE ASIO_STANDALONE)
target_include_directories(
  ${CMAKE_PROJECT_NAME}
  PRIVATE "${CMAKE_CURRENT_LIST_DIR}/src/util/QWebsocketpp"
  PRIVATE "${CMAKE_CURRENT_LIST_DIR}/src/util/QCpr")

set(obs-auto-subtitle_SOURCES
    src/obs-auto-subtitle.cpp
    src/obs-autosub-filter.cpp
    src/util/QWebsocketpp/QWebsocketpp.cpp
    src/util/QCpr/QCprManager.cpp
    src/builder/ASR/AliNLSBuilder.cpp
    src/builder/ASR/HwCloudRASRBuilder.cpp
    src/builder/ASR/XFRtASRBuilder.cpp
    src/builder/Trans/XFTransBuilder.cpp
    src/builder/Trans/GSTransBuilder.cpp
    src/builder/ASR/FunASRBuilder.cpp
    src/vendor/ASR/ASRBase.cpp
    src/vendor/ASR/XFRtASR.cpp
    src/vendor/ASR/HwCloudRASR.cpp
    src/vendor/ASR/AliNLS.cpp
    src/vendor/ASR/FunASR.cpp
    src/vendor/Trans/TransBase.cpp
    src/vendor/Trans/XFTrans.cpp
    src/vendor/Trans/GScriptTrans.cpp)

if(WIN32)
  target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE sapi)
  set(obs-auto-subtitle_SOURCES
      ${obs-auto-subtitle_SOURCES} src/builder/ASR/MSSAPIBuilder.cpp
      src/vendor/ASR/mssapi-captions/captions-handler.cpp src/vendor/ASR/mssapi-captions/captions-mssapi.cpp
      src/vendor/ASR/mssapi-captions/captions-mssapi-stream.cpp src/vendor/ASR/mssapi.cpp)
endif()

target_sources(${CMAKE_PROJECT_NAME} PRIVATE ${obs-auto-subtitle_SOURCES})

set_target_properties_plugin(${CMAKE_PROJECT_NAME} PROPERTIES OUTPUT_NAME ${_name})

if(AUTOSUB_BUILD_TESTS)
  enable_testing()
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  set(AUTOSUB_TEST_GRAPHICS_MODULE
      "libobs-opengl.so"
      CACHE STRING "Name or absolute path of the OBS graphics module used by the smoke test")
  add_executable(autosub-module-smoke tests/module-smoke.cpp)
  target_link_libraries(autosub-module-smoke PRIVATE OBS::libobs Qt6::Core)
  add_test(
    NAME autosub-module-smoke
    COMMAND
      "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/mock-funasr.py" "$<TARGET_FILE:autosub-module-smoke>"
      "$<TARGET_FILE:${CMAKE_PROJECT_NAME}>" "${CMAKE_CURRENT_SOURCE_DIR}/data" "${AUTOSUB_TEST_GRAPHICS_MODULE}")
  set_tests_properties(autosub-module-smoke PROPERTIES TIMEOUT 30)
endif()
