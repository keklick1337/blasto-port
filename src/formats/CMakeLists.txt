# General file formats (docs/ENGINE.md). Blasto's own formats are in blasto/ (bl_formats).
foreach(_format IN ITEMS common disc iso9660 png tim audio gltf)
    add_subdirectory(${_format})
endforeach()
