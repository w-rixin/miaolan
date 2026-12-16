#pragma once

#include <QObject>
#include <QString>

#include <atomic>
#include <memory>

namespace miaolan {
namespace services {

// 后台递归统计目录大小：线程池遍历，完成后回到主线程发 sizeReady。
// 调用方以 requestId / path 判断结果是否仍对应当前目录。
class DirectorySizeCounter : public QObject
{
    Q_OBJECT

public:
    explicit DirectorySizeCounter(QObject *parent = nullptr);
    ~DirectorySizeCounter() override;

    // 发起一次统计，返回请求号；结果通过 sizeReady 返回。
    quint64 requestSize(const QString &path);

signals:
    void sizeReady(quint64 requestId, const QString &path, qint64 bytes);

private:
    std::shared_ptr<std::atomic_bool> m_alive;
    quint64 m_nextId = 0;
};

} // namespace services
} // namespace miaolan
