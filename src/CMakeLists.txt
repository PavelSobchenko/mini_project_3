file(GLOB_RECURSE app_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.c")

set(app_include_dirs "." "config" "app")
file(GLOB sub_dirs LIST_DIRECTORIES true
    "${CMAKE_CURRENT_SOURCE_DIR}/drivers/*"
    "${CMAKE_CURRENT_SOURCE_DIR}/app/*")
foreach(dir ${sub_dirs})
    if(IS_DIRECTORY "${dir}")
        list(APPEND app_include_dirs "${dir}")
    endif()
endforeach()

idf_component_register(SRCS ${app_sources} INCLUDE_DIRS ${app_include_dirs})