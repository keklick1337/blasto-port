# blasto-sound: the music, a sound or a line of speech as a WAV, without a device; and the notes as text.
add_executable(blasto-sound main.cpp)
target_link_libraries(blasto-sound PRIVATE bl_view sh_audio sh_audio_formats)
