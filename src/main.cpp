#include <QApplication>
#include <QMessageBox>
#include <QMetaType>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QTranslator>
#include <QUrl>

#include "auth/AuthController.h"
#include "auth/UserRepository.h"
#include "common/Logger.h"
#include "config/SystemConfig.h"
#include "domain/Models.h"
#include "storage/DatabaseManager.h"
#include "ui/MainWindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("IndustrialQtLearning"));//根据组织名和应用名自动生成配置文件的存储位置
    QApplication::setApplicationName(QStringLiteral("IndustrialTestTool"));
    Logger::install();//初始化自定义的日志框架，后期要用第三方日志框架： SpeedLog（极速日志）

    //跨线程的信号槽（队列连接）
    //当信号和槽位于不同线程，且连接方式是 Qt::QueuedConnection（或默认自动变成排队连接）时，信号的参数需要被复制、存储到事件队列，然后在接收线程中恢复
    //相当于你手动给 Qt 注册了一个“类型档案卡”，让 Qt 的元对象系统在运行时能够克隆和销毁这个类型的对象
    //C++ 编译后，类型信息几乎被完全丢弃了（为了极致性能和可控内存）;不像java有虚拟机（JVM）和运行时反射,JVM 运行时通过 Class.forName()或instanceof知道一个对象的类型，并能动态创建、序列化、跨线程传递
    qRegisterMetaType<ChannelSample>("ChannelSample");
    qRegisterMetaType<SampleBatch>("SampleBatch");

    //QLocale() 获取当前系统语言（比如 zh_CN、en_US）。
    //自定义国际化文件命名规则，注入到Qt中
    //如果本地不存在和当前系统符合的国际化文件，则translator.load返回false
    QTranslator translator;
    if (translator.load(QLocale(), QStringLiteral("IndustrialTestTool"), QStringLiteral("_"), QStringLiteral(":/i18n"))) {
        app.installTranslator(&translator);
    }

    const SystemConfig config = SystemConfigManager::load();
    DatabaseManager database(config);
    if (!database.open()) {
        //critical:关键、重要的
        QMessageBox::critical(nullptr,
                              QObject::tr("数据库初始化失败"),
                              QObject::tr("%1\n\n请确认 qsqlmysql.dll 已部署，libmysql.dll 可被程序加载，并且 MySQL 5.7 服务可访问。").arg(database.lastError()));
        return -1;
    }

    UserRepository userRepository(database);
    //初始化用户信息，不存在就创建一个
    if (!userRepository.initialize()) {
        QMessageBox::critical(nullptr, QObject::tr("用户表初始化失败"), QObject::tr("无法初始化默认账号 root/root。"));
        return -1;
    }

    AuthController authController(userRepository);
    MainWindow *mainWindow = nullptr;

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("authController"), &authController);
    QObject::connect(&authController, &AuthController::loginSucceeded, &app, [&]() {//和app用同一个线程去执行lambda表达式；app是生存在主线程
        if (!mainWindow) {
            mainWindow = new MainWindow(database);
            mainWindow->setAttribute(Qt::WA_DeleteOnClose);//这个属性让窗口在被关闭（调用 close() 或用户点击关闭按钮）时，自动调用 delete 销毁自身；好处：不需要手动 delete mainWindow，避免内存泄漏。当窗口关闭后，Qt 会保证对象被析构
        }
        mainWindow->show();

        const auto roots = engine.rootObjects();
        for (QObject *rootObject : roots) {
            //使用 QMetaObject::invokeMethod 而非直接调用 rootObject->close()，是因为 close() 可能是 QML 定义的函数或 QWindow 的方法，跨语言接口用 invokeMethod 更安全（可以触发 QML 的 onClosing 等事件）。
            QMetaObject::invokeMethod(rootObject, "close");//这个是准备关闭所有的qml页面吗;
        }
    });

    //加载登录页 QML，如果加载失败（没有根对象），程序退出
    engine.load(QUrl(QStringLiteral("qrc:/qml/LoginPage.qml")));
    if (engine.rootObjects().isEmpty()) {
        return -1;
    }

    return app.exec();
}
