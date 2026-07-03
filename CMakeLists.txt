cmake_minimum_required(VERSION 3.16)

project(api_diagnostic_poc)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(nlohmann_json REQUIRED)
find_package(CURL REQUIRED)

add_executable(poc-server
    src/main.cpp
    src/api_client.cpp
    src/api_db.cpp
    src/agent.cpp
    src/http_server.cpp
)

target_link_libraries(poc-server PRIVATE
    nlohmann_json::nlohmann_json
    CURL::libcurl
)

set_target_properties(poc-server PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}
)
