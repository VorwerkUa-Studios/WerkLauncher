if(NOT WIN32)
    return()
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 Widgets)

qt_add_resources(INSTALLER_QRC installer.qrc)

add_executable(WerkSetup WIN32
    main.cpp
    InstallerController.h
    InstallerController.cpp
    installer.rc
    installer.manifest
    ${INSTALLER_QRC}
)

set_target_properties(WerkSetup PROPERTIES
    AUTOMOC ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/installer_bin"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}/installer_bin"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/installer_bin"
)

target_compile_definitions(WerkSetup PRIVATE
    WERK_INSTALLER_VERSION="${Launcher_RELEASE_VERSION_NAME}"
    WERK_VERSION_MAJOR=${Launcher_VERSION_MAJOR}
    WERK_VERSION_MINOR=${Launcher_VERSION_MINOR}
    WERK_VERSION_HOTFIX=${Launcher_VERSION_HOTFIX}
)

target_link_libraries(WerkSetup PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Widgets
    Launcher_quazip
    ole32
    shell32
    uuid
    advapi32
)

add_executable(WerkSFX WIN32
    sfx_main.cpp
    installer.rc
    installer.manifest
)

set_target_properties(WerkSFX PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/installer_bin"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}/installer_bin"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/installer_bin"
)

target_compile_definitions(WerkSFX PRIVATE
    WERK_SFX_TARGET=1
    WERK_VERSION_MAJOR=${Launcher_VERSION_MAJOR}
    WERK_VERSION_MINOR=${Launcher_VERSION_MINOR}
    WERK_VERSION_HOTFIX=${Launcher_VERSION_HOTFIX}
)

if(MSVC)
    set_property(TARGET WerkSFX PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

target_link_libraries(WerkSFX PRIVATE
    kernel32
    user32
    shell32
)
