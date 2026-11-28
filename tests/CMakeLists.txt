cmake_minimum_required(VERSION 3.16)

find_package(Qt5 5.12 REQUIRED COMPONENTS Core Test)

add_executable(test_pagelayout test_pagelayout.cpp
    ${CMAKE_SOURCE_DIR}/src/utilities/PageGeometry.cpp)
target_include_directories(test_pagelayout PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(test_pagelayout PRIVATE Qt5::Core Qt5::Test)
add_test(NAME test_pagelayout COMMAND test_pagelayout)

add_executable(test_recentfiles test_recentfiles.cpp)
target_include_directories(test_recentfiles PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(test_recentfiles PRIVATE Qt5::Core Qt5::Test)
add_test(NAME test_recentfiles COMMAND test_recentfiles)
