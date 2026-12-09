add_executable(gbemu main.cpp)
target_link_libraries(gbemu PRIVATE GBCore)

set_target_properties(gbemu PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")

# Copy SDL3.dll and SDL3_ttf.dll next to gbemu.exe
if(WIN32)
    add_custom_command(TARGET gbemu POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_RUNTIME_DLLS:gbemu> $<TARGET_FILE_DIR:gbemu>
        COMMAND_EXPAND_LISTS)
endif()