# sh_audio: the mixer (sounds with the console's envelope and reverb, streams), and the output device.
find_package(Threads REQUIRED)
add_library(sh_audio STATIC envelope.cpp mixer.cpp output.cpp reverb.cpp tables.cpp)
target_compile_features(sh_audio PUBLIC cxx_std_20)
target_include_directories(sh_audio PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(sh_audio PUBLIC sh_common sh_audio_formats Threads::Threads PRIVATE sh_log ${SH_SDL3_TARGET})
target_compile_options(sh_audio PRIVATE -Wall -Wextra)
