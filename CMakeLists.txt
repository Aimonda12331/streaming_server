cmake_minimum_required(VERSION 3.10)
project(streaming_server)

# Set C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Set source and include directories
set(SRC_DIR ${CMAKE_SOURCE_DIR}/src)
set(INCLUDE_DIR ${CMAKE_SOURCE_DIR}/include)
set(CROW_DIR /home/orangepi/Documents/gst_streaming/lib/Crow)
set(CROW_INCLUDE_DIR ${CROW_DIR}/include)

# Collect source files 
file(GLOB SOURCES 
    ${SRC_DIR}/main.cpp
    ${SRC_DIR}/gst_reader.cpp
    ${SRC_DIR}/gst_streamer.cpp
)

# Add include directories
include_directories(
    ${INCLUDE_DIR}
    $(CMAKE_SOURCE_DIR)/include 
    ${CROW_INCLUDE_DIR}
    /usr/include/rga
)

# Find required packages
find_package(PkgConfig REQUIRED)
find_package(OpenCV REQUIRED)
find_package(Threads REQUIRED)
find_library(RGA_LIB rga)
find_path(RGA_INCLUDE_DIR rga/rga.h)

# Crow là header-only, chỉ cần include, không cần link thư viện

# Find GStreamer
pkg_check_modules(GSTREAMER REQUIRED gstreamer-1.0)
pkg_check_modules(GST_APP REQUIRED gstreamer-app-1.0)
pkg_check_modules(GST_VIDEO REQUIRED gstreamer-video-1.0)

# Find GTK3
pkg_check_modules(GTK3 REQUIRED gtk+-3.0)

# Add include directories and library directories
include_directories(${OpenCV_INCLUDE_DIRS})
include_directories(${GSTREAMER_INCLUDE_DIRS} ${GST_APP_INCLUDE_DIRS} ${GST_VIDEO_INCLUDE_DIRS})
include_directories(${GTK3_INCLUDE_DIRS})

link_directories(${GSTREAMER_LIBRARY_DIRS} ${GST_APP_LIBRARY_DIRS} ${GST_VIDEO_LIBRARY_DIRS})
link_directories(${GTK3_LIBRARY_DIRS})

# Add executable
add_executable(streaming_server ${SOURCES})

# Add RGA and Crow include after target is created
target_include_directories(streaming_server PRIVATE
    ${RGA_INCLUDE_DIR}
    ${CROW_INCLUDE_DIR}
    ${CROW_DIR}/lib/Crow/include
    # ...other include dirs...
)

# Link libraries
target_link_libraries(streaming_server 
                      ${RGA_LIB}
                      ${GSTREAMER_LIBRARIES} 
                      ${GST_APP_LIBRARIES}
                      ${GST_VIDEO_LIBRARIES}
                      ${OpenCV_LIBS}
                      ${GTK3_LIBRARIES}
                      ${CROW_LIB}
                      Threads::Threads
)

# Set GTK3 compile flags
target_compile_options(streaming_server PRIVATE ${GTK3_CFLAGS_OTHER})

# Optionally, add subdirectories for tests or modules
# add_subdirectory(tests)