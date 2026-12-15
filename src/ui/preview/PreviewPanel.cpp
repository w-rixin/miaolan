#include "ui/preview/PreviewPanel.h"

#include "infra/FormatUtils.h"

#include <QFont>
#include <QHeaderView>
#include <QLabel>
#include <QPlainTextEdit>
#include <QResizeEvent>
#include <QSize>
#include <QStackedWidget>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QVBoxLayout>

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

    m_imageLabel = new QLabel(this);
    m_imageLabel->setAlignment(Qt::AlignCenter);
    m_stack->addWidget(m_imageLabel);

    m_textEdit = new QPlainTextEdit(this);
    m_textEdit->setReadOnly(true);
    m_textEdit->setLineWrapMode(QPlainTextEdit::WidgetWidth);
    m_stack->addWidget(m_textEdit);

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
}

void PreviewPanel::setPreview(const domain::PreviewData &preview)
{
    m_titleLabel->setText(preview.title.isEmpty() ? tr("预览") : preview.title);
    m_footerLabel->setText(preview.message);
    m_footerLabel->setVisible(!preview.message.isEmpty());

    switch (preview.kind) {
    case domain::PreviewKind::Image:
        m_sourcePixmap = QPixmap::fromImage(preview.image);
        updateImagePixmap();
        m_stack->setCurrentIndex(kImagePage);
        break;
    case domain::PreviewKind::Text:
        m_textEdit->setPlainText(preview.text);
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
    m_titleLabel->setText(tr("预览"));
    m_footerLabel->clear();
    m_footerLabel->setVisible(false);
    m_sourcePixmap = QPixmap();
    m_imageLabel->clear();
    m_textEdit->clear();
    m_filesTree->clear();
    m_messageLabel->setText(tr("未选择文件"));
    m_stack->setCurrentIndex(kMessagePage);
}

void PreviewPanel::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    updateImagePixmap();
}

void PreviewPanel::updateImagePixmap()
{
    if (m_sourcePixmap.isNull()) {
        return;
    }
    QSize area = m_imageLabel->size();
    if (area.width() < 20 || area.height() < 20) {
        area = QSize(240, 320);
    }
    m_imageLabel->setPixmap(
        m_sourcePixmap.scaled(area, Qt::KeepAspectRatio, Qt::SmoothTransformation));
}

} // namespace ui
} // namespace miaolan
