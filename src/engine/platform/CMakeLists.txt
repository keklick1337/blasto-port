# sh_platform: what a phone has and a desktop has not (phone.h).
add_library(sh_platform STATIC phone.cpp)
target_compile_features(sh_platform PUBLIC cxx_std_20)
target_include_directories(sh_platform PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(sh_platform PRIVATE sh_log ${SH_SDL3_TARGET} $<$<PLATFORM_ID:Android>:log>)
target_compile_options(sh_platform PRIVATE $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-Wall;-Wextra;-Wpedantic>)
