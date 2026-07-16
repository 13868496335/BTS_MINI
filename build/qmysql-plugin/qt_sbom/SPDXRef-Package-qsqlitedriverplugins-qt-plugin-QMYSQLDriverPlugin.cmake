
        list(APPEND QT_SBOM_PACKAGES "SPDXRef-Package-qsqlitedriverplugins-qt-plugin-QMYSQLDriverPlugin")
        set("QT_SBOM_PACKAGE_HAS_FILES_SPDXRef-Package-qsqlitedriverplugins-qt-plugin-QMYSQLDriverPlugin" false)

        file(APPEND "D:/QT/project01/build/qmysql-plugin/qt_sbom/staging-qsqlitedriverplugins.spdx.in"
"
PackageName: QMYSQLDriverPlugin
SPDXID: SPDXRef-Package-qsqlitedriverplugins-qt-plugin-QMYSQLDriverPlugin
PackageDownloadLocation: git://code.qt.io/qt/qsqlitedriverplugins.git
PackageVersion: 6.11.0
PackageSupplier: Organization: TheQtCompany
PackageLicenseConcluded: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only
PackageLicenseDeclared: LicenseRef-Qt-Commercial OR LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only
ExternalRef: PACKAGE-MANAGER purl pkg:github/qt/qsqlitedriverplugins?library_name=QMYSQLDriverPlugin#mysql
ExternalRef: PACKAGE-MANAGER purl pkg:generic/TheQtCompany/qsqlitedriverplugins-QMYSQLDriverPlugin?vcs_url=https://code.qt.io/qt/qsqlitedriverplugins.git&library_name=QMYSQLDriverPlugin#mysql
PackageCopyrightText: <text>Copyright (C) The Qt Company Ltd. and other contributors.</text>
PrimaryPackagePurpose: LIBRARY
PackageComment: <text>
CMake target name: QMYSQLDriverPlugin
</text>
ExternalRef: SECURITY cpe23Type cpe:2.3:a:qt:qt:6.11.0:*:*:*:*:*:*:*
ExternalRef: SECURITY cpe23Type cpe:2.3:a:qt:qsqlitedriverplugins:6.11.0:*:*:*:*:*:*:*\${QT_SBOM_VERIFICATION_CODE_SPDXRef-Package-qsqlitedriverplugins-qt-plugin-QMYSQLDriverPlugin}
FilesAnalyzed: \${QT_SBOM_PACKAGE_HAS_FILES_SPDXRef-Package-qsqlitedriverplugins-qt-plugin-QMYSQLDriverPlugin}
Relationship: SPDXRef-Package-qsqlitedriverplugins-qt-plugin-QMYSQLDriverPlugin DEPENDS_ON DocumentRef-qtbase:SPDXRef-Package-qtbase-qt-module-Core
Relationship: SPDXRef-Package-qsqlitedriverplugins-qt-plugin-QMYSQLDriverPlugin DEPENDS_ON DocumentRef-qtbase:SPDXRef-Package-qtbase-qt-module-Sql
Relationship: SPDXRef-Package-qsqlitedriverplugins-qt-plugin-QMYSQLDriverPlugin DEPENDS_ON DocumentRef-qtbase:SPDXRef-Package-qtbase-qt-module-PlatformPluginInternal
Relationship: SPDXRef-Package-qsqlitedriverplugins-qt-plugin-QMYSQLDriverPlugin DEPENDS_ON SPDXRef-Package-qsqlitedriverplugins-system-3rdparty-MySQL
Relationship: SPDXRef-Package-qsqlitedriverplugins CONTAINS SPDXRef-Package-qsqlitedriverplugins-qt-plugin-QMYSQLDriverPlugin
"
        )
