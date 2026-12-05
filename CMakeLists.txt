cmake_minimum_required(VERSION 3.14)
project(ReserveBackend)

set(CMAKE_CXX_STANDARD 17)

include(FetchContent)

FetchContent_Declare(
    json
    URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
)
FetchContent_MakeAvailable(json)

FetchContent_Declare(
    httplib
    URL https://github.com/yhirose/cpp-httplib/archive/refs/tags/v0.14.3.tar.gz
)
FetchContent_MakeAvailable(httplib)

add_executable(server backend/main.cpp backend/logic.cpp)
target_link_libraries(server PRIVATE nlohmann_json::nlohmann_json httplib::httplib)