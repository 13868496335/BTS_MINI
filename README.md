# IndustrialTestTool

Qt 6 Widgets 工业电芯测试上位机学习项目。登录页使用 QML，主业务界面使用 QWidget，数据库使用 QMYSQL 直连 MySQL 5.7。

## 当前能力

- QML 登录/注册，账号存储在 MySQL `bts-struct.user`
- 首页顶部导航、左侧服务器/设备树、右侧电芯通道矩阵
- 支持新建服务器、新建设备，并按设备拓扑生成单元和通道
- 虚拟 TCP 服务端按单元推送采集数据
- 通道数据入队、线程池处理、写入 `bts-data`
- 通道右键菜单：综合信息、测试控制、通道数据、条码录入
- 项目根目录或 Release 运行目录生成滚动日志 `log/app.log`

## 数据库

程序启动会自动创建：

- `bts-struct`：用户、服务器、设备、单元、通道、测试记录、设备日志、系统配置
- `bts-data`：通道条码数据表

配置文件优先级：

1. Release exe 同级：`config/cfg.json`
2. 开发项目根目录：`config/cfg.json`

## Qt Creator 提示

`QML debugging is enabled. Only use this in a safe environment.`

这是 Qt Creator Debug 运行 QML 时的提示，不是代码错误。Release 运行或关闭 QML Debug 后会消失。

`libpng warning: iCCP`

通常来自图片 ICC 配置，不影响业务运行。后续如果加入图片资源，重新保存图片去掉错误 ICC 即可。

SQL 跨线程和 `removeDatabase` 警告应通过线程独立连接和正确释放连接规避。

## 构建

使用 Qt Creator 19 打开项目根目录的 `CMakeLists.txt`，选择 Qt 6.11.0 MinGW 64-bit Kit，执行 Run CMake 后构建。

## Release 打包

Qt 工业项目发布 exe 时必须部署 Qt 运行库、插件、QML 模块、SQL 驱动和编译器运行库。开发阶段可在 Release exe 所在目录执行：

```bat
windeployqt --compiler-runtime IndustrialTestTool.exe
```

本项目还需要确认以下文件存在：

```text
sqldrivers/qsqlmysql.dll
libmysql.dll
config/cfg.json
```

真实工业项目通常会把 `windeployqt`、复制 `qsqlmysql.dll`、复制 `libmysql.dll`、生成安装包这些步骤写进打包脚本或 CI，而不是让最终用户手动执行。



下面是当前项目从“登录界面开始”的代码调用链，按你说的 A 调 B、B 调 C 来看。
启动入口
text



main.cpp
  -> 创建 QApplication
  -> Logger::install()
  -> SystemConfigManager::load()
  -> DatabaseManager::open()
  -> UserRepository::initialize()
  -> AuthController authController(userRepository)
  -> QQmlApplicationEngine 加载 qrc:/qml/LoginPage.qml

对应文件：
main.cpp
SystemConfig.cpp
DatabaseManager.cpp
UserRepository.cpp
AuthController.cpp
LoginPage.qml
登录调用链
text



LoginPage.qml 登录按钮
  -> authController.login(username, password)
      对应 AuthController::login()

AuthController::login()
  -> UserRepository::validateUser(username, password)

UserRepository::validateUser()
  -> DatabaseManager::structDatabase()
  -> QSqlQuery 查询 bts-struct.user
  -> PasswordUtil::hashPassword(password)
  -> 比对 password_hash

校验成功
  -> AuthController 发射 loginSucceeded(username)

main.cpp 监听 loginSucceeded
  -> new MainWindow(database)
  -> mainWindow->show()
  -> 关闭 QML 登录窗口

核心代码关系：
text



LoginPage.qml
  Button.onClicked:
    authController.login(usernameField.text, passwordField.text)

AuthController.cpp
  login():
    m_userRepository.validateUser(...)
    emit loginSucceeded(...)

UserRepository.cpp
  validateUser():
    SELECT password_hash FROM user WHERE username=:username

main.cpp
  connect(authController.loginSucceeded):
    mainWindow = new MainWindow(database)
    mainWindow->show()
    QML rootObject.close()

注册调用链
text



LoginPage.qml 注册按钮
  -> authController.registerUser(username, password)

AuthController::registerUser()
  -> UserRepository::createUser(username, password)

UserRepository::createUser()
  -> PasswordUtil::hashPassword(password)
  -> INSERT INTO bts-struct.user(username, password_hash, created_at)

注册成功
  -> AuthController 发射 registerSucceeded(username)
  -> LoginPage.qml Connections 接收 onRegisterSucceeded
  -> 页面提示注册成功

进入主界面后的调用链
text



MainWindow 构造函数
  -> setupUi()
      创建顶部导航栏
      创建 QStackedWidget
      加载首页 createHomePage()
      加载虚拟调试页 createDebugPage()
      加载其他占位页面

  -> loadDeviceTree()
      DatabaseManager::loadServers()
      DatabaseManager::loadDevicesByServer()
      DatabaseManager::loadUnits()
      初始化左侧服务器/设备/单元树

  -> m_acquisition->start()
      启动采集处理线程

  -> 绑定 TCP 客户端、采集服务、虚拟服务端、TPS 定时器信号

主界面文件：
MainWindow.cpp
MainWindow.h
主界面页面 B 是谁？
登录成功后进入的是：
text



MainWindow

它是 QWidget 主窗口，不是 QML 页面。
text



登录页 A：LoginPage.qml
成功后页面 B：MainWindow(QWidget)
默认展示：MainWindow::createHomePage()

首页里的设备/通道链路
text



MainWindow::loadDeviceTree()
  -> DatabaseManager::loadServers()
  -> DatabaseManager::loadDevicesByServer(server.id)
  -> DatabaseManager::loadUnits(device.deviceId)
  -> 生成左侧设备树

点击设备树中的设备
  -> MainWindow::loadChannelPanel(device)
  -> DatabaseManager::loadChannels(device.deviceId)
  -> 创建多个 ChannelCard

相关文件：
ChannelCard.cpp
DatabaseManager.cpp
一句话版
text



main.cpp
  启动程序、初始化数据库、创建 AuthController、加载 LoginPage.qml

LoginPage.qml
  调 authController.login/registerUser

AuthController.cpp
  调 UserRepository 做登录/注册业务判断

UserRepository.cpp
  调 DatabaseManager::structDatabase() 操作 MySQL user 表

登录成功后
  AuthController::loginSucceeded 信号
  -> main.cpp 里 new MainWindow(database)
  -> MainWindow::setupUi()
  -> MainWindow::loadDeviceTree()
  -> 展示 QWidget 主界面

# BTS_MINI
