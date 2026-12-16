# Evisto - presentation on a wheel of slides (Dear ImGui, Vulkan or OpenGL, GLFW)
cmake_minimum_required(VERSION 3.16)
project(evisto LANGUAGES C CXX)
if(MSVC)
	add_compile_options(/MP)				# the files of a target compile in parallel
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
	set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Libraries: in third/ when the repository is cloned with its submodules, else in the sibling folders.
# imgui-app brings Dear ImGui 1.92 (dynamic font sizes, needed to zoom text) and GLFW; imgui-widgets brings imgui_md and imgui_prose.
foreach(lib imgui-app imgui-widgets grammar-engine)
	string(TOUPPER "EVISTO_${lib}_DIR" var)
	string(REPLACE "-" "_" var "${var}")
	if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/third/${lib}/README.md)
		set(${var} "${CMAKE_CURRENT_SOURCE_DIR}/third/${lib}" CACHE PATH "Folder of ${lib}")
	else()
		set(${var} "${CMAKE_CURRENT_SOURCE_DIR}/../${lib}" CACHE PATH "Folder of ${lib}")
	endif()
endforeach()
add_subdirectory(${EVISTO_IMGUI_APP_DIR} imgui-app)
add_subdirectory(${EVISTO_IMGUI_WIDGETS_DIR} imgui-widgets)

