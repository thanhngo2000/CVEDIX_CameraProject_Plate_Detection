cmake_minimum_required(VERSION 3.10)
project(inference CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_BUILD_TYPE Debug)
set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -g")
set(CMAKE_C_FLAGS_DEBUG "${CMAKE_C_FLAGS_DEBUG} -g")

find_package(PkgConfig REQUIRED)

# Find required packages
pkg_check_modules(RGA REQUIRED librga)
message(STATUS "RGA include directories: ${RGA_INCLUDE_DIRS}")
message(STATUS "RGA libraries: ${RGA_LIBRARIES}")
pkg_check_modules(MPP REQUIRED rockchip_mpp)

# Find GStreamer
pkg_check_modules(GSTREAMER REQUIRED gstreamer-1.0)
message(STATUS "GStreamer include dirs: ${GSTREAMER_INCLUDE_DIRS}")
message(STATUS "GStreamer libraries: ${GSTREAMER_LIBRARIES}")

# GStreamer app (appsink/appsink helpers) - required for gst_app_sink_* symbols
pkg_check_modules(GSTREAMER_APP REQUIRED gstreamer-app-1.0)
message(STATUS "GStreamer app include dirs: ${GSTREAMER_APP_INCLUDE_DIRS}")
message(STATUS "GStreamer app libraries: ${GSTREAMER_APP_LIBRARIES}")

# set(ENV{PKG_CONFIG_PATH} "/usr/lib/pkgconfig")
# Find FFmpeg
# pkg_check_modules(FFMPEG REQUIRED libavcodec libavformat libswscale libavutil libavfilter libavdevice libpostproc libswresample)

find_package(OpenCV REQUIRED)
find_package(Eigen3 CONFIG REQUIRED)
# YAML
find_package(yaml-cpp REQUIRED)
#find_package(PahoMqttCpp REQUIRED)
find_package(Crow)

# FFmpeg - prefer explicit runtime libs in /home/orangepi/Downloads/ffmpeg/lib
find_library(AVFORMAT_LIBRARY NAMES avformat HINTS /home/orangepi/Downloads/ffmpeg/lib)
find_library(AVCODEC_LIBRARY NAMES avcodec HINTS /home/orangepi/Downloads/ffmpeg/lib)
find_library(AVUTIL_LIBRARY NAMES avutil HINTS /home/orangepi/Downloads/ffmpeg/lib)
find_library(SWSCALE_LIBRARY NAMES swscale HINTS /home/orangepi/Downloads/ffmpeg/lib)

if(NOT AVFORMAT_LIBRARY OR NOT AVCODEC_LIBRARY OR NOT AVUTIL_LIBRARY OR NOT SWSCALE_LIBRARY)
    message(FATAL_ERROR "FFmpeg libraries not found. Ensure FFmpeg is installed at /home/orangepi/Downloads/ffmpeg")
endif()

include_directories(/home/orangepi/Downloads/ffmpeg/include)

# set(OC_SORT_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/oc_sort/deploy/OCSort/cpp)
set (BYTE_TRACK_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/byte_track/deploy/ncnn/cpp)

include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${OpenCV_INCLUDE_DIRS}
    # ${OC_SORT_ROOT}/include
    # ${OC_SORT_ROOT}/src
    ${BYTE_TRACK_ROOT}/include
    ${Eigen3_INCLUDE_DIR}
    ${RGA_INCLUDE_DIRS}
    ${MPP_INCLUDE_DIRS}
    ${GSTREAMER_INCLUDE_DIRS}
    ${GSTREAMER_APP_INCLUDE_DIRS}
    /home/orangepi/Documents/Cvedix-Cameras-Rtsp-Plate-Detection-rk3566/3rdparty/rknpu2/include
    /home/orangepi
    /home/orangepi/dev/rkrga/samples/utils/allocator/include/
)

# Only add ByteTrack include dir if present
if(EXISTS "${BYTE_TRACK_ROOT}/include")
    include_directories(${BYTE_TRACK_ROOT}/include)
endif()

set(PROJECT_SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/source)
file(GLOB ALL_SOURCE_FILES "${PROJECT_SOURCE_DIR}/*.cc")

# file(GLOB OC_SORT_SOURCE_FILES "${OC_SORT_ROOT}/src/*.cpp")
set(BYTE_TRACK_SOURCE_FILES
    "${BYTE_TRACK_ROOT}/src/BYTETracker.cpp"
    "${BYTE_TRACK_ROOT}/src/kalmanFilter.cpp"
    "${BYTE_TRACK_ROOT}/src/lapjv.cpp"
    "${BYTE_TRACK_ROOT}/src/STrack.cpp"
    "${BYTE_TRACK_ROOT}/src/utils.cpp"
)
# Only include ByteTrack sources if they exist to avoid CMake errors when
# the byte_track submodule or sources are missing.
set(_BYTE_TRACK_SOURCES "")
if(EXISTS "${BYTE_TRACK_ROOT}/src/BYTETracker.cpp")
    set(_BYTE_TRACK_SOURCES
        "${BYTE_TRACK_ROOT}/src/BYTETracker.cpp"
        "${BYTE_TRACK_ROOT}/src/kalmanFilter.cpp"
        "${BYTE_TRACK_ROOT}/src/lapjv.cpp"
        "${BYTE_TRACK_ROOT}/src/STrack.cpp"
        "${BYTE_TRACK_ROOT}/src/utils.cpp"
    )
