add_executable(basic_demo WIN32 main.cpp)

target_link_libraries(basic_demo
    PRIVATE
        wxJDE::wxJsonDataEntry
)

if(BUILD_SHARED_LIBS)
    add_custom_command(TARGET basic_demo POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:wxJsonDataEntry>
            $<TARGET_FILE_DIR:basic_demo>
    )
endif()

if(MSVC)
    target_compile_options(basic_demo PRIVATE /W4 /utf-8)
else()
    target_compile_options(basic_demo PRIVATE -Wall -Wextra -Wpedantic)
endif()
