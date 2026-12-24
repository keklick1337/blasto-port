# sh_loop: fixed ticks under a free frame rate, the frame rate cap, frame timing.
add_library(sh_loop STATIC exit_watch.cpp frame_limiter.cpp profiler.cpp)
target_compile_features(sh_loop PUBLIC cxx_std_20)
target_include_directories(sh_loop PUBLIC ${PROJECT_SOURCE_DIR}/src)
find_package(Threads REQUIRED)
target_link_libraries(sh_loop PRIVATE sh_log Threads::Threads)
target_compile_options(sh_loop PRIVATE -Wall -Wextra)
