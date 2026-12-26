cmake_minimum_required(VERSION 3.16)
project(FeedRank LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(FEEDRANK_BUILD_TESTS "Build the doctest unit tests" ON)

# ---------------------------------------------------------------------------
# Dependencies
#   - SQLite3, Boost (headers only, for Asio) and Threads come from the system.
#   - nlohmann/json and doctest are fetched at configure time (pinned versions).
#   - Crow is vendored as a single header in include/crow_all.h.
# ---------------------------------------------------------------------------
find_package(SQLite3 REQUIRED)
find_package(Boost 1.70 REQUIRED)
find_package(Threads REQUIRED)

include(FetchContent)
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)  # extracted files get the extraction time as mtime
endif()
# Third-party CMakeLists may declare very old minimum versions; keep newer CMake happy.
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)

FetchContent_Declare(nlohmann_json
    URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
    URL_HASH SHA256=d6c65aca6b1ed68e7a182f4757257b107ae403032760ed6ef121c9d55e81757d
)
FetchContent_MakeAvailable(nlohmann_json)

# Crow (vendored single header). Marked SYSTEM so its warnings don't drown ours.
add_library(crow INTERFACE)
target_include_directories(crow SYSTEM INTERFACE ${CMAKE_SOURCE_DIR}/include)
target_link_libraries(crow INTERFACE Boost::headers Threads::Threads)

# ---------------------------------------------------------------------------
# Core library: config, database, ranking, validation, seeding (no HTTP), shared by app and tests.
# ---------------------------------------------------------------------------
add_library(feedrank_core STATIC
    src/config.cpp
    src/database.cpp
    src/feed.cpp
    src/seed.cpp
    src/validation.cpp
)
target_include_directories(feedrank_core PUBLIC ${CMAKE_SOURCE_DIR}/include)
target_link_libraries(feedrank_core PUBLIC SQLite::SQLite3)

set(FEEDRANK_WARNINGS
    $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra -Wpedantic>
    $<$<CXX_COMPILER_ID:MSVC>:/W4>
)
target_compile_options(feedrank_core PRIVATE ${FEEDRANK_WARNINGS})

# ---------------------------------------------------------------------------
# Server executable
# ---------------------------------------------------------------------------
add_executable(feedrank
    src/main.cpp
    src/api.cpp
)
target_link_libraries(feedrank PRIVATE feedrank_core crow nlohmann_json::nlohmann_json)
target_compile_options(feedrank PRIVATE ${FEEDRANK_WARNINGS})

# ---------------------------------------------------------------------------
# Tests
# ---------------------------------------------------------------------------
if(FEEDRANK_BUILD_TESTS)
    enable_testing()

    FetchContent_Declare(doctest
        URL https://github.com/doctest/doctest/archive/refs/tags/v2.4.11.tar.gz
        URL_HASH SHA256=632ed2c05a7f53fa961381497bf8069093f0d6628c5f26286161fbd32a560186
    )
    set(DOCTEST_NO_INSTALL ON CACHE BOOL "" FORCE)
    set(DOCTEST_WITH_TESTS OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(doctest)

    add_executable(feedrank_tests tests/test_main.cpp)
    target_link_libraries(feedrank_tests PRIVATE feedrank_core doctest::doctest Threads::Threads)
    target_compile_options(feedrank_tests PRIVATE ${FEEDRANK_WARNINGS})
    add_test(NAME feedrank_tests COMMAND feedrank_tests)
endif()
