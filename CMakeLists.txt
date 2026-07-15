cmake_minimum_required(VERSION 3.10)
project(FeedRank)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find required packages
find_package(SQLite3 REQUIRED)
find_package(Boost REQUIRED)

# Include directories
include_directories(${CMAKE_SOURCE_DIR}/include)
include_directories(${SQLITE3_INCLUDE_DIRS})
include_directories(/usr/local/include)

# Add source files
set(SOURCES
    src/main.cpp
    src/database.cpp
    src/feed.cpp
    src/api.cpp
)

# Create executable
add_executable(feedrank ${SOURCES})

# Link libraries - explicitly link sqlite3
target_link_libraries(feedrank PRIVATE sqlite3 ${Boost_LIBRARIES} pthread)
