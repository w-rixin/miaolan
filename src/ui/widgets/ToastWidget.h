#pragma once

#include <QWidget>

class QGraphicsOpacityEffect;
class QTimer;

namespace miaolan {
namespace ui {

// 底部居中的轻量提示条：圆角深色底白字，显示约 2.6 秒后淡出，鼠标事件穿透。
class ToastWidget : public QWidget
{
    Q_OBJECT

public:
    explicit ToastWidget(QWidget *parent = nullptr);

    void showMessage(const QString &text);
    void reposition();

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void fadeOut();

    QString m_text;
    QTimer *m_hideTimer = nullptr;
    QGraphicsOpacityEffect *m_opacity = nullptr;
};

} // namespace ui
} // namespace miaolan
