# IndustrialTestTool Agent Handoff

## Project Snapshot

- Workspace: `D:\QT\project01`
- IDE: Qt Creator 19.0.0 Community
- Kit: Qt 6.11.0 MinGW 64-bit
- Qt path: `D:\SOFTWARE\LIFE\C++\QT\log\6.11.0`
- MinGW/CMake tools: `D:\SOFTWARE\LIFE\C++\QT\log\Tools`
- MySQL 5.7 client path: `D:\SOFTWARE\OFFICE\mysql-5.7.10-winx64`
- MySQL client libs:
  - `D:\SOFTWARE\OFFICE\mysql-5.7.10-winx64\lib\libmysql.dll`
  - `D:\SOFTWARE\OFFICE\mysql-5.7.10-winx64\lib\libmysql.lib`
- Qt QMYSQL plugin has been built and deployed to:
  - `D:\SOFTWARE\LIFE\C++\QT\log\6.11.0\mingw_64\plugins\sqldrivers\qsqlmysql.dll`

## Architecture Intent

This is an industrial Qt upper-computer learning project for battery cell testing.

- Login page is QML only.
- Main business UI is Qt Widgets.
- Database uses `QMYSQL`, not ODBC.
- MySQL databases:
  - `bts-struct`: users, servers, devices, units, channels, test records, logs, system settings.
  - `bts-data`: channel barcode/sample data tables.
- Major modules:
  - `auth`: login/register and password hash.
  - `config`: config file managers.
  - `storage`: MySQL schema, QMYSQL access, sample insert/query, throughput counters.
  - `domain`: `ServerInfo`, `DeviceInfo`, `ChannelInfo`, `ChannelSample`, states, color policy.
  - `network`: TCP client and virtual TCP device server.
  - `acquisition`: queue + thread pool sample processing.
  - `ui`: main window, channel cards, channel info dialog, channel data window, logs.
  - `common`: paths, logging, password helpers.

Keep the code modular. Do not dump new behavior into `MainWindow` unless it is UI orchestration.

## Current Features

- QML login/register, default user `root/root`, users stored in MySQL.
- Main window with top navigation.
- Home page with left server/device tree and right cell channel panel.
- Server/device creation dialogs.
- Device topology supports variable unit count and channels per unit.
- Channel matrix defaults to 10 units x 8 channels when configured that way.
- Channel cards support:
  - no-sample state: only `无料` and `unit-channel`
  - selected border and bottom-right check mark
  - click toggle selection
  - drag rubber-band multi-select
  - right-click context menu
  - double-click channel info dialog
- Virtual debug page has virtual TCP server port, start service, sample interval, and sampling toggle.
- Virtual server now uses `QThreadPool`; each sampling cycle creates one task per unit, and each task generates that unit's channel data.
- Socket writing is intentionally kept on the server object's Qt thread; worker threads only generate `SampleBatch`.
- Acquisition service queues TCP batches and writes samples through database code.
- UI refresh is throttled/coalesced in `MainWindow` to reduce stutter.
- Channel data page uses Qt Charts:
  - X axis is time.
  - Y1 capacity, Y2 voltage, Y3 current, Y4 energy.
  - wheel zoom supported.
  - right-click resets zoom.
  - right side is a tree table: loop -> step summary -> detail rows.

## Release Deployment Rules

Release must be treated as part of correctness. Debug-only success is not enough.

`CMakeLists.txt` includes post-build deployment for Windows:

- Runs:
  - `windeployqt --compiler-runtime --qmldir D:/QT/project01/qml IndustrialTestTool.exe`
- Copies:
  - `sqldrivers/qsqlmysql.dll`
  - `libmysql.dll`

This was added after Release failed with:

```text
QQmlApplicationEngine failed to load component
qrc:/qml/LoginPage.qml: QtQuick / QtQuick.Controls / QtQuick.Layouts module is not installed
```

Do not remove the post-build deployment logic unless replacing it with a proper packaging script.

