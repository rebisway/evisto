# Rondo - presentation on a wheel of slides (Dear ImGui, OpenGL, GLFW)
cmake_minimum_required(VERSION 3.16)
project(rondo LANGUAGES C CXX)
if(MSVC)
	add_compile_options(/MP)				# the files of a target compile in parallel
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
	set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Sibling projects: Dear ImGui 1.92 (dynamic font sizes, needed to zoom text), imgui-app, imgui-widgets
set(IMGUI_APP_IMGUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../binote/third/imgui-1.92.1" CACHE PATH "Dear ImGui folder")
if(WIN32)
	set(IMGUI_APP_GLFW_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../openpostpro/openpostpro" CACHE PATH "Folder with a prebuilt GLFW")
endif()
add_subdirectory(../imgui-app imgui-app)
add_subdirectory(../imgui-widgets imgui-widgets)

# From binote: the markdown renderer (imgui-md), the prose editor (imgui-prose) and Hunspell; grammar-engine and its lexicon are found at run time
set(RONDO_BINOTE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../binote" CACHE PATH "Folder of binote")
file(GLOB HUNSPELL_SOURCES ${RONDO_BINOTE_DIR}/binote-app/third/hunspell/*.cxx)
add_library(hunspell STATIC ${HUNSPELL_SOURCES})
target_compile_definitions(hunspell PUBLIC HUNSPELL_STATIC)
target_include_directories(hunspell PUBLIC ${RONDO_BINOTE_DIR}/binote-app/third/hunspell)
if(MSVC)
	target_compile_options(hunspell PRIVATE /w)
endif()
add_library(imgui_md STATIC ${RONDO_BINOTE_DIR}/imgui-md/src/imgui_md.cpp ${RONDO_BINOTE_DIR}/imgui-md/third/md4c/md4c.c)
target_include_directories(imgui_md PUBLIC ${RONDO_BINOTE_DIR}/imgui-md/include ${IMGUI_APP_IMGUI_DIR} PRIVATE ${RONDO_BINOTE_DIR}/imgui-md/third/md4c)
add_library(imgui_prose STATIC ${RONDO_BINOTE_DIR}/imgui-prose/src/imgui_prose.cpp)
target_include_directories(imgui_prose PUBLIC ${RONDO_BINOTE_DIR}/imgui-prose/include ${IMGUI_APP_IMGUI_DIR})

add_executable(rondo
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
	src/model/widget.cpp
	src/ui/app.cpp
	src/ui/app_editor.cpp
	src/ui/app_presenter.cpp
	src/ui/app_about.cpp
	src/ui/app_links.cpp
	src/ui/app_tools.cpp
	src/ui/preferences.cpp
	src/ui/prose_field.cpp
	src/view/camera.cpp
	src/view/fonts.cpp
	src/view/highlight.cpp
	src/view/renderer.cpp
	src/view/textures.cpp
	src/view/wheel.cpp)
target_include_directories(rondo PRIVATE src)
target_link_libraries(rondo PRIVATE imgui_app imgui_widgets imgui_md imgui_prose hunspell)

if(WIN32)
	target_sources(rondo PRIVATE rondo.rc)
endif()

# Python 3.12 or later for grammar-engine, optional at run time: stable ABI; on Windows python3.dll is loaded on first use
if(WIN32)
	if(EXISTS ${IMGUI_APP_GLFW_DIR}/lib/python/python3.lib)
		target_include_directories(rondo PRIVATE ${IMGUI_APP_GLFW_DIR}/src/third/python/313)
		target_link_libraries(rondo PRIVATE ${IMGUI_APP_GLFW_DIR}/lib/python/python3.lib delayimp)
		target_link_options(rondo PRIVATE /DELAYLOAD:python3.dll)
		target_compile_definitions(rondo PRIVATE RONDO_PYTHON)
	endif()
else()
	find_package(Python3 3.12 COMPONENTS Development.Embed)
	if(Python3_Development.Embed_FOUND)
		target_link_libraries(rondo PRIVATE Python3::Python)
		target_compile_definitions(rondo PRIVATE RONDO_PYTHON)
	endif()
endif()
if(MSVC)
	target_compile_options(rondo PRIVATE /utf-8 /W3 /wd4244 /wd4267 /wd4996)
	target_compile_definitions(rondo PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()

# Resources beside the executable
add_custom_command(TARGET rondo POST_BUILD
	COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different ${CMAKE_CURRENT_SOURCE_DIR}/fonts $<TARGET_FILE_DIR:rondo>/fonts
	COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different ${CMAKE_CURRENT_SOURCE_DIR}/lang $<TARGET_FILE_DIR:rondo>/lang
	COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different ${CMAKE_CURRENT_SOURCE_DIR}/dict $<TARGET_FILE_DIR:rondo>/dict
	COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different ${CMAKE_CURRENT_SOURCE_DIR}/icons $<TARGET_FILE_DIR:rondo>/icons)
# the Python package of grammar-engine (with its lexicons in data/), flat beside the executable
if(EXISTS ${RONDO_BINOTE_DIR}/grammar-engine/grammar_engine)
	add_custom_command(TARGET rondo POST_BUILD
		COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different ${RONDO_BINOTE_DIR}/grammar-engine/grammar_engine $<TARGET_FILE_DIR:rondo>/grammar-engine)
endif()
