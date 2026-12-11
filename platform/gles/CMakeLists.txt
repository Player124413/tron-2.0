project(LIB_D3D9GLES)

if(EMSCRIPTEN)
	# Emscripten has the GLES3 headers and the WebGL 2 implementation; the d3d9.h header comes
	# from the dxvk-native headers (see platform/web/scripts/container-build.sh).
	find_file(D3D9_HEADER d3d9.h PATHS ${DXVK_INCLUDE_DIRS} NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
	set(PLATFORM_SRC d3d9_gles_platform_web.cpp)
else()
	# macOS runs the shim on ANGLE, Android on the EGL and GL ES 3 libraries of the NDK. Both get the
	# context through SDL, so the platform file is the same.
	find_package(SDL2 REQUIRED)
	set(PLATFORM_SRC d3d9_gles_platform_sdl.cpp)
endif()

set(GEN_DIR ${CMAKE_CURRENT_BINARY_DIR}/gen)
set(GEN_HEADER ${GEN_DIR}/d3d9_unsupported.h)
add_custom_command(OUTPUT ${GEN_HEADER}
	COMMAND ${NODE_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/gen-d3d9-unsupported.mjs ${D3D9_HEADER} ${GEN_HEADER}
	DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/gen-d3d9-unsupported.mjs ${CMAKE_CURRENT_SOURCE_DIR}/d3d9-header.mjs ${D3D9_HEADER}
	COMMENT "Generating the D3D9 unsupported-method base classes")

add_library(${PROJECT_NAME} STATIC
	${GEN_HEADER}
	d3d9_gles.cpp
	d3d9_gles_device.cpp
	d3d9_gles_ffp.cpp
	d3d9_gles_ps.cpp
	d3d9_gles_resources.cpp
	${PLATFORM_SRC})

target_include_directories(${PROJECT_NAME} PRIVATE ${GEN_DIR} ${DXVK_INCLUDE_DIRS} ${GLES3_INCLUDE_DIR} ${SDL2_INCLUDE_DIRS})
# On Android the NDK's clang warns about code the desktop builds accept, and -Werror would stop the
# build over warnings that are not ours to fix while the port is young.
if(ANDROID)
	target_compile_options(${PROJECT_NAME} PRIVATE -Wall)
else(ANDROID)
	target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Werror)
endif(ANDROID)
if(ANDROID)
	# The NDK sysroot has the EGL and GL ES 3 headers and the libraries of the device. ES 3.x needs
	# libGLESv3: the stub of libGLESv2 stops at ES 2.0 on the link line, so glGetStringi and
	# glSamplerParameteri, and everything else that arrived with ES 3.0, stay undefined with it.
	target_link_libraries(${PROJECT_NAME} PUBLIC EGL GLESv3)
else()
	target_link_libraries(${PROJECT_NAME} PUBLIC ${ANGLE_GLESV2_LIBRARY})
endif()

if(NOT EMSCRIPTEN AND NOT ANDROID)
	# Pixel test of the subset: d3dgl_pixel_test draws known textures and checks the back buffer.
	# It is a desktop program (a window and a GL ES 3 context): the Android build has no such runner.
	add_executable(d3dgl_pixel_test test/d3dgl_pixel_test.cpp)
	target_include_directories(d3dgl_pixel_test PRIVATE ${DXVK_INCLUDE_DIRS} ${GLES3_INCLUDE_DIR} ${SDL2_INCLUDE_DIRS})
	target_compile_options(d3dgl_pixel_test PRIVATE -Wall -Werror)
	target_link_libraries(d3dgl_pixel_test PRIVATE ${PROJECT_NAME} ${SDL2_LIBRARIES})
	if(APPLE)
		set_target_properties(d3dgl_pixel_test PROPERTIES BUILD_RPATH "@executable_path")
	endif()
endif()
