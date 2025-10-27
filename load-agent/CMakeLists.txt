cmake_minimum_required(VERSION 3.16)
project(load-agent LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

FetchContent_Declare(
  nlohmann_json
  URL https://github.com/nlohmann/json/releases/download/v3.11.2/json.tar.xz
)

FetchContent_MakeAvailable(nlohmann_json)

find_package(Threads REQUIRED)

set(SOURCES
  src/main.cpp
  src/config.cpp
  src/log.cpp
  src/base64.cpp
  src/metrics_common.cpp
)

if (WIN32)
  list(APPEND SOURCES
    src/http_client_windows.cpp
    src/metrics_windows.cpp
    src/platform_windows.cpp
  )
else()
  list(APPEND SOURCES
    src/http_client_linux.cpp
    src/metrics_linux.cpp
    src/platform_linux.cpp
  )
endif()

add_executable(load-agent ${SOURCES})

target_include_directories(load-agent PRIVATE include)

target_link_libraries(load-agent PRIVATE nlohmann_json::nlohmann_json Threads::Threads)

if (WIN32)
  target_link_libraries(load-agent PRIVATE winhttp)
  target_compile_definitions(load-agent PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX UNICODE _UNICODE)
else()
  find_package(CURL REQUIRED)
  target_link_libraries(load-agent PRIVATE CURL::libcurl)
endif()
