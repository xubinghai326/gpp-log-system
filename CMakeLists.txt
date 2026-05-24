cmake_minimum_required(VERSION 3.16)
project(GPP_Log_System LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(SQLite3 REQUIRED)
find_package(Python3 COMPONENTS Interpreter REQUIRED)

add_library(log_system_core
    src/cli.cpp
    src/database.cpp
    src/engine.cpp
    src/agent/version_agent.cpp
)
target_include_directories(log_system_core PUBLIC include)
target_compile_options(log_system_core PRIVATE -O2 -Wall -Wextra -Wpedantic)
target_link_libraries(log_system_core PUBLIC SQLite::SQLite3)

add_executable(log_system src/main.cpp)
target_link_libraries(log_system PRIVATE log_system_core)

add_executable(version_anomaly_agent src/version_agent_main.cpp)
target_link_libraries(version_anomaly_agent PRIVATE log_system_core)

enable_testing()
add_test(
    NAME pipeline_smoke
    COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_SOURCE_DIR}/tests/validate_pipeline.py
            $<TARGET_FILE:log_system>
            ${CMAKE_SOURCE_DIR}/tests/fixtures/sample.log
            ${CMAKE_SOURCE_DIR}/analyze_metrics.py
)
