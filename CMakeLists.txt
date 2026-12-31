cmake_minimum_required(VERSION 3.16)
project(ReactorNet VERSION 0.1.0 LANGUAGES CXX)

# 强制使用 C++17 标准
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 开启常用编译警告，帮我们提前抓出潜在 Bug
add_compile_options(-Wall -Wextra)

# 没指定编译模式时，默认用 Debug（带调试符号，方便用 GDB）
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug)
endif()

# 编译技术原型程序：add_executable(生成的可执行文件名 源码路径)
add_executable(00_env_check spikes/00_env_check.cpp)
# add_executable(01_blocking_echo spikes/01_blocking_echo.cpp)
add_executable(01_server01 spikes/01_server01.cpp)
add_executable(01_client01 spikes/01_client01.cpp)
add_executable(02_threadpool_server spikes/02_threadpool_server.cpp)
add_executable(03_epoll_server01 spikes/03_epoll_server01.cpp)
