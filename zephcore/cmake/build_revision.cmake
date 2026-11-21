# SPDX-License-Identifier: MIT
function(zephcore_add_build_revision target source_root output_dir)
    set(revision_source "${output_dir}/zephcore_build_revision.c")
    add_custom_target(zephcore_build_revision
        COMMAND ${CMAKE_COMMAND}
            "-DSOURCE_ROOT=${source_root}"
            "-DOUTPUT_FILE=${revision_source}"
            -P "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/generate_build_revision.cmake"
        BYPRODUCTS "${revision_source}"
        VERBATIM)
    target_sources(${target} PRIVATE "${revision_source}")
    add_dependencies(${target} zephcore_build_revision)
endfunction()
