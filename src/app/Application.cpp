#include "app/Application.h"

#include "infra/Logger.h"
#include "ui/mainwindow/MainWindow.h"

#include <QCommandLineParser>
#include <QDebug>
#include <QDir>

namespace miaolan {

Application::Application(int &argc, char **argv)
    : QApplication(argc, argv)
{
    setApplicationDisplayName(QStringLiteral("秒览"));
    setQuitOnLastWindowClosed(true);
}

int Application::run()
{
    logging::install();

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("秒览 - 银河麒麟双栏文件管理器"));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument(QStringLiteral("paths"),
                                 QStringLiteral("启动时打开的路径（可选）"),
                                 QStringLiteral("[paths...]"));
    parser.process(*this);

    const QStringList paths = parser.positionalArguments();

    m_singleInstance = std::make_unique<platform::SingleInstance>();
    QString listenError;
    if (!m_singleInstance->tryListen(&listenError)) {
        return forwardToPrimary(paths);
    }
    connect(m_singleInstance.get(), &platform::SingleInstance::argumentsReceived, this,
            [this](const QStringList &args) {
                if (m_window) {
                    m_window->openLocations(args);
                    m_window->showNormal();
                    m_window->raise();
                    m_window->activateWindow();
                }
            });

    m_settings = std::make_unique<services::SettingsStore>();
    QString settingsError;
    if (!m_settings->open(&settingsError)) {
        qWarning().noquote() << QStringLiteral("配置初始化失败：%1").arg(settingsError);
    }

    m_window = new ui::MainWindow();
    m_window->restoreWindowState(m_settings->windowGeometry());
    connect(m_window, &ui::MainWindow::windowStateChanged, this, [this](const QByteArray &geometry) {
        m_settings->setWindowGeometry(geometry);
        QString saveError;
        if (!m_settings->save(&saveError)) {
            qWarning().noquote() << QStringLiteral("保存窗口状态失败：%1").arg(saveError);
        }
    });

    if (paths.isEmpty()) {
        m_window->openLocations(QStringList{QDir::homePath()});
    } else {
        m_window->openLocations(paths);
    }

    m_window->show();
    const int exitCode = exec();
    delete m_window;
    m_window = nullptr;
    return exitCode;
}

int Application::forwardToPrimary(const QStringList &paths)
{
    QString error;
    if (!m_singleInstance->notifyPrimary(paths, &error)) {
        qWarning().noquote() << QStringLiteral("无法连接到已运行的实例：%1").arg(error);
        return 1;
    }
    return 0;
}

} // namespace miaolan
