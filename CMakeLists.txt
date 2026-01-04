cmake_minimum_required(VERSION 3.0)

project(TEST1)

## Use C++14
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

## By adding -Wall and -Werror, the compiler does not ignore warnings anymore,
## enforcing cleaner code.
# add_definitions(-Wall -Werror)
add_definitions(-O3)

## Export compile commands for clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

#######################
## Find dependencies ##
#######################

find_package( OpenCV REQUIRED )
include_directories( ${OpenCV_INCLUDE_DIRS} )

include_directories(./includes)

add_executable(${PROJECT_NAME} ./src/main.cpp ./src/armor_detector.cpp)

target_link_libraries( ${PROJECT_NAME} ${OpenCV_LIBS} )