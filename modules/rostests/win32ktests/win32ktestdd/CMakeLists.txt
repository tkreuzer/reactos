spec2def(win32ktestdd.dll win32ktestdd.spec)
add_library(win32ktestdd MODULE enable.c ${CMAKE_CURRENT_BINARY_DIR}/win32ktestdd.def)

set_module_type(win32ktestdd kerneldll ENTRYPOINT DrvEnableDriver 12)
target_link_libraries(win32ktestdd libcntpr)
add_importlibs(win32ktestdd win32k)
add_dependencies(win32ktestdd psdk)
