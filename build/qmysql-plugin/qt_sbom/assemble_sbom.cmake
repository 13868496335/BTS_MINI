
        # QT_SBOM_BUILD_TIME be set to FALSE at install time, so don't override if it's set.
        # This allows reusing the same cmake file for both build and install.
        if(NOT DEFINED QT_SBOM_BUILD_TIME)
            set(QT_SBOM_BUILD_TIME TRUE)

            # Set CMAKE_INSTALL_PREFIX for build time SBOMs to the build dir,
            # because a repo's SBOM generation might refer to it, and when it is empty,
            # it will try to write into a subdirectory of the root dir, e.g. '/sbom' dir,
            # failing due to lack of permissions.
            if(NOT DEFINED CMAKE_INSTALL_PREFIX OR NOT CMAKE_INSTALL_PREFIX)
                set(QT_SBOM_BUILD_SBOM_INSTALL_PREFIX "D:/QT/project01/build/qmysql-plugin")
                set(CMAKE_INSTALL_PREFIX "${QT_SBOM_BUILD_SBOM_INSTALL_PREFIX}")
            endif()
        endif()
        if(NOT QT_SBOM_OUTPUT_PATH)
            set(QT_SBOM_OUTPUT_DIR "D:/QT/project01/build/qmysql-plugin/qt_sbom/sbom")
            set(QT_SBOM_OUTPUT_PATH "D:/QT/project01/build/qmysql-plugin/qt_sbom/sbom/qsqlitedriverplugins-6.11.0.spdx")
            set(QT_SBOM_OUTPUT_PATH_WITHOUT_EXT "D:/QT/project01/build/qmysql-plugin/qt_sbom/sbom/qsqlitedriverplugins-6.11.0")
            file(MAKE_DIRECTORY "D:/QT/project01/build/qmysql-plugin/qt_sbom/sbom")
        endif()
        
        set(QT_SBOM_PACKAGES "")
        set(QT_SBOM_PACKAGES_WITH_VERIFICATION_CODES "")

        include("D:/QT/project01/build/qmysql-plugin/qt_sbom/append_document_to_staging.cmake")
include("D:/QT/project01/build/qmysql-plugin/qt_sbom/SPDXRef-Package-qsqlitedriverplugins-qt-plugin-QMYSQLDriverPlugin.cmake")
include("D:/QT/project01/build/qmysql-plugin/qt_sbom/SPDXRef-PackagedFile-qt-plugin-QMYSQLDriverPlugin.cmake")
include("D:/QT/project01/build/qmysql-plugin/qt_sbom/SPDXRef-Package-qsqlitedriverplugins-system-3rdparty-MySQL.cmake")
include("D:/QT/project01/build/qmysql-plugin/qt_sbom/SPDXRef-LicenseRef-BSD-3-Clause-with-PCRE2-Binary-Like-Packages-Exception-0.cmake")
include("D:/QT/project01/build/qmysql-plugin/qt_sbom/SPDXRef-LicenseRef-ICC-License-1.cmake")
include("D:/QT/project01/build/qmysql-plugin/qt_sbom/SPDXRef-LicenseRef-Lcs-Telegraphics-2.cmake")
include("D:/QT/project01/build/qmysql-plugin/qt_sbom/SPDXRef-LicenseRef-Qt-Commercial-3.cmake")
include("D:/QT/project01/build/qmysql-plugin/qt_sbom/SPDXRef-LicenseRef-SHA1-Public-Domain-4.cmake")
include("D:/QT/project01/build/qmysql-plugin/qt_sbom/DocumentRef-qtbase.cmake")
        if(QT_SBOM_BUILD_TIME)
            message(STATUS "Finalizing SPDX SBOM generation in build dir: ${QT_SBOM_OUTPUT_PATH}")
            configure_file("D:/QT/project01/build/qmysql-plugin/qt_sbom/staging-qsqlitedriverplugins.spdx.in" "${QT_SBOM_OUTPUT_PATH}")
            
        endif()
