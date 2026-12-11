# FIXME: Looks like the code in Engine/clientfx is newer
project(TRON_ClientFXDLL)
cmake_minimum_required(VERSION 3.16)

find_package(SDL2 REQUIRED)

# Android has no pkg-config: the NDK toolchain file gives the include and link flags.
if(LINUX AND NOT ANDROID)
include(FindPkgConfig)
endif(LINUX AND NOT ANDROID)

link_libraries(LIB_Random)

add_library(${PROJECT_NAME} SHARED
	BaseFx.cpp
	bouncychunkfx.cpp
	camjitterfx.cpp
	camwobblefx.cpp
	clientfx.cpp
	CreateFX.cpp
	cycletimer.cpp
	../shared/DebugNew.cpp
	dynalightfx.cpp
	fallingstufffx.cpp
	FlareSpriteFX.cpp
	lightningfx.cpp
	LTBbouncychunkfx.cpp
	ltbmodelfx.cpp
	../../engine/sdk/inc/ltmodule.cpp
	../../engine/sdk/inc/ltquatbase.cpp
	nullfx.cpp
	ParticleSystemFX.cpp
	playrandomsoundfx.cpp
	playsoundfx.cpp
	polyfanfx.cpp
	polytubefx.cpp
	spritefx.cpp
	spritesystemfx.cpp
	stdafx.cpp)

if(ANDROID)
	set_target_properties(${PROJECT_NAME}
		PROPERTIES OUTPUT_NAME ClientFx
		SUFFIX .so)
else(ANDROID)
	set_target_properties(${PROJECT_NAME}
		PROPERTIES OUTPUT_NAME ClientFx
		SUFFIX .fxd)
endif(ANDROID)

add_definitions(-DNOPS2 -DMEMTRACK_CLIENTFX)

include_directories(../shared
	../../engine/sdk/inc
	../../engine/libs/MFCStub
	../../engine/libs/RandomGen/src
	${SDL2_INCLUDE_DIRS}
	../../engine/libs/stdlith)

if(LINUX)
    set_target_properties(${PROJECT_NAME} PROPERTIES COMPILE_FLAGS "-fPIC -fpermissive")
endif(LINUX)
