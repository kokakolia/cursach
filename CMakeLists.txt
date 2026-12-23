cmake_minimum_required(VERSION 3.16)
project(FileTransfer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(Common STATIC common/Common.cpp)
target_include_directories(Common PUBLIC common)
target_link_libraries(Common PRIVATE ws2_32)

find_package(Threads REQUIRED)
add_executable(Server server/main.cpp server/Server.cpp)
target_link_libraries(Server PRIVATE Common Threads::Threads)

add_executable(Client client/main.cpp client/Client.cpp)
target_link_libraries(Client PRIVATE Common)
