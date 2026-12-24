# bl_session: one game on several machines: a host whose world counts and clients that show it. Messages in, messages
# out; what carries them (src/net/transport) and who may join are up to the program. No part of the program uses it yet.
add_library(bl_session STATIC client.cpp host.cpp messages.cpp smoother.cpp snapshot.cpp)
target_link_libraries(bl_session PUBLIC bl_game sh_net PRIVATE sh_miniz sh_log)
target_compile_options(bl_session PRIVATE
    $<$<OR:$<CXX_COMPILER_ID:GNU>,$<CXX_COMPILER_ID:Clang>,$<CXX_COMPILER_ID:AppleClang>>:-Wall -Wextra -Wno-missing-field-initializers>)
