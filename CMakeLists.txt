cmake_minimum_required(VERSION 3.20)

project(physx_billiards_lab LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(PH_LABS_ENABLE_PVD "Enable PhysX Visual Debugger connection if available" ON)

set(PHYSX_ROOT "" CACHE PATH "Path to PhysX SDK root or package prefix")
set(PHYSX_INCLUDE_DIR "" CACHE PATH "Manual PhysX include directory")
set(PHYSX_LIBRARIES "" CACHE STRING "Manual PhysX libraries if PhysX package config is unavailable")

list(APPEND CMAKE_PREFIX_PATH
    "${PHYSX_ROOT}"
    "${PHYSX_ROOT}/lib/cmake/physx"
    "${PHYSX_ROOT}/compiler/public"
)

find_package(OpenGL REQUIRED)
find_package(glfw3 REQUIRED)
find_package(glm QUIET)
find_package(PhysX CONFIG QUIET)

set(GLFW_LINK_TARGET "")
if(TARGET glfw)
    set(GLFW_LINK_TARGET glfw)
elseif(TARGET glfw3)
    set(GLFW_LINK_TARGET glfw3)
else()
    message(FATAL_ERROR "glfw target not found. Install glfw3 development package.")
endif()

set(PHYSX_LINK_TARGETS "")
foreach(target
    PhysX::PhysX
    PhysX::PhysXCommon
    PhysX::PhysXExtensions
    PhysX::PhysXFoundation
)
    if(TARGET ${target})
        list(APPEND PHYSX_LINK_TARGETS ${target})
    endif()
endforeach()

add_executable(physx_billiards
    src/main.cpp
    src/PhysicsWorld.cpp
    src/BilliardsGame.cpp
)

target_include_directories(physx_billiards PRIVATE src)

if(PHYSX_LINK_TARGETS)
    target_link_libraries(physx_billiards PRIVATE ${PHYSX_LINK_TARGETS})
elseif(PHYSX_INCLUDE_DIR AND PHYSX_LIBRARIES)
    target_include_directories(physx_billiards PRIVATE "${PHYSX_INCLUDE_DIR}")
    if(UNIX AND NOT APPLE)
        target_link_libraries(physx_billiards PRIVATE
            -Wl,--start-group
            ${PHYSX_LIBRARIES}
            -Wl,--end-group
        )
    else()
        target_link_libraries(physx_billiards PRIVATE ${PHYSX_LIBRARIES})
    endif()
else()
    message(FATAL_ERROR
        "PhysX not found. Set PHYSX_ROOT to a PhysX SDK prefix or provide PHYSX_INCLUDE_DIR and PHYSX_LIBRARIES."
    )
endif()

target_link_libraries(physx_billiards PRIVATE OpenGL::GL ${GLFW_LINK_TARGET})

if(TARGET glm::glm)
    target_link_libraries(physx_billiards PRIVATE glm::glm)
endif()

target_compile_definitions(physx_billiards PRIVATE
    $<$<BOOL:${PH_LABS_ENABLE_PVD}>:PH_LABS_ENABLE_PVD=1>
)

if(UNIX AND NOT APPLE)
    target_link_libraries(physx_billiards PRIVATE dl pthread rt)
endif()
