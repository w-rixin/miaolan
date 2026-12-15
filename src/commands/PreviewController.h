#pragma once

#include "domain/PreviewData.h"

#include <QObject>
#include <QString>

namespace miaolan {
namespace services {
class PreviewService;
}

namespace commands {

// 预览控制器：为单个面板维护当前预览请求序号，只转发最新一次结果（防串台/闪烁）。
class PreviewController : public QObject
{
    Q_OBJECT

public:
    explicit PreviewController(services::PreviewService *service, QObject *parent = nullptr);

    void requestPreview(const QString &path);
    void clear();
    QString currentPath() const { return m_currentPath; }
    quint64 currentSequence() const { return m_sequence; }

signals:
    void previewUpdated(quint64 sequence, const miaolan::domain::PreviewData &data);

private slots:
    void onPreviewReady(quint64 requestId, const miaolan::domain::PreviewData &data);

private:
    services::PreviewService *m_service = nullptr;
    quint64 m_sequence = 0;
    QString m_currentPath;
};

} // namespace commands
} // namespace miaolan
