# PCM and the two ADPCM codings of the PlayStation (sound chip and CD-XA).
add_library(sh_audio_formats STATIC spu_adpcm.cpp wav.cpp xa_adpcm.cpp)
target_link_libraries(sh_audio_formats PUBLIC sh_common)
target_compile_options(sh_audio_formats PRIVATE -Wall -Wextra -Wpedantic)
