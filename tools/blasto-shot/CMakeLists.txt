# blasto-shot: draws moments taken out of the original by capture.py with the port's renderer, for a comparison.
add_executable(blasto-shot main.cpp)
target_link_libraries(blasto-shot PRIVATE bl_scene bl_open sh_device sh_png sh_i18n SDL3::SDL3)
