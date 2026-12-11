add_library(win32ktestmp MODULE testmp.c)
set_module_type(win32ktestmp kernelmodedriver)
add_importlibs(win32ktestmp videoprt ntoskrnl)

set(package_dir "${CMAKE_CURRENT_BINARY_DIR}/package")
add_custom_target(win32ktestmp_package ALL
    COMMAND ${CMAKE_COMMAND} -E make_directory "${package_dir}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/win32ktestmp.inf" "${package_dir}/win32ktestmp.inf"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "$<TARGET_FILE:win32ktestmp>" "${package_dir}/win32ktestmp.sys"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "$<TARGET_FILE:win32ktestdd>" "${package_dir}/win32ktestdd.dll"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "$<TARGET_FILE:win32ktest>" "${package_dir}/win32ktest.exe"
    DEPENDS win32ktestmp win32ktestdd win32ktest
    VERBATIM)

add_rostests_file(TARGET win32ktestmp)
add_rostests_file(TARGET win32ktestdd)
add_rostests_file(FILE "${CMAKE_CURRENT_SOURCE_DIR}/win32ktestmp.inf")