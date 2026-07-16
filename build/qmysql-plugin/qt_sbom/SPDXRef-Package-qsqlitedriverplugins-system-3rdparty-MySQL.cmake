
        list(APPEND QT_SBOM_PACKAGES "SPDXRef-Package-qsqlitedriverplugins-system-3rdparty-MySQL")
        set("QT_SBOM_PACKAGE_HAS_FILES_SPDXRef-Package-qsqlitedriverplugins-system-3rdparty-MySQL" false)

        file(APPEND "D:/QT/project01/build/qmysql-plugin/qt_sbom/staging-qsqlitedriverplugins.spdx.in"
"
PackageName: MySQL
SPDXID: SPDXRef-Package-qsqlitedriverplugins-system-3rdparty-MySQL
PackageDownloadLocation: https://www.mysql.com
PackageVersion: unknown
PackageSupplier: Person: Anonymous
PackageLicenseConcluded: NOASSERTION
PackageLicenseDeclared: NOASSERTION
PackageCopyrightText: NOASSERTION
PrimaryPackagePurpose: LIBRARY
PackageComment: <text>
CMake target name: MySQL::MySQL
</text>\${QT_SBOM_VERIFICATION_CODE_SPDXRef-Package-qsqlitedriverplugins-system-3rdparty-MySQL}
FilesAnalyzed: \${QT_SBOM_PACKAGE_HAS_FILES_SPDXRef-Package-qsqlitedriverplugins-system-3rdparty-MySQL}
Relationship: SPDXRef-Package-qsqlitedriverplugins CONTAINS SPDXRef-Package-qsqlitedriverplugins-system-3rdparty-MySQL
"
        )
