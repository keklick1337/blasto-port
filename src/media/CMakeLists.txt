# sh_fmv: the console's movies (.STR): the stream, picture and sound decoders and the player.
add_library(sh_fmv STATIC fmv/mdec_decoder.cpp fmv/str_stream.cpp fmv/movie.cpp)
target_compile_features(sh_fmv PUBLIC cxx_std_20)
target_include_directories(sh_fmv PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(sh_fmv PUBLIC sh_common sh_audio_formats sh_audio sh_gfx PRIVATE sh_log)
target_compile_options(sh_fmv PRIVATE -Wall -Wextra -Wno-missing-field-initializers)
