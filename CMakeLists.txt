cmake_minimum_required(VERSION 3.30)
if(WIN32)
    set(CMAKE_TOOLCHAIN_FILE ${CMAKE_CURRENT_SOURCE_DIR}/external/vcpkg/scripts/buildsystems/vcpkg.cmake)
endif()

project(discord2groupme)
add_executable(discord2groupme src/main.cpp)

if(WIN32)
    find_package(dpp CONFIG REQUIRED)
    target_link_libraries(discord2groupme PRIVATE dpp::dpp)
else()
    list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cmake)

    find_package(DPP REQUIRED)
    target_link_libraries(discord2groupme ${DPP_LIBRARIES})
    target_include_directories(discord2groupme PRIVATE ${DPP_INCLUDE_DIR})
endif()

set_target_properties(discord2groupme PROPERTIES
        CXX_STANDARD 20
        CXX_STANDARD_REQUIRED ON
)
