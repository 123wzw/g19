cmake_minimum_required(VERSION 3.10)
project(TankBattleServer)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(SQLITE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendor/sqlite-amalgamation-3450000")

if(WIN32)
    set(BOOST_ROOT "C:/local/boost_1_82_0")
    set(BOOST_LIBRARYDIR "C:/local/boost_1_82_0/lib64-msvc-14.3")
endif()

find_package(Boost REQUIRED COMPONENTS system thread)

include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${Boost_INCLUDE_DIRS}
    ${SQLITE_DIR}
)

file(GLOB SOURCES "src/*.cpp")

add_executable(TankBattleServer ${SOURCES} ${SQLITE_DIR}/sqlite3.c)

target_link_libraries(TankBattleServer
    ${Boost_LIBRARIES}
)

if(WIN32)
    target_link_libraries(TankBattleServer ws2_32 mswsock)
    add_compile_definitions(_WIN32_WINNT=0x0A00)
endif()

if(MSVC)
    target_compile_options(TankBattleServer PRIVATE /W4)
    set_source_files_properties(${SQLITE_DIR}/sqlite3.c PROPERTIES COMPILE_FLAGS "/W0")
else()
    target_compile_options(TankBattleServer PRIVATE -Wall -Wextra -pthread)
    target_link_libraries(TankBattleServer pthread dl)
endif()

install(TARGETS TankBattleServer DESTINATION bin)
