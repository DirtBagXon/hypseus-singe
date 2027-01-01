set( LIB_SOURCES
    singeproxy.cpp lapi.c lcode.c ldo.c lgc.c llex.c
    loadlib.c loslib.c lstate.c ltable.c lundump.c print.c
    lauxlib.c ldblib.c ldump.c linit.c lmathlib.c lobject.c
    lparser.c lstring.c ltablib.c lvm.c random.c lbaselib.c
    luretro.c luars232.c rs232.c lstrlib.c ltm.c lzio.c lbit.c
    ldebug.c lfunc.c liolib.c lmem.c lopcodes.c lrandom.c md5.c
    md5lib.c lfs.c singe_utils.cpp sdl3_gfx/SDL3_rotozoom.c
    cjson/strbuf.c cjson/fpconv.c cjson/lua_cjson.c lfszippp.cpp
    lumux.c socket/auxiliar.c socket/buffer.c socket/compat.c
    socket/except.c socket/inet.c socket/io.c socket/luasocket.c
    socket/mime.c socket/options.c socket/select.c socket/tcp.c
    socket/timeout.c socket/udp.c lpeg/lpcap.c lpeg/lpcode.c
    lpeg/lpcset.c lpeg/lpprint.c lpeg/lptree.c lpeg/lpvm.c
)

set( LIB_HEADERS
    lapi.h lcode.h ldo.h lgc.h llimits.h lobject.h lparser.h
    lstring.h ltm.h lua.h lundump.h lzio.h singeproxy.h
    lauxlib.h ldebug.h lfunc.h llex.h lmem.h lopcodes.h luretro.h
    lstate.h ltable.h luaconf.h lualib.h lvm.h singe_interface.h
    lfs.h md5.h rs232.h sdl3_gfx/SDL3_rotozoom.h cjson/strbuf.h
    cjson/fpconv.h lfszippp.h socket/auxiliar.h socket/buffer.h
    socket/compat.h socket/except.h socket/inet.h socket/io.h
    socket/luasocket.h socket/mime.h socket/options.h socket/tcp.h
    socket/select.h  socket/timeout.h socket/udp.h lpeg/lpcap.h
    lpeg/lpcode.h lpeg/lpcset.h lpeg/lpprint.h lpeg/lptree.h
    lpeg/lpvm.h
)

if( WIN32 )
    list( APPEND LIB_SOURCES rs232_windows.c socket/wsocket.c )
    list( APPEND LIB_HEADERS rs232_windows.h socket/wsocket.h )
    add_definitions( -DRS232_EXPORT )
else( WIN32 )
    list( APPEND LIB_SOURCES rs232_posix.c socket/serial.c socket/usocket.c
           socket/unix.c socket/unixdgram.c socket/unixstream.c )
    list( APPEND LIB_HEADERS rs232_posix.h socket/usocket.h socket/unix.h
           socket/unixdgram.h socket/unixstream.h )
endif( WIN32 )

if( ABSTRACT_SINGE )
    set_source_files_properties( luretro.c PROPERTIES COMPILE_FLAGS -DABSTRACT_SINGE )
endif( ABSTRACT_SINGE )

set_source_files_properties( random.c rs232_windows.c PROPERTIES COMPILE_FLAGS -Wno-unused-function )

if( CMAKE_SYSTEM_PROCESSOR MATCHES "arm*|aarch64" )
    set_source_files_properties( singeproxy.cpp PROPERTIES COMPILE_FLAGS -Wno-psabi )
endif()

add_library( singeproxy ${LIB_SOURCES} ${LIB_HEADERS} )
target_link_libraries( singeproxy PRIVATE plog io scoreboard sdl3_deps )

if( ANDROID )
    target_compile_options( singeproxy PRIVATE -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0 )
endif()

if(WIN32)
    target_link_libraries( singeproxy PRIVATE ws2_32 sdl3_deps )
endif()
