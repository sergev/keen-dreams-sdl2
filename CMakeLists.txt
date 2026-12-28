cmake_minimum_required(VERSION 3.10)

project(KDreams C)

if (NOT APPLE)
    if (CMAKE_SIZEOF_VOID_P MATCHES "8")
        set(BIN_RPATH "\$ORIGIN/x86_64")
    else()
        set(BIN_RPATH "\$ORIGIN/x86")
    endif()

    set(CMAKE_SKIP_BUILD_RPATH TRUE)
    set(CMAKE_BUILD_WITH_INSTALL_RPATH TRUE)
    set(CMAKE_INSTALL_RPATH ${BIN_RPATH})
    set(CMAKE_INSTALL_RPATH_USE_LINK_PATH FALSE)
endif()

set(OpenGL_GL_PREFERENCE LEGACY)
find_package(OpenGL REQUIRED)
find_package(GLEW REQUIRED)
find_package(SDL2 REQUIRED)
# The sources include <SDL2/SDL.h>, so we need the parent directory.
find_path(SDL2_PARENT_DIR SDL2/SDL.h REQUIRED)

if (UNIX)
	if (NOT APPLE)
		add_definitions(-DTARGET_OS_LINUX)
	endif()
	add_definitions(-Wno-write-strings -Wno-attributes -Wno-deprecated)
endif (UNIX)

set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -std=gnu99 -funsigned-char")
set(KDREAMS_ID_SRCS
id_heads.h
id_ca.h
id_ca.c
id_in.h
id_in.c
id_mm.h
id_mm.c
id_rf.h
id_rf.c
id_rf_a.c
id_sd.h
id_sd.c
id_us.h
id_us.c
id_us_a.c
id_vw.h
id_vw.c
id_vw_a.c
id_vw_ae.c
id_vw_conv.c
id_vw_gl.c
)

set(KDREAMS_KD_SRCS
kd_stat.c
#kd_stat_steam.cpp
kd_stat_null.c
kd_def.h
kd_act1.c
kd_act2.c
kd_demo.c
kd_keen.c
kd_main.c
kd_play.c
kd_compat.c
icon.c
)

set(KDREAMS_SOFTDISK_SRCS
lzhuff.h
lzhuf.c
lzw.h
sl_file.h
soft.h
soft.c
gelib.h
gelib.c
jam_io.h
jam_io.c

)

add_executable(KDreams
${KDREAMS_ID_SRCS}
${KDREAMS_KD_SRCS}
${KDREAMS_SOFTDISK_SRCS}
)

target_include_directories(KDreams PRIVATE ${SDL2_PARENT_DIR})
target_link_libraries(KDreams
#steam_api
GLEW::GLEW
OpenGL::GL
SDL2::SDL2
m
)

install(TARGETS KDreams RUNTIME DESTINATION bin)

# Converts the DOS shareware v1.13 data files to the format used here.
add_executable(kdconvert
tools/kdconvert.c
tools/nuked_opl3.h
tools/nuked_opl3.c
sounds/jhuff.c
)

# By default, convert the DOS data in keendr13/ and link it into the executable.
option(KDREAMS_EMBED "Embed the data files in KDreams, instead of loading them at run time" ON)
set(KDREAMS_DATA_DIR "" CACHE PATH
	"Directory with other data files to embed, in the Steam format (empty: use keendr13)")
if (KDREAMS_EMBED)
	enable_language(ASM)
	include(cmake/EmbedData.cmake)
	if (KDREAMS_DATA_DIR)
		embed_data(KDreams "${KDREAMS_DATA_DIR}")
	else()
		embed_dos_data(KDreams "${CMAKE_SOURCE_DIR}/keendr13")
	endif()
endif()
