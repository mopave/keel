cmake_minimum_required(VERSION 3.21)

# 如果支持，请为 MSVC 编译器启用热重载
if (POLICY CMP0141)
  cmake_policy(SET CMP0141 NEW)
  set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<IF:$<AND:$<C_COMPILER_ID:MSVC>,$<CXX_COMPILER_ID:MSVC>>,$<$<CONFIG:Debug,RelWithDebInfo>:EditAndContinue>,$<$<CONFIG:Debug,RelWithDebInfo>:ProgramDatabase>>")
endif()

project(keel LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ---- 静态库：项目的"可复用内核" ----
# 编译开关和头文件路径用 PUBLIC，凡是链接 keel_core 的目标都自动继承，
# 不需要在每个可执行文件上重复写一遍。
add_library(keel_core STATIC
    "src/core/thread_pool.cpp"
    "src/core/logger.cpp"
)
target_include_directories(keel_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_options(keel_core PUBLIC
    $<$<CXX_COMPILER_ID:MSVC>:/W4 /permissive- /Zc:__cplusplus /utf-8>
)

# ---- 服务器主程序 ----
add_executable(keel "src/main.cpp")
target_link_libraries(keel PRIVATE keel_core)

# ---- 压测程序（必须用 Release 构建才有参考价值）----
add_executable(keel_bench "bench/thread_pool_bench.cpp")
target_link_libraries(keel_bench PRIVATE keel_core)

# ---- 单元测试 ----
add_executable(keel_tests "tests/future_test.cpp")
target_link_libraries(keel_tests PRIVATE keel_core)

# ---- 日志压测 ----
add_executable(keel_bench_logger "bench/logger_bench.cpp")
target_link_libraries(keel_bench_logger PRIVATE keel_core)
