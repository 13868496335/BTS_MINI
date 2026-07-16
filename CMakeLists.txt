cmake_minimum_required(VERSION 3.21)

project(IndustrialTestTool VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 REQUIRED COMPONENTS
    Widgets
    Quick
    Qml
    Sql
    Network
    Charts
    LinguistTools
)

qt_standard_project_setup()

set(PROJECT_SOURCES
    src/main.cpp
    src/acquisition/AcquisitionService.cpp
    src/acquisition/AcquisitionService.h
    src/auth/AuthController.cpp
    src/auth/AuthController.h
    src/auth/UserRepository.cpp
    src/auth/UserRepository.h
    src/common/AppPaths.cpp
    src/common/AppPaths.h
    src/common/Logger.cpp
    src/common/Logger.h
    src/common/PasswordUtil.cpp
    src/common/PasswordUtil.h
    src/config/AppConfig.cpp
    src/config/AppConfig.h
    src/config/SystemConfig.cpp
    src/config/SystemConfig.h
    src/domain/Models.h
    src/network/DeviceClient.cpp
    src/network/DeviceClient.h
    src/network/Protocol.cpp
    src/network/Protocol.h
    src/network/VirtualDeviceServer.cpp
    src/network/VirtualDeviceServer.h
    src/storage/DatabaseManager.cpp
    src/storage/DatabaseManager.h
    src/ui/ChannelCard.cpp
    src/ui/ChannelCard.h
    src/ui/ChannelDataWindow.cpp
    src/ui/ChannelDataWindow.h
    src/ui/ChannelInfoDialog.cpp
    src/ui/ChannelInfoDialog.h
    src/ui/LogDialog.cpp
    src/ui/LogDialog.h
    src/ui/MainWindow.cpp
    src/ui/MainWindow.h
)

qt_add_executable(IndustrialTestTool
    MANUAL_FINALIZATION
    ${PROJECT_SOURCES}
)

qt_add_resources(IndustrialTestTool "qml_resources"
    PREFIX "/"
    FILES
        qml/LoginPage.qml
)

qt_add_translations(IndustrialTestTool
    TS_FILES
        i18n/IndustrialTestTool_zh_CN.ts
)

target_include_directories(IndustrialTestTool PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(IndustrialTestTool PRIVATE
    Qt6::Widgets
    Qt6::Quick
    Qt6::Qml
    Qt6::Sql
    Qt6::Network
    Qt6::Charts
)

set_target_properties(IndustrialTestTool PROPERTIES
    WIN32_EXECUTABLE TRUE
)

if(WIN32)
    get_target_property(QT_CORE_LOCATION Qt6::Core IMPORTED_LOCATION_RELEASE)
    if(NOT QT_CORE_LOCATION)
        get_target_property(QT_CORE_LOCATION Qt6::Core IMPORTED_LOCATION)
    endif()
    get_filename_component(QT_BIN_DIR "${QT_CORE_LOCATION}" DIRECTORY)
    get_filename_component(QT_INSTALL_DIR "${QT_BIN_DIR}" DIRECTORY)
    set(WINDEPLOYQT_EXECUTABLE "${QT_BIN_DIR}/windeployqt.exe")
    set(QSQLMYSQL_PLUGIN "${QT_INSTALL_DIR}/plugins/sqldrivers/qsqlmysql.dll")
    set(MYSQL_CLIENT_DLL "D:/SOFTWARE/OFFICE/mysql-5.7.10-winx64/lib/libmysql.dll")

    if(EXISTS "${WINDEPLOYQT_EXECUTABLE}")
        add_custom_command(TARGET IndustrialTestTool POST_BUILD
            COMMAND "${WINDEPLOYQT_EXECUTABLE}"
                    --compiler-runtime
                    --qmldir "${CMAKE_CURRENT_SOURCE_DIR}/qml"
                    "$<TARGET_FILE:IndustrialTestTool>"
            COMMENT "Deploying Qt runtime, plugins and QML modules"
        )
    endif()

    if(EXISTS "${QSQLMYSQL_PLUGIN}")
        add_custom_command(TARGET IndustrialTestTool POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:IndustrialTestTool>/sqldrivers"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${QSQLMYSQL_PLUGIN}"
                    "$<TARGET_FILE_DIR:IndustrialTestTool>/sqldrivers/qsqlmysql.dll"
            COMMENT "Deploying QMYSQL driver"
        )
    endif()

    if(EXISTS "${MYSQL_CLIENT_DLL}")
        add_custom_command(TARGET IndustrialTestTool POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${MYSQL_CLIENT_DLL}"
                    "$<TARGET_FILE_DIR:IndustrialTestTool>/libmysql.dll"
            COMMENT "Deploying MySQL 5.7 client library"
        )
    endif()
endif()

qt_finalize_executable(IndustrialTestTool)
