#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

class QLocalServer;

namespace miaolan {
namespace platform {

// 单实例：第一个实例监听本地套接字，后续实例把命令行路径转交给它。
class SingleInstance : public QObject
{
    Q_OBJECT

public:
    explicit SingleInstance(QObject *parent = nullptr);
    ~SingleInstance() override;

    // 尝试成为主实例；已有实例在运行时返回 false。
    bool tryListen(QString *error = nullptr);

    // 副实例：把参数发给主实例。
    bool notifyPrimary(const QStringList &args, QString *error = nullptr);

    static QString serverName();

signals:
    void argumentsReceived(const QStringList &args);

private slots:
    void onNewConnection();

private:
    QLocalServer *m_server = nullptr;
    QString m_name;
};

} // namespace platform
} // namespace miaolan
