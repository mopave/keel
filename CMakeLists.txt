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
    "src/core/sink.cpp"
    "src/core/block_pool.cpp"
    "src/core/sharded_block_pool.cpp"
)
target_include_directories(keel_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_options(keel_core PUBLIC
    $<$<CXX_COMPILER_ID:MSVC>:/W4 /permissive- /Zc:__cplusplus /utf-8>
)
# 告诉 MSVC：我们有意使用 fopen/fprintf 这类"不安全"的 CRT 函数。
# _s 版本（fopen_s）是 C11 Annex K 的东西，gcc/clang 基本不支持，用了就锁死在 Windows 上。
target_compile_definitions(keel_core PRIVATE $<$<CXX_COMPILER_ID:MSVC>:_CRT_SECURE_NO_WARNINGS>)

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

# ---- block pool bench ----
add_executable(keel_bench_pool "bench/block_pool_bench.cpp")
target_link_libraries(keel_bench_pool PRIVATE keel_core)

# ---- block pool multithreaded bench ----
add_executable(keel_bench_pool_mt "bench/block_pool_mt_bench.cpp")
target_link_libraries(keel_bench_pool_mt PRIVATE keel_core)

# ---- sharded block pool bench ----
add_executable(keel_bench_pool_tls "bench/block_pool_tls_bench.cpp")
target_link_libraries(keel_bench_pool_tls PRIVATE keel_core)
