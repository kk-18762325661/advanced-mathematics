cmake_minimum_required(VERSION 3.16)
project(advanced_mathematics_symengine CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# -----------------------------------------------------------------------------
# 方式一：用 vcpkg 工具链（推荐）
#   cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=<vcpkg>/scripts/buildsystems/vcpkg.cmake
#   cmake --build build --config Release
# 方式二：系统已安装 SymEngine（比如 MSYS2）
#   cmake -S . -B build -DCMAKE_PREFIX_PATH=<symengine 安装前缀>
#   cmake --build build --config Release
# -----------------------------------------------------------------------------

find_package(SymEngine CONFIG QUIET)

add_executable(am_symengine advanced_mathematics_symengine.cpp)

if(SymEngine_FOUND)
    target_link_libraries(am_symengine PRIVATE SymEngine::symengine)
else()
    message(WARNING
        "SymEngine 未通过 find_package 找到。请设置 CMAKE_PREFIX_PATH 指向 SymEngine 安装目录，"
        "或使用 vcpkg 工具链。若你只是想立刻跑起来，请改用自包含版："
        "g++ -std=c++11 -O2 advanced_mathematics.cpp -o advanced_mathematics.exe")
endif()

# 自包含版：零依赖，任何 C++11 编译器都能编译（含 Dev C++ 自带的 g++ 4.9.2）
add_executable(am_selfcontained advanced_mathematics.cpp)
set_target_properties(am_selfcontained PROPERTIES CXX_STANDARD 11 CXX_STANDARD_REQUIRED ON)
