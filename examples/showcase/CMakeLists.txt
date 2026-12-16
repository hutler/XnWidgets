add_executable(XnShowcase WIN32 entry.cpp showcase.cpp forms.cpp illustrations.cpp
    ../control_lab.cpp ../gallery.cpp ../gizmo.cpp ../splitter.cpp)
set_target_properties(XnShowcase PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
target_compile_definitions(XnShowcase PRIVATE XN_SHOWCASE)
target_link_libraries(XnShowcase PRIVATE xn_workspace xn_table_tools xn_drawing xn_svg xn_path_editor xn_demo_preferences xn_notes_catalogs
    xn_nodes xn_sequencer xn_gizmo xn_curves xn_gradient xn_range_slider
    xn_command_palette ${xn_lab_controls})
if(MSVC)
    target_compile_options(XnShowcase PRIVATE /utf-8 /W4)
    target_link_options(XnShowcase PRIVATE
        "/MANIFESTDEPENDENCY:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'")
endif()

# The full examples run in independent processes with their own event loops.
add_dependencies(XnShowcase XnVectorStudio XnInputLab XnRepaint XnBasic XnGallery XnSettings XnSplitter XnNestedForm XnToolbar XnWidgets
    XnContentBrowser XnControlLab XnCurveStudio XnGizmo XnTools XnStudioMenus XnDocumentTabs XnNotes
    XnObjectInspector XnTextInspector)
if(TARGET XnPlatformDemo)
    add_dependencies(XnShowcase XnPlatformDemo)
endif()
if(TARGET XnSkinPreview)
    add_dependencies(XnShowcase XnSkinPreview)
    target_compile_definitions(XnShowcase PRIVATE XN_SHOWCASE_SKINS)
    target_link_libraries(XnShowcase PRIVATE xn_skins)
    add_custom_command(TARGET XnShowcase POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${PROJECT_SOURCE_DIR}/extensions/skins/packs/cobalt"
                "$<TARGET_FILE_DIR:XnShowcase>/extensions/skins/packs/cobalt" VERBATIM)
endif()
if(BUILD_TESTING)
    add_test(NAME showcase_gallery COMMAND XnShowcase --check)
    set_tests_properties(showcase_gallery PROPERTIES TIMEOUT 35)
    if(WIN32)
        add_executable(xn_showcase_windows_test ../../tests/showcase_win32.cpp)
        target_compile_features(xn_showcase_windows_test PRIVATE cxx_std_17)
        target_link_libraries(xn_showcase_windows_test PRIVATE user32)
        if(MSVC)
            target_compile_options(xn_showcase_windows_test PRIVATE /utf-8 /W4)
        endif()
        add_test(NAME showcase_launch_windows COMMAND xn_showcase_windows_test $<TARGET_FILE:XnShowcase>)
        set_tests_properties(showcase_launch_windows PROPERTIES TIMEOUT 25 SKIP_RETURN_CODE 77)
    endif()
endif()