else()
    message(STATUS "BYTE_TRACK sources not found at ${BYTE_TRACK_ROOT}/src. Skipping ByteTrack integration.")
endif()

# Combine all project sources
set(PROJECT_CORE_LIB_SOURCES
    ${ALL_SOURCE_FILES}
    ${_BYTE_TRACK_SOURCES}
    /home/orangepi/dev/rkrga/samples/utils/allocator/dma_alloc.cpp
)

list(LENGTH PROJECT_CORE_LIB_SOURCES PROJECT_CORE_LIB_SOURCES_COUNT)
if(PROJECT_CORE_LIB_SOURCES_COUNT GREATER 0)
    add_library(project_core_lib STATIC ${PROJECT_CORE_LIB_SOURCES})
else()
    message(FATAL_ERROR "No sources found for project_core_lib. Check ${PROJECT_SOURCE_DIR} and byte_track paths.")
endif()

# Add /usr/local/include for Paho headers if they were installed there
target_include_directories(project_core_lib PRIVATE /usr/local/include)

# Find Paho C library (try async SSL then async no-SSL)
find_library(PAHO_C_LIB NAMES paho-mqtt3as paho-mqtt3a HINTS /usr/local/lib /usr/lib)
if(PAHO_C_LIB)
    message(STATUS "Found Paho C library: ${PAHO_C_LIB}")
    target_link_libraries(project_core_lib PRIVATE ${PAHO_C_LIB})
else()
    message(WARNING "Paho C library not found (tried paho-mqtt3as, paho-mqtt3a)")
endif()

# Find Paho C++ library
find_library(PAHO_CPP_LIB NAMES paho-mqttpp3 HINTS /usr/local/lib /usr/lib)
if(PAHO_CPP_LIB)
    message(STATUS "Found Paho C++ library: ${PAHO_CPP_LIB}")
    target_link_libraries(project_core_lib PRIVATE ${PAHO_CPP_LIB})
else()
    message(WARNING "Paho C++ library (paho-mqttpp3) not found")
endif()

# Find RKNN runtime library
find_library(RKNNRT_LIB NAMES rknnrt
    HINTS
      ${CMAKE_SOURCE_DIR}/3rdparty/rknpu2/Linux/aarch64
      /home/orangepi/rknpu2/runtime/RK356X/Linux/librknn_api/aarch64
      /usr/lib
      /usr/local/lib
)
if(RKNNRT_LIB)
    message(STATUS "Found RKNN runtime: ${RKNNRT_LIB}")
    target_link_libraries(project_core_lib PRIVATE ${RKNNRT_LIB})
else()
    message(WARNING "RKNN runtime (librknnrt.so) not found")
endif()

# Link remaining core libraries to project_core_lib
target_link_libraries(project_core_lib PRIVATE
    Eigen3::Eigen
    ${OpenCV_LIBS}
    ${AVFORMAT_LIBRARY}
    ${AVCODEC_LIBRARY}
    ${AVUTIL_LIBRARY}
    ${SWSCALE_LIBRARY}
    ${RGA_LIBRARIES}
    ${MPP_LIBRARIES}
    ${GSTREAMER_LIBRARIES}
    ${GSTREAMER_APP_LIBRARIES}
    Crow::Crow
)

# Create executable and link libraries
set(MAIN_SOURCE ${CMAKE_CURRENT_SOURCE_DIR}/main.cc)
add_executable(inference
    ${MAIN_SOURCE}
)

# Add include directories for main.cc compilation (needed for Eigen and ByteTrack headers)
target_include_directories(inference PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${EIGEN3_INCLUDE_DIR}
    ${BYTE_TRACK_ROOT}/include
)

# Copy configs directory into build so runtime can read configs/camera.yaml
if(EXISTS "${CMAKE_SOURCE_DIR}/configs")
    file(COPY ${CMAKE_SOURCE_DIR}/configs DESTINATION ${CMAKE_BINARY_DIR})
endif()

target_link_libraries(inference
    project_core_lib
    yaml-cpp
)

# Update Git submodules
find_package(Git QUIET)
if(GIT_FOUND)
    add_custom_target(submodule_update ALL
        COMMAND ${GIT_EXECUTABLE} submodule update --init --recursive
        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    )
    add_dependencies(inference submodule_update)
    add_dependencies(project_core_lib submodule_update)
endif()
