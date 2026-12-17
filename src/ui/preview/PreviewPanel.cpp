#include "ui/preview/PreviewPanel.h"

#include "infra/FormatUtils.h"

#include <QFont>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QSize>
#include <QStackedWidget>
#include <QToolButton>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QVBoxLayout>
#include <QWheelEvent>

namespace miaolan {
namespace ui {
namespace {

enum PreviewPage { kMessagePage = 0, kImagePage = 1, kTextPage = 2, kListPage = 3 };

} // namespace

PreviewPanel::PreviewPanel(QWidget *parent) : QWidget(parent)
{
    setObjectName(QStringLiteral("previewPanel"));
    setMinimumWidth(220);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(6, 4, 6, 4);
    root->setSpacing(4);

    m_titleLabel = new QLabel(tr("预览"), this);
    QFont titleFont = m_titleLabel->font();
    titleFont.setBold(true);
    m_titleLabel->setFont(titleFont);
    m_titleLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    root->addWidget(m_titleLabel);

    m_stack = new QStackedWidget(this);
    m_messageLabel = new QLabel(this);
    m_messageLabel->setAlignment(Qt::AlignCenter);
    m_messageLabel->setWordWrap(true);
    m_messageLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_stack->addWidget(m_messageLabel);

    // 图片页：可滚动的图像 + 翻页/缩放控制条。
    m_imagePage = new QWidget(this);
    auto *imageLayout = new QVBoxLayout(m_imagePage);
    imageLayout->setContentsMargins(0, 0, 0, 0);
    imageLayout->setSpacing(2);
    m_imageScroll = new QScrollArea(m_imagePage);
    m_imageScroll->setAlignment(Qt::AlignCenter);
    m_imageLabel = new QLabel(m_imageScroll);
    m_imageLabel->setAlignment(Qt::AlignCenter);
    m_imageScroll->setWidget(m_imageLabel);
    imageLayout->addWidget(m_imageScroll, 1);

    m_imageControls = new QWidget(m_imagePage);
    auto *controls = new QHBoxLayout(m_imageControls);
    controls->setContentsMargins(0, 0, 0, 0);
    m_prevButton = new QPushButton(tr("◀"), m_imageControls);
    m_nextButton = new QPushButton(tr("▶"), m_imageControls);
    m_pageLabel = new QLabel(m_imageControls);
    m_pageLabel->setAlignment(Qt::AlignCenter);
    m_zoomOutButton = new QPushButton(tr("−"), m_imageControls);
    m_zoomInButton = new QPushButton(tr("＋"), m_imageControls);
    m_zoomFitButton = new QPushButton(tr("适应"), m_imageControls);
    const QSize buttonSize(26, 24);
    for (QPushButton *button : {m_prevButton, m_nextButton, m_zoomOutButton, m_zoomInButton}) {
        button->setFixedSize(buttonSize);
    }
    controls->addWidget(m_prevButton);
    controls->addWidget(m_pageLabel, 1);
    controls->addWidget(m_nextButton);
    controls->addSpacing(6);
    controls->addWidget(m_zoomOutButton);
    controls->addWidget(m_zoomInButton);
    controls->addWidget(m_zoomFitButton);
    buildMoreButton(controls);
    imageLayout->addWidget(m_imageControls);
    m_stack->addWidget(m_imagePage);

    auto *textPage = new QWidget(this);
    auto *textLayout = new QVBoxLayout(textPage);
    textLayout->setContentsMargins(0, 0, 0, 0);
    textLayout->setSpacing(2);
    buildTextMatchBar(textLayout);
    m_textEdit = new QPlainTextEdit(textPage);
    m_textEdit->setReadOnly(true);
    m_textEdit->setLineWrapMode(QPlainTextEdit::WidgetWidth);
    textLayout->addWidget(m_textEdit, 1);
    m_stack->addWidget(textPage);

    m_filesTree = new QTreeWidget(this);
    m_filesTree->setRootIsDecorated(false);
    m_filesTree->setAlternatingRowColors(true);
    m_filesTree->setColumnCount(2);
    m_filesTree->setHeaderLabels(QStringList{tr("名称"), tr("大小")});
    m_filesTree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_filesTree->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_stack->addWidget(m_filesTree);

    root->addWidget(m_stack, 1);

    m_footerLabel = new QLabel(this);
    m_footerLabel->setWordWrap(true);
    m_footerLabel->setVisible(false);
    root->addWidget(m_footerLabel);

    connect(m_prevButton, &QPushButton::clicked, this, &PreviewPanel::prevPage);
    connect(m_nextButton, &QPushButton::clicked, this, &PreviewPanel::nextPage);
    connect(m_zoomInButton, &QPushButton::clicked, this, &PreviewPanel::zoomIn);
    connect(m_zoomOutButton, &QPushButton::clicked, this, &PreviewPanel::zoomOut);
    connect(m_zoomFitButton, &QPushButton::clicked, this, &PreviewPanel::zoomFit);
    updatePageControls();
}

void PreviewPanel::setPreview(const domain::PreviewData &preview)
{
    if (preview.appendPages && preview.kind == domain::PreviewKind::Text
        && m_preview.kind == domain::PreviewKind::Text) {
        m_preview.text.append(preview.text);
        m_preview.totalPages = preview.totalPages;
        m_preview.message = preview.message;
        m_loadingMore = false;
        m_textEdit->setPlainText(m_preview.text);
        applyTextHighlights();
        m_footerLabel->setText(preview.message);
        m_footerLabel->setVisible(!preview.message.isEmpty());
        return;
    }
    if (preview.appendPages && m_preview.kind == domain::PreviewKind::Image
        && preview.kind == domain::PreviewKind::Image && !preview.pages.isEmpty()) {
        // 追加批次：保留当前页与缩放，仅把新页并入列表。
        m_preview.pages.append(preview.pages);
        m_preview.totalPages = preview.totalPages;
        m_preview.message = preview.message;
        m_loadingMore = false;
        m_footerLabel->setText(preview.message);
        m_footerLabel->setVisible(!preview.message.isEmpty());
        updateImagePixmap();
        updatePageControls();
        return;
    }
    m_preview = preview;
    m_pageIndex = 0;
    m_zoom = 1.0;
    m_loadingMore = false;
    m_titleLabel->setText(preview.title.isEmpty() ? tr("预览") : preview.title);
    m_footerLabel->setText(preview.message);
    m_footerLabel->setVisible(!preview.message.isEmpty());

    switch (preview.kind) {
    case domain::PreviewKind::Image:
        updateImagePixmap();
        updatePageControls();
        m_stack->setCurrentIndex(kImagePage);
        break;
    case domain::PreviewKind::Text:
        m_textEdit->setPlainText(preview.text);
        applyTextHighlights();
        m_stack->setCurrentIndex(kTextPage);
        break;
    case domain::PreviewKind::FileList:
        m_filesTree->clear();
        for (const domain::PreviewFileItem &entry : preview.files) {
            const QString sizeText =
                entry.isDir ? QString() : infra::formatByteSize(entry.size);
            auto *item = new QTreeWidgetItem(QStringList{entry.name, sizeText});
            m_filesTree->addTopLevelItem(item);
        }
        m_stack->setCurrentIndex(kListPage);
        break;
    case domain::PreviewKind::Empty:
    case domain::PreviewKind::Unsupported:
        m_messageLabel->setText(preview.message.isEmpty() ? tr("无预览") : preview.message);
        m_stack->setCurrentIndex(kMessagePage);
        break;
    }
}

void PreviewPanel::clear()
{
    m_preview = domain::PreviewData();
    m_pageIndex = 0;
    m_zoom = 1.0;
    m_loadingMore = false;
    m_titleLabel->setText(tr("预览"));
    m_footerLabel->clear();
    m_footerLabel->setVisible(false);
    m_sourcePixmap = QPixmap();
    m_imageLabel->clear();
    m_textEdit->clear();
    m_matchRanges.clear();
    m_activeMatch = -1;
    updateMatchNav();
    m_filesTree->clear();
    m_messageLabel->setText(tr("未选择文件"));
    m_stack->setCurrentIndex(kMessagePage);
}

void PreviewPanel::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    updateImagePixmap();
}

void PreviewPanel::wheelEvent(QWheelEvent *event)
{
    if (m_stack->currentIndex() == kImagePage && (event->modifiers() & Qt::ControlModifier)) {
        if (event->angleDelta().y() > 0) {
            zoomIn();
        } else if (event->angleDelta().y() < 0) {
            zoomOut();
        }
        return;
    }
    QWidget::wheelEvent(event);
}

void PreviewPanel::updatePageControls()
{
    const int count = m_preview.pages.size();
    const bool multi = count > 1;
    m_prevButton->setEnabled(m_pageIndex > 0);
    m_nextButton->setEnabled(m_pageIndex + 1 < count);
    m_zoomInButton->setEnabled(count > 0);
    m_zoomOutButton->setEnabled(count > 0);
    m_zoomFitButton->setEnabled(count > 0);
    updateMoreButton();
    if (multi) {
        m_pageLabel->setText(tr("%1 / %2").arg(m_pageIndex + 1).arg(count));
    } else if (m_preview.totalPages > 0) {
        m_pageLabel->setText(tr("共 %1 页").arg(m_preview.totalPages));
    } else {
        m_pageLabel->clear();
    }
}

void PreviewPanel::updateImagePixmap()
{
    if (m_preview.pages.isEmpty() && m_preview.image.isNull()) {
        return;
    }
    QImage source = m_preview.pages.isEmpty()
                        ? m_preview.image
                        : m_preview.pages.value(qBound(0, m_pageIndex,
                                                       m_preview.pages.size() - 1));
    if (source.isNull()) {
        return;
    }
    m_sourcePixmap = QPixmap::fromImage(source);
    QSize area = m_imageScroll ? m_imageScroll->viewport()->size() : QSize(240, 320);
    if (area.width() < 20 || area.height() < 20) {
        area = QSize(240, 320);
    }
    const QSize target = QSize(static_cast<int>(area.width() * m_zoom),
                               static_cast<int>(area.height() * m_zoom));
    const QPixmap scaled =
        m_sourcePixmap.scaled(target, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    m_imageLabel->setPixmap(scaled);
    m_imageLabel->resize(scaled.size());
}

} // namespace ui
} // namespace miaolan
