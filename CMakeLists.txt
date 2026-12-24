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

# Engines of the presentation: they are built without the folders of the interface libraries, which they cannot include
add_library(evisto_engine STATIC
	src/engine/algorithm.cpp
	src/engine/channels.cpp
)
target_include_directories(evisto_engine PRIVATE src)
if(MSVC)
	target_compile_options(evisto_engine PRIVATE /utf-8 /W3 /wd4244 /wd4267 /wd4996)
	target_compile_definitions(evisto_engine PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

# Core of the channels, sequences and threads, independent of the application; its console tests are built on demand
find_package(Threads REQUIRED)
add_library(evisto_core STATIC
	src/core/channels.cpp
	src/core/load.cpp
	src/core/mirror.cpp
	src/core/sequence.cpp
	src/core/thread.cpp
	src/core/widgets/algorithm.cpp
	src/core/widgets/block.cpp
	src/core/widgets/project.cpp
	src/core/widgets/sequential.cpp
	src/core/widgets/blocks/compare.cpp
	src/core/widgets/blocks/counter.cpp
	src/core/widgets/blocks/formula.cpp
	src/core/widgets/blocks/generator.cpp
	src/core/widgets/blocks/integrator.cpp
	src/core/widgets/blocks/math.cpp
	src/core/widgets/blocks/pid.cpp
	src/core/widgets/blocks/relay.cpp
	src/core/widgets/blocks/smooth.cpp
	src/core/widgets/blocks/stopwatch.cpp
	src/core/widgets/blocks/timer.cpp
	src/core/widgets/connection.cpp
	src/core/widgets/control.cpp
	src/core/widgets/form.cpp
	src/core/widgets/initial.cpp
	src/core/widgets/flow.cpp
	src/core/widgets/gear.cpp
	src/core/widgets/oscillator.cpp
	src/core/widgets/registry.cpp
	src/core/widgets/script.cpp
	src/core/widgets/sound.cpp
	src/core/widgets/table.cpp
	src/model/formula.cpp
)
target_include_directories(evisto_core PUBLIC src)
target_link_libraries(evisto_core PUBLIC Threads::Threads)
add_executable(evisto_core_tests EXCLUDE_FROM_ALL tests/core/main.cpp)
target_link_libraries(evisto_core_tests PRIVATE evisto_core)
target_compile_definitions(evisto_core_tests PRIVATE EVISTO_TESTS_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests")
if(MSVC)
	target_compile_options(evisto_core PRIVATE /utf-8 /W3 /wd4244 /wd4267)
	target_compile_definitions(evisto_core PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
# step() of the scripts run by the core, with the embedded Python
if(WIN32 AND CMAKE_SIZEOF_VOID_P EQUAL 8)
	add_executable(evisto_python_tests EXCLUDE_FROM_ALL tests/core/python.cpp
		src/script/python_runtime.cpp src/script/pyhost.cpp src/common/logger.cpp src/common/portable.cpp)
	target_include_directories(evisto_python_tests PRIVATE third/python/include)
	target_link_libraries(evisto_python_tests PRIVATE evisto_core imgui_app ${CMAKE_CURRENT_SOURCE_DIR}/third/python/lib/python3.lib delayimp)
	target_link_options(evisto_python_tests PRIVATE /DELAYLOAD:python3.dll)
	target_compile_definitions(evisto_python_tests PRIVATE EVISTO_PYTHON _CRT_SECURE_NO_WARNINGS)
	target_compile_options(evisto_python_tests PRIVATE /utf-8 /W3)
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
	src/common/portable.cpp
	src/model/presentation.cpp
	src/model/recording.cpp
	src/model/widget.cpp
	src/ui/app.cpp
	src/ui/app_editor.cpp
	src/ui/app_presenter.cpp
	src/ui/app_rehearse.cpp
	src/ui/app_comments.cpp
	src/ui/app_objects.cpp
	src/ui/app_widgets.cpp
	src/ui/app_poll.cpp
	src/ui/app_instrument.cpp
	src/ui/app_wires.cpp
	src/ui/channel_manager.cpp
	src/ui/document_manager.cpp
	src/ui/history_manager.cpp
	src/ui/editor.cpp
	src/ui/presentation_player.cpp
	src/ui/data_manager.cpp
	src/ui/script_manager.cpp
	src/ui/recording_manager.cpp
	src/ui/export_manager.cpp
	src/ui/connection_manager.cpp
	src/ui/core_services.cpp
	src/ui/core_simulation.cpp
	src/script/python_runtime.cpp
	src/ui/app_connections.cpp
	src/view/instruments.cpp
	src/view/controls.cpp
	src/net/vote_server.cpp
	src/model/formula.cpp
	src/net/midi.cpp
	src/net/serial.cpp
	src/net/poller.cpp
	src/net/socket.cpp
	src/net/mqtt_client.cpp
	src/ui/app_path.cpp
	src/ui/app_present.cpp
	src/ui/app_record.cpp
	src/ui/app_movie.cpp
	src/ui/app_import.cpp
	src/ui/app_information.cpp
	src/ui/app_plugin.cpp
	src/ui/app_pdf.cpp
	src/media/pdf_render.cpp
	src/import/xml.cpp
	src/import/builder.cpp
	src/import/pptx.cpp
	src/import/odp.cpp
	src/ui/app_bench.cpp
	src/ui/app_remote.cpp
	src/remote/channel.cpp
	src/remote/mcp.cpp
	src/remote/tools.cpp
	src/ui/app_about.cpp
	src/ui/app_splash.cpp
	src/ui/app_copy.cpp
	src/ui/app_joins.cpp
	src/ui/app_library.cpp
	src/ui/app_new.cpp
	src/ui/app_links.cpp
	src/ui/app_tools.cpp
	src/ui/app_export.cpp
	src/ui/curve_edit.cpp
	src/ui/app_file.cpp
	src/export/pdf.cpp
	src/ui/app_script.cpp
	src/ui/app_project.cpp
	src/ui/app_script_editor.cpp
	src/ui/app_media.cpp
	src/media/player.cpp
	src/media/sound.cpp
	src/media/audio_graph.cpp
	src/media/audio_io.cpp
	third/miniaudio/miniaudio.c
	src/media/microphone.cpp
	src/media/camera_thread.cpp
	src/common/clipboard.cpp
	src/common/qrcode.cpp
	src/ui/app_camera.cpp
	src/media/encoder.cpp
	src/common/association.cpp
	src/media/offline.cpp
	src/model/fields.cpp
	src/model/theme.cpp
	src/model/plugin_info.cpp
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
	src/ui/camera_controller.cpp
	src/ui/link_manager.cpp
	src/ui/preferences_editor.cpp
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
target_include_directories(evisto PRIVATE src third/implot third/miniaudio)
find_package(Threads REQUIRED)
target_link_libraries(evisto PRIVATE Threads::Threads ${CMAKE_DL_LIBS})
target_link_libraries(evisto PRIVATE evisto_engine evisto_core imgui_app imgui_widgets imgui_md imgui_prose hunspell)
if(WIN32)
	target_link_libraries(evisto PRIVATE ws2_32)
else()
	find_package(PkgConfig REQUIRED)
	pkg_check_modules(GSTREAMER REQUIRED IMPORTED_TARGET gstreamer-1.0>=1.16 gstreamer-app-1.0 gstreamer-video-1.0 gstreamer-audio-1.0)
	pkg_check_modules(POPPLER REQUIRED IMPORTED_TARGET poppler-cpp)
	target_link_libraries(evisto PRIVATE PkgConfig::GSTREAMER PkgConfig::POPPLER)
endif()

# The camera, by the library of each system
if(WIN32)
	target_sources(evisto PRIVATE evisto.rc src/media/camera_windows.cpp)
elseif(APPLE)
	enable_language(OBJCXX)
	target_sources(evisto PRIVATE src/media/camera_mac.mm)
	set_source_files_properties(src/media/camera_mac.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
	target_link_libraries(evisto PRIVATE "-framework AVFoundation" "-framework CoreMedia" "-framework CoreVideo" "-framework Foundation" "-framework CoreMIDI" "-framework CoreAudio" "-framework AudioToolbox" "-framework CoreFoundation")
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
	COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different ${CMAKE_CURRENT_SOURCE_DIR}/templates $<TARGET_FILE_DIR:evisto>/templates
	COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different ${CMAKE_CURRENT_SOURCE_DIR}/objects $<TARGET_FILE_DIR:evisto>/objects)
# the Python package of grammar-engine (with its lexicons in data/), flat beside the executable
if(EXISTS ${EVISTO_GRAMMAR_ENGINE_DIR}/grammar_engine)
	add_custom_command(TARGET evisto POST_BUILD
		COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different ${EVISTO_GRAMMAR_ENGINE_DIR}/grammar_engine $<TARGET_FILE_DIR:evisto>/grammar-engine)
endif()

# Linux: installation and Debian package (see linux/build-deb.sh). The program finds its resources beside the executable
# (through /proc/self/exe, which follows the link of /usr/bin), so everything goes in /usr/lib/evisto; the data of the user
# go in ~/.local/share/evisto.
if(UNIX AND NOT APPLE)
	set(EVISTO_LIB lib/evisto)
	install(TARGETS evisto RUNTIME DESTINATION ${EVISTO_LIB})
	foreach(resource fonts lang dict icons samples templates objects)
		install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/${resource}/ DESTINATION ${EVISTO_LIB}/${resource})
	endforeach()
	if(EXISTS ${EVISTO_GRAMMAR_ENGINE_DIR}/grammar_engine)
		install(DIRECTORY ${EVISTO_GRAMMAR_ENGINE_DIR}/grammar_engine/ DESTINATION ${EVISTO_LIB}/grammar-engine
			PATTERN "__pycache__" EXCLUDE PATTERN "*.pyc" EXCLUDE)
	endif()
	install(CODE "
		file(MAKE_DIRECTORY \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/bin\")
		execute_process(COMMAND \${CMAKE_COMMAND} -E create_symlink ../${EVISTO_LIB}/evisto \"\$ENV{DESTDIR}\${CMAKE_INSTALL_PREFIX}/bin/evisto\")
	")
	# the desktop file has the same name as the AppStream id, so the software centers link the two; the .evo files open with Evisto
	install(FILES linux/evisto.desktop DESTINATION share/applications RENAME com.rebisway.evisto.desktop)
	install(FILES linux/evisto.metainfo.xml DESTINATION share/metainfo RENAME com.rebisway.evisto.metainfo.xml)
	install(FILES linux/evisto-mime.xml DESTINATION share/mime/packages RENAME evisto.xml)
	foreach(size 16 32 48 256)
		install(FILES icons/evisto-${size}.png DESTINATION share/icons/hicolor/${size}x${size}/apps RENAME evisto.png)
	endforeach()
	install(FILES LICENSE DESTINATION share/doc/evisto RENAME copyright)
	install(FILES third/miniaudio/LICENSE DESTINATION share/doc/evisto RENAME miniaudio-license)

	# the version comes from src/common/version.h
	file(STRINGS ${CMAKE_CURRENT_SOURCE_DIR}/src/common/version.h version_line REGEX "^#define EVISTO_VERSION ")
	string(REGEX REPLACE ".*\"([^\"]+)\".*" "\\1" EVISTO_VERSION "${version_line}")
	set(CPACK_PACKAGE_NAME "evisto")
	set(CPACK_PACKAGE_VERSION "${EVISTO_VERSION}")
	set(CPACK_PACKAGE_CONTACT "Thomas Gourgnier <contact@rebisway.com>")
	set(CPACK_PACKAGE_VENDOR "Rebisway")
	set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Presentations as one big picture, with live data and Python")
	set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/rebisway/evisto")
	set(CPACK_PACKAGING_INSTALL_PREFIX "/usr")
	set(CPACK_STRIP_FILES ON)
	set(CPACK_GENERATOR "DEB")
	set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
	set(CPACK_DEBIAN_PACKAGE_SECTION "graphics")
	set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
	# Python 3.12 or later: the scripts and the grammar checker use its stable ABI and its standard library
	set(CPACK_DEBIAN_PACKAGE_DEPENDS "python3 (>= 3.12), libgl1")
	# file dialogs, update check, links, copy as a picture (Wayland or X11), Vulkan
	set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "zenity | kdialog, curl, xdg-utils, wl-clipboard | xclip, libvulkan1, libpulse0 | libasound2t64 | libasound2, gstreamer1.0-plugins-base, gstreamer1.0-plugins-good, gstreamer1.0-plugins-bad, gstreamer1.0-plugins-ugly, gstreamer1.0-libav, gstreamer1.0-pulseaudio | gstreamer1.0-alsa")
	set(CPACK_DEBIAN_PACKAGE_SUGGESTS "fonts-noto-cjk")
	# see linux/portable-python.sh
	if(Python3_Development.Embed_FOUND)
		set(CPACK_EVISTO_LINUX_DIR ${CMAKE_CURRENT_SOURCE_DIR}/linux)
		set(CPACK_POST_BUILD_SCRIPTS ${CMAKE_CURRENT_SOURCE_DIR}/linux/portable_python.cmake)
	endif()
	include(CPack)
endif()
