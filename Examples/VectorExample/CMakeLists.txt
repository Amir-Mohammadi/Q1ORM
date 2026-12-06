cmake_minimum_required(VERSION 3.14)
project(VectorExample LANGUAGES CXX)

if(NOT TARGET Q1ORM::Q1ORM)
    add_subdirectory(../../src ${CMAKE_CURRENT_BINARY_DIR}/q1orm)
endif()

add_executable(VectorExample main.cpp)
target_link_libraries(VectorExample PRIVATE Q1ORM::Q1ORM)
set_target_properties(VectorExample PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

if(UNIX AND NOT APPLE AND TARGET AppExample)
    # Use the same Qt runtime and SQL plugins as the other app in bin/.
    get_target_property(app_install_rpath AppExample INSTALL_RPATH)
    if(app_install_rpath)
        set_target_properties(VectorExample PROPERTIES
            BUILD_WITH_INSTALL_RPATH TRUE
            INSTALL_RPATH_USE_LINK_PATH TRUE
            INSTALL_RPATH "${app_install_rpath}"
        )
    endif()
endif()

if(WIN32)
    add_custom_command(TARGET VectorExample POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "$<TARGET_FILE:Src>" "$<TARGET_FILE_DIR:VectorExample>"
    )
endif()
