#include "ui/dialogs/ImageViewerDialog.h"

#include "infra/PathUtils.h"

#include <QHBoxLayout>
#include <QImageReader>
#include <QKeySequence>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QScrollArea>
#include <QShortcut>
#include <QSize>
#include <QTransform>
#include <QVBoxLayout>

namespace miaolan {
namespace ui {

ImageViewerDialog::ImageViewerDialog(const QStringList &imagePaths, int startIndex,
                                     QWidget *parent)
    : QDialog(parent), m_paths(imagePaths)
{
    setWindowTitle(tr("图片查看器"));
    resize(900, 680);

    auto *root = new QVBoxLayout(this);
    auto *toolbar = new QHBoxLayout();
    auto makeButton = [this, toolbar](const QString &text, const QString &tip) {
        auto *button = new QPushButton(text, this);
        button->setToolTip(tip);
        button->setAutoDefault(false);
        toolbar->addWidget(button);
        return button;
    };
    QPushButton *prevButton = makeButton(tr("上一张"), tr("上一张（←）"));
    QPushButton *nextButton = makeButton(tr("下一张"), tr("下一张（→）"));
    QPushButton *zoomInButton = makeButton(tr("放大"), tr("放大（+）"));
    QPushButton *zoomOutButton = makeButton(tr("缩小"), tr("缩小（-）"));
    QPushButton *rotateLeftButton = makeButton(tr("左旋"), tr("逆时针旋转 90°"));
    QPushButton *rotateRightButton = makeButton(tr("右旋"), tr("顺时针旋转 90°（R）"));
    QPushButton *fitButton = makeButton(tr("适应窗口"), tr("重置缩放与旋转"));
    toolbar->addStretch(1);
    root->addLayout(toolbar);

    m_imageLabel = new QLabel(this);
    m_imageLabel->setAlignment(Qt::AlignCenter);
    m_scroll = new QScrollArea(this);
    m_scroll->setWidgetResizable(true);
    m_scroll->setAlignment(Qt::AlignCenter);
    m_scroll->setWidget(m_imageLabel);
    root->addWidget(m_scroll, 1);

    m_statusLabel = new QLabel(this);
    root->addWidget(m_statusLabel);

    connect(prevButton, &QPushButton::clicked, this, [this]() { step(-1); });
    connect(nextButton, &QPushButton::clicked, this, [this]() { step(1); });
    connect(zoomInButton, &QPushButton::clicked, this, [this]() { zoomBy(1.25); });
    connect(zoomOutButton, &QPushButton::clicked, this, [this]() { zoomBy(0.8); });
    connect(rotateLeftButton, &QPushButton::clicked, this, [this]() { rotateBy(-90); });
    connect(rotateRightButton, &QPushButton::clicked, this, [this]() { rotateBy(90); });
    connect(fitButton, &QPushButton::clicked, this, [this]() { showCurrent(); });

    auto *leftKey = new QShortcut(QKeySequence(Qt::Key_Left), this);
    connect(leftKey, &QShortcut::activated, this, [this]() { step(-1); });
    auto *rightKey = new QShortcut(QKeySequence(Qt::Key_Right), this);
    connect(rightKey, &QShortcut::activated, this, [this]() { step(1); });
    auto *plusKey = new QShortcut(QKeySequence(Qt::Key_Plus), this);
    connect(plusKey, &QShortcut::activated, this, [this]() { zoomBy(1.25); });
    auto *equalKey = new QShortcut(QKeySequence(Qt::Key_Equal), this);
    connect(equalKey, &QShortcut::activated, this, [this]() { zoomBy(1.25); });
    auto *minusKey = new QShortcut(QKeySequence(Qt::Key_Minus), this);
    connect(minusKey, &QShortcut::activated, this, [this]() { zoomBy(0.8); });
    auto *rotateKey = new QShortcut(QKeySequence(Qt::Key_R), this);
    connect(rotateKey, &QShortcut::activated, this, [this]() { rotateBy(90); });

    m_index = startIndex;
    showCurrent();
}

void ImageViewerDialog::showCurrent()
{
    if (m_paths.isEmpty()) {
        return;
    }
    m_index = qBound(0, m_index, m_paths.size() - 1);
    const QString path = m_paths.at(m_index);
    QImageReader reader(path);
    reader.setAutoTransform(true);
    m_original = reader.read();
    m_rotation = 0;
    m_hasImage = !m_original.isNull();
    setWindowTitle(tr("%1 - 图片查看器").arg(path::displayName(path)));
    if (!m_hasImage) {
        m_imageLabel->setPixmap(QPixmap());
        m_statusLabel->setText(tr("无法加载图片：%1").arg(reader.errorString()));
        return;
    }
    double fit = 1.0;
    const QSize view = m_scroll->viewport()->size();
    if (view.width() > 50 && view.height() > 50) {
        fit = qMin(static_cast<double>(view.width()) / m_original.width(),
                   static_cast<double>(view.height()) / m_original.height());
        if (fit > 1.0) {
            fit = 1.0;
        }
    }
    m_zoom = fit > 0.01 ? fit : 1.0;
    applyZoom();
}

void ImageViewerDialog::applyZoom()
{
    if (!m_hasImage) {
        return;
    }
    const QImage rotated =
        m_rotation == 0
            ? m_original
            : m_original.transformed(QTransform().rotate(m_rotation), Qt::SmoothTransformation);
    if (rotated.isNull()) {
        return;
    }
    double zoom = m_zoom;
    const double maxDimension = 12000.0;
    if (rotated.width() * zoom > maxDimension || rotated.height() * zoom > maxDimension) {
        zoom = qMin(maxDimension / rotated.width(), maxDimension / rotated.height());
    }
    const QSize target(qMax(1, static_cast<int>(rotated.width() * zoom)),
                       qMax(1, static_cast<int>(rotated.height() * zoom)));
    m_imageLabel->setPixmap(
        QPixmap::fromImage(rotated.scaled(target, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
    m_statusLabel->setText(tr("%1 / %2 | %3×%4 | 缩放 %5% | 旋转 %6°")
                               .arg(m_index + 1)
                               .arg(m_paths.size())
                               .arg(m_original.width())
                               .arg(m_original.height())
                               .arg(qRound(zoom * 100.0))
                               .arg(m_rotation));
}

void ImageViewerDialog::zoomBy(double factor)
{
    m_zoom = qBound(0.02, m_zoom * factor, 20.0);
    applyZoom();
}

void ImageViewerDialog::rotateBy(int degrees)
{
    m_rotation = ((m_rotation + degrees) % 360 + 360) % 360;
    applyZoom();
}

void ImageViewerDialog::step(int delta)
{
    const int next = m_index + delta;
    if (next < 0 || next >= m_paths.size()) {
        return;
    }
    m_index = next;
    showCurrent();
}

} // namespace ui
} // namespace miaolan
