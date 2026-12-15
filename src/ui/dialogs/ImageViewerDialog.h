#pragma once

#include <QDialog>
#include <QImage>
#include <QStringList>

class QLabel;
class QScrollArea;

namespace miaolan {
namespace ui {

// 图片查看器：上一张/下一张、放大/缩小、旋转、适应窗口；支持方向键与 +/-/R 快捷键。
class ImageViewerDialog : public QDialog
{
    Q_OBJECT

public:
    ImageViewerDialog(const QStringList &imagePaths, int startIndex, QWidget *parent = nullptr);

private:
    void showCurrent();
    void applyZoom();
    void zoomBy(double factor);
    void rotateBy(int degrees);
    void step(int delta);

    QStringList m_paths;
    int m_index = 0;
    double m_zoom = 1.0;
    int m_rotation = 0;
    bool m_hasImage = false;
    QImage m_original;
    QLabel *m_imageLabel = nullptr;
    QLabel *m_statusLabel = nullptr;
    QScrollArea *m_scroll = nullptr;
};

} // namespace ui
} // namespace miaolan
