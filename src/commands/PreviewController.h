#pragma once

#include "domain/PreviewData.h"

#include <QObject>
#include <QString>
#include <QStringList>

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
    // 检索页预览：附带匹配词，供文本预览做黄色底纹标识。
    void requestPreview(const QString &path, const QStringList &highlightTerms);
    // 追加渲染指定页区间；结果通过 previewUpdated 发出，appendPages 由数据携带。
    void requestPreviewRange(int firstPage, int lastPage);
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
    QStringList m_highlightTerms;
};

} // namespace commands
} // namespace miaolan