Expected Release runtime files include:

```text
IndustrialTestTool.exe
Qt6*.dll
qml/QtQuick/...
qml/QtQml/...
platforms/qwindows.dll
sqldrivers/qsqlmysql.dll
libmysql.dll
config/cfg.json
```

## Known Pitfalls Already Hit

- `QCoreApplication::applicationDirPath: Please instantiate the QApplication object first`
  - Fixed by routing path usage through `AppPaths`.
  - Do not call `QCoreApplication::applicationDirPath()` directly in global/static initialization paths.
- Release exit code `-1`
  - Previously caused by missing QML modules in Release directory.
  - Fix is `windeployqt --qmldir`, now automated in CMake.
- QMYSQL not found
  - Make sure `qsqlmysql.dll` is in `sqldrivers/` beside the exe.
  - Make sure `libmysql.dll` is beside the exe or on `PATH`.
- Qt Creator logs may show:
  - `QML debugging is enabled...`: Debug-only warning.
  - Windows `nlansp_c.dll` namespace provider warning: generally harmless.
- Qt Creator run configuration can get confused after deleting `.user`.
  - Reopen `CMakeLists.txt`, select Qt 6.11 MinGW 64-bit Kit, choose `IndustrialTestTool` run configuration.

## Build Commands Used For Verification

Use these from PowerShell/cmd style shells when Qt tools are not on PATH:

```bat
set PATH=D:\SOFTWARE\LIFE\C++\QT\log\Tools\mingw1310_64\bin;D:\SOFTWARE\LIFE\C++\QT\log\6.11.0\mingw_64\bin;%PATH%
D:\SOFTWARE\LIFE\C++\QT\log\Tools\CMake_64\bin\cmake.exe --build D:\QT\project01\build\Desktop_Qt_6_11_0_MinGW_64_bit-Release --target all
```

The extra verification directories used by agents are:

```text
D:\QT\project01\build-codex-verify
D:\QT\project01\build-codex-release
```

They are temporary verification dirs and not the user's Qt Creator build dirs.

## Coding Conventions For Future Agents

- Use `rg` for searching.
- Use `apply_patch` for source edits.
- Keep files UTF-8; avoid introducing mojibake.
- User-facing strings should use `tr()` in C++ and `qsTr()` in QML.
- Do not edit Qt installation directories unless explicitly asked.
- Do not remove user changes or reset the repo.
- If changing threaded code:
  - QWidget updates must stay on the GUI thread.
  - QTcpSocket writes must stay on the socket object's thread.
  - Worker threads may generate data and perform database writes through thread-local DB connections only.
- If changing Release behavior, verify actual Release build, not only Debug.

## Current User Expectations

The user wants a practical industrial upper-computer architecture, not a toy demo.

Important UX expectations:

- Home page should resemble industrial battery tester software:
  - top nav
  - left device tree
  - dense right-side cell matrix
  - bottom logs/throughput/status
- Other nav pages should switch the whole content area, not retain the device tree.
- Channel cards should be dense and operational, with state colors:
  - waiting/rest: light blue
  - CC charge: light green
  - DC discharge: light orange/yellow
- Comprehensive channel info dialog should match the reference layout:
  - top basic info and realtime info
  - bottom left procedure tree
  - bottom right protection parameter table
- Channel data page should support industrial-style curve inspection and tree-table data.

## Next Good Improvements

- Clean remaining mojibake in older files such as database messages, QML login text, and some auth/UI strings.
- Add a proper packaging script, e.g. `scripts/package_release.bat`, instead of relying only on CMake post-build.
- Add a visible diagnostics dialog for missing QMYSQL/QML modules instead of returning `-1` silently.
- Improve database connection pool abstraction; current implementation uses thread-named connections in several places.
- Add channel sample down-sampling for large history curves.
- Add real i18n `.ts` extraction/update workflow; current `.qm` generation reports zero translations.
