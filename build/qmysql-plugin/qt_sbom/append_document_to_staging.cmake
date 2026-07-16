
        cmake_minimum_required(VERSION 3.16)
        message(STATUS "Starting SPDX SBOM generation in build dir: D:/QT/project01/build/qmysql-plugin/qt_sbom/staging-qsqlitedriverplugins.spdx.in")
        
        set(QT_SBOM_EXTERNAL_DOC_REFS "")

        file(READ "D:/QT/project01/build/qmysql-plugin/qt_sbom/SPDXRef-DOCUMENT-qsqlitedriverplugins.spdx.in" content)
        # Override any previous file because we're starting from scratch.
        file(WRITE "D:/QT/project01/build/qmysql-plugin/qt_sbom/staging-qsqlitedriverplugins.spdx.in" "${content}")
