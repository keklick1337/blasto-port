# sh_touch: controls on a touch screen without the screen: places, gestures and pictures of them.
add_library(sh_touch STATIC touch_gestures.cpp touch_icons.cpp touch_layout.cpp touch_sprites.cpp)
target_compile_features(sh_touch PUBLIC cxx_std_20)
target_include_directories(sh_touch PUBLIC ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(sh_touch PUBLIC sh_common)
target_compile_options(sh_touch PRIVATE -Wall -Wextra)
