#pragma once

#include "domain/PreviewData.h"

#include <QPixmap>
#include <QWidget>

class QLabel;
class QPlainTextEdit;
class QPushButton;
class QScrollArea;
class QStackedWidget;
class QResizeEvent;
class QTreeWidget;
class QWheelEvent;

namespace miaolan {
namespace ui {

// 预览面板：按 PreviewData 类型切换显示图片/文本/压缩包清单/提示信息。
// 多页图片（如 PDF）支持翻页与缩放。
class PreviewPanel : public QWidget
{
    Q_OBJECT

public:
    explicit PreviewPanel(QWidget *parent = nullptr);

    void setPreview(const domain::PreviewData &preview);
    void clear();

protected:
    void resizeEvent(QResizeEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;

private slots:
    void prevPage();
    void nextPage();
    void zoomIn();
    void zoomOut();
    void zoomFit();

private:
    void updateImagePixmap();
    void updatePageControls();

    QLabel *m_titleLabel = nullptr;
    QLabel *m_footerLabel = nullptr;
    QLabel *m_messageLabel = nullptr;
    QLabel *m_imageLabel = nullptr;
    QPlainTextEdit *m_textEdit = nullptr;
    QTreeWidget *m_filesTree = nullptr;
    QStackedWidget *m_stack = nullptr;
    QScrollArea *m_imageScroll = nullptr;
    QWidget *m_imagePage = nullptr;
    QWidget *m_imageControls = nullptr;
    QPushButton *m_prevButton = nullptr;
    QPushButton *m_nextButton = nullptr;
    QLabel *m_pageLabel = nullptr;
    QPushButton *m_zoomInButton = nullptr;
    QPushButton *m_zoomOutButton = nullptr;
    QPushButton *m_zoomFitButton = nullptr;
    QPixmap m_sourcePixmap;
    domain::PreviewData m_preview;
    int m_pageIndex = 0;
    double m_zoom = 1.0;
};

} // namespace ui
} // namespace miaolan
