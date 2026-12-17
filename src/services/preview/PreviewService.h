#pragma once

#include "domain/PreviewData.h"

#include <QObject>
#include <atomic>
#include <memory>

class QThreadPool;

namespace miaolan {
namespace services {

// 预览服务：按扩展名/MIME 选择 Provider（图片、文本、PDF、Office 文本、压缩包清单），
// 单工作线程异步生成，结果经 QueuedConnection 回到服务线程发出；调用方用 requestId 丢弃过期结果。
class PreviewService : public QObject
{
    Q_OBJECT

public:
    explicit PreviewService(QObject *parent = nullptr);
    ~PreviewService() override;

    // 同步构建预览（工作线程调用，也可供测试直接使用）。
    static domain::PreviewData buildPreview(const QString &path);

    void requestPreview(quint64 requestId, const QString &path);
    // 追加渲染 PDF 的后续页区间（预览面板按需加载更多页）。
    void requestPreviewRange(quint64 requestId, const QString &path, int firstPage, int lastPage);

signals:
    void previewReady(quint64 requestId, const miaolan::domain::PreviewData &data);

private:
    QThreadPool *m_pool = nullptr;
    std::shared_ptr<std::atomic_bool> m_alive;
};

} // namespace services
} // namespace miaolan
