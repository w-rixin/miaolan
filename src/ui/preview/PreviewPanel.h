#pragma once

#include "domain/PreviewData.h"

#include <QPixmap>
#include <QWidget>

class QLabel;
class QPlainTextEdit;
class QStackedWidget;
class QTreeWidget;

namespace miaolan {
namespace ui {

// 预览面板：按 PreviewData 类型切换显示图片/文本/压缩包清单/提示信息。
class PreviewPanel : public QWidget
{
    Q_OBJECT

public:
    explicit PreviewPanel(QWidget *parent = nullptr);

    void setPreview(const domain::PreviewData &preview);
    void clear();

protected:
    void resizeEvent(QResizeEvent *event) override;

private:
    void updateImagePixmap();

    QLabel *m_titleLabel = nullptr;
    QLabel *m_footerLabel = nullptr;
    QLabel *m_messageLabel = nullptr;
    QLabel *m_imageLabel = nullptr;
    QPlainTextEdit *m_textEdit = nullptr;
    QTreeWidget *m_filesTree = nullptr;
    QStackedWidget *m_stack = nullptr;
    QPixmap m_sourcePixmap;
};

} // namespace ui
} // namespace miaolan
