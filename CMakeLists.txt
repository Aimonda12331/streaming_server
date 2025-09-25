cmake_minimum_required(VERSION 3.10)
project(streaming_server)

# Set C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Set source and include directories
set(SRC_DIR ${CMAKE_SOURCE_DIR}/src)
set(INCLUDE_DIR ${CMAKE_SOURCE_DIR}/include)

# Collect source files (exclude gst_streamer)
file(GLOB SOURCES 
    ${SRC_DIR}/main.cpp
    ${SRC_DIR}/gst_reader.cpp
)

# Add include directories
include_directories(
    ${INCLUDE_DIR}
    $(CMAKE_SOURCE_DIR)/include 
)

# Find required packages
find_package(PkgConfig REQUIRED)
find_package(OpenCV REQUIRED)
find_package(Threads REQUIRED)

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

# Link libraries
target_link_libraries(streaming_server 
                      ${GSTREAMER_LIBRARIES} 
                      ${GST_APP_LIBRARIES}
                      ${GST_VIDEO_LIBRARIES}
                      ${OpenCV_LIBS}
                      ${GTK3_LIBRARIES}
                      Threads::Threads
)

# Set GTK3 compile flags
target_compile_options(streaming_server PRIVATE ${GTK3_CFLAGS_OTHER})

# Optionally, add subdirectories for tests or modules
# add_subdirectory(tests)