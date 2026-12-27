# SPDX-License-Identifier: GPL-3.0-only
# Run in the Assimp source folder after the download.
#
# The FBX exporter numbers the vertices of every mesh of a node from 0
# although it writes them one after another, so a part with two textures
# comes out broken (still so in v6.0.2).
set(file code/AssetLib/FBX/FBXExporter.cpp)
file(READ ${file} text)
if(NOT text MATCHES "MC2: vertices of earlier meshes")
    set(old1 "              int32_t index = 0;\n")
    set(new1 "              int32_t index = int32_t(flattened_vertices.size() / 3); // MC2: vertices of earlier meshes\n")
    set(old2 "std::iota(vertex_indices.begin() + v_offset, vertex_indices.end(), 0);")
    set(new2 "std::iota(vertex_indices.begin() + v_offset, vertex_indices.end(), int32_t(flattened_vertices.size() / 3));")
    foreach(n 1 2)
        string(FIND "${text}" "${old${n}}" at)
        if(at EQUAL -1)
            message(FATAL_ERROR "MC2PatchAssimp: ${file} changed; check whether the FBX vertex fix is still needed")
        endif()
        string(REPLACE "${old${n}}" "${new${n}}" text "${text}")
    endforeach()
    file(WRITE ${file} "${text}")
endif()
