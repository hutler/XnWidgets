# Each binary has the same entry point, file name and UI link settings as XnBasic.
# Even the positive controls link every candidate archive, but exercise just one.
set(probes xn_testing xn_drawing xn_vector xn_path_editor xn_svg xn_file_dialogs xn_curves xn_gradient xn_commands xn_command_palette xn_automation xn_thumbnails xn_multi_edit xn_document_tabs xn_table_tools
    ${xn_lab_controls})
set(probe_paths)
foreach(module IN ITEMS unused ${probes})
    set(app xn_probe_${module})
    add_executable(${app} WIN32 examples/basic.cpp)
    set_target_properties(${app} PROPERTIES OUTPUT_NAME XnBasic
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/footprint/${module}")
    if(NOT module STREQUAL "unused")
        target_sources(${app} PRIVATE "${CMAKE_CURRENT_LIST_DIR}/${module}.cpp")
    endif()
    target_link_libraries(${app} PRIVATE xn_ui ${probes})
    xn_test_link_map(${app})
    list(APPEND probe_paths "-D${module}=$<TARGET_FILE:${app}>")
endforeach()
add_test(NAME extension_footprint COMMAND ${CMAKE_COMMAND}
    "-DBASIC=$<TARGET_FILE:XnBasic>" "-DMODULES=${probes}" ${probe_paths}
    "-DRELEASE=$<CONFIG:Release>"
    "-DMAP_PREFIX=${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>-"
    "-DREPORT=${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>-footprint.md"
    "-DTOOLCHAIN=${CMAKE_SYSTEM_NAME} ${CMAKE_SYSTEM_PROCESSOR} / ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION} / $<CONFIG>"
    -P "${CMAKE_CURRENT_LIST_DIR}/check.cmake")
