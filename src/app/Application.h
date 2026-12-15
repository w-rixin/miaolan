#pragma once

#include <QApplication>
#include <QStringList>
#include <memory>

#include "platform/linux/SingleInstance.h"
#include "services/settings/SettingsStore.h"

namespace miaolan {
namespace ui {
class MainWindow;
}

// 组合根：参数解析、单实例、服务与主窗口装配。跨层接线只在这里发生。
class Application : public QApplication
{
    Q_OBJECT

public:
    Application(int &argc, char **argv);

    // 运行主循环并返回进程退出码。
    int run();

private:
    int forwardToPrimary(const QStringList &paths);

    std::unique_ptr<services::SettingsStore> m_settings;
    std::unique_ptr<platform::SingleInstance> m_singleInstance;
    ui::MainWindow *m_window = nullptr;
};

} // namespace miaolan