file(GLOB HUNSPELL_SOURCES third/hunspell/*.cxx)
add_library(hunspell STATIC ${HUNSPELL_SOURCES})
target_compile_definitions(hunspell PUBLIC HUNSPELL_STATIC)
target_include_directories(hunspell PUBLIC third/hunspell)
if(MSVC)
	target_compile_options(hunspell PRIVATE /w)
endif()

add_executable(evisto
	src/main.cpp
	src/analysis/checker.cpp
	src/analysis/grammar.cpp
	src/analysis/lexicon.cpp
	src/analysis/pygrammar.cpp
	src/analysis/spell.cpp
	src/common/i18n.cpp
	src/common/lang.cpp
	src/common/logger.cpp
	src/model/presentation.cpp
	src/model/recording.cpp
	src/model/widget.cpp
	src/ui/app.cpp
	src/ui/app_editor.cpp
	src/ui/app_presenter.cpp
	src/ui/app_path.cpp
	src/ui/app_present.cpp
	src/ui/app_record.cpp
	src/ui/app_movie.cpp
	src/ui/app_bench.cpp
	src/ui/app_remote.cpp
	src/remote/channel.cpp
	src/remote/mcp.cpp
	src/remote/tools.cpp
	src/ui/app_about.cpp
	src/ui/app_copy.cpp
	src/ui/app_joins.cpp
	src/ui/app_library.cpp
	src/ui/app_links.cpp
	src/ui/app_tools.cpp
	src/ui/app_export.cpp
	src/ui/curve_edit.cpp
	src/ui/app_file.cpp
	src/export/pdf.cpp
	src/ui/app_script.cpp
	src/ui/app_script_editor.cpp
	src/ui/app_media.cpp
	src/media/player.cpp
	src/media/sound.cpp
	src/media/microphone.cpp
	src/media/camera_thread.cpp
	src/common/clipboard.cpp
	src/common/qrcode.cpp
	src/ui/app_camera.cpp
	src/media/encoder.cpp
	src/common/association.cpp
	src/media/offline.cpp
	src/model/fields.cpp
	src/ui/app_history.cpp
	src/script/pyhost.cpp
	src/common/sha256.cpp
	src/common/text_diff.cpp
	src/common/zip.cpp
	src/data/table.cpp
	src/drawing/drawing.cpp
	src/drawing/dxf.cpp
	src/drawing/svg.cpp
	src/ui/app_annotate.cpp
	src/ui/app_data.cpp
	src/ui/app_form.cpp
	src/ui/app_group.cpp
	src/ui/app_drawing.cpp
	src/view/data_view.cpp
	src/view/data_charts.cpp
	src/ui/app_select.cpp
	src/ui/app_shapes.cpp
	src/common/update_check.cpp
	src/script/pyscript.cpp
	src/script/pyui_canvas.cpp
	src/script/pyui_forms.cpp
	src/script/pyui_play.cpp
	third/implot/implot.cpp
	third/implot/implot_items.cpp
	src/ui/preferences.cpp
	src/ui/prose_field.cpp
	src/view/camera.cpp
	src/view/fonts.cpp
	src/view/highlight.cpp
	src/view/renderer.cpp
	src/view/text_trace.cpp
	src/view/textures.cpp
	src/view/layout.cpp
	src/view/opening.cpp
	src/view/path.cpp
	src/view/polygon.cpp
	src/view/connector.cpp
	src/view/shapes.cpp)
target_include_directories(evisto PRIVATE src third/implot)
target_link_libraries(evisto PRIVATE imgui_app imgui_widgets imgui_md imgui_prose hunspell)

# The camera, by the library of each system
if(WIN32)
	target_sources(evisto PRIVATE evisto.rc src/media/camera_windows.cpp)
elseif(APPLE)
	enable_language(OBJCXX)
	target_sources(evisto PRIVATE src/media/camera_mac.mm)
	set_source_files_properties(src/media/camera_mac.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
	target_link_libraries(evisto PRIVATE "-framework AVFoundation" "-framework CoreMedia" "-framework CoreVideo" "-framework Foundation")
	# macOS stops a program that opens the camera without saying why
	target_link_options(evisto PRIVATE "LINKER:-sectcreate,__TEXT,__info_plist,${CMAKE_CURRENT_SOURCE_DIR}/evisto.plist")
else()
	target_sources(evisto PRIVATE src/media/camera_linux.cpp)
endif()

# Python 3.12 or later for grammar-engine, optional at run time: stable ABI; on Windows python3.dll is loaded on first use
if(WIN32)
	if(CMAKE_SIZEOF_VOID_P EQUAL 8)
		target_include_directories(evisto PRIVATE third/python/include)
		target_link_libraries(evisto PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/third/python/lib/python3.lib delayimp)
		target_link_options(evisto PRIVATE /DELAYLOAD:python3.dll)
		target_compile_definitions(evisto PRIVATE EVISTO_PYTHON)
	endif()
else()
	find_package(Python3 3.12 COMPONENTS Development.Embed)
	if(Python3_Development.Embed_FOUND)
		target_link_libraries(evisto PRIVATE Python3::Python)
		target_compile_definitions(evisto PRIVATE EVISTO_PYTHON)
	endif()
endif()
if(MSVC)
	target_compile_options(evisto PRIVATE /utf-8 /W3 /wd4244 /wd4267 /wd4996)
	target_compile_definitions(evisto PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

# Resources beside the executable
add_custom_command(TARGET evisto POST_BUILD
	COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different ${CMAKE_CURRENT_SOURCE_DIR}/fonts $<TARGET_FILE_DIR:evisto>/fonts
	COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different ${CMAKE_CURRENT_SOURCE_DIR}/lang $<TARGET_FILE_DIR:evisto>/lang
	COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different ${CMAKE_CURRENT_SOURCE_DIR}/dict $<TARGET_FILE_DIR:evisto>/dict
	COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different ${CMAKE_CURRENT_SOURCE_DIR}/icons $<TARGET_FILE_DIR:evisto>/icons
	COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different ${CMAKE_CURRENT_SOURCE_DIR}/samples $<TARGET_FILE_DIR:evisto>/samples
	COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different ${CMAKE_CURRENT_SOURCE_DIR}/templates $<TARGET_FILE_DIR:evisto>/templates)
# the Python package of grammar-engine (with its lexicons in data/), flat beside the executable
if(EXISTS ${EVISTO_GRAMMAR_ENGINE_DIR}/grammar_engine)
	add_custom_command(TARGET evisto POST_BUILD
		COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different ${EVISTO_GRAMMAR_ENGINE_DIR}/grammar_engine $<TARGET_FILE_DIR:evisto>/grammar-engine)
endif()
