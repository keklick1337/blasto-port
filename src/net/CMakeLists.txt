# sh_net: what a network game needs below its own messages: the byte format, a peer-to-peer link (cmake/net.cmake) and a
# simulated bad network. No game uses it yet.
find_package(Threads REQUIRED)
add_library(sh_net STATIC protocol/wire.cpp transport/peer_link.cpp)
target_compile_features(sh_net PUBLIC cxx_std_20)
target_include_directories(sh_net PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(sh_net PUBLIC sh_common Threads::Threads)
if(SH_HAVE_DATACHANNEL)
    target_compile_definitions(sh_net PRIVATE SH_HAVE_DATACHANNEL=1)
    target_link_libraries(sh_net PRIVATE LibDataChannel::LibDataChannelStatic MbedTLS::MbedTLS)
else()
    target_compile_definitions(sh_net PRIVATE SH_HAVE_DATACHANNEL=0)
endif()
target_compile_options(sh_net PRIVATE -Wall -Wextra)
