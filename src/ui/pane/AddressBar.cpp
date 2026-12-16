#include "ui/pane/AddressBar.h"

#include "domain/RemoteModels.h"

#include <QEvent>
#include <QKeySequence>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QStyle>
#include <QToolButton>

namespace miaolan {
namespace ui {

AddressBar::AddressBar(QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(4, 2, 4, 2);
    layout->setSpacing(2);

    m_backButton = createButton(QStyle::SP_ArrowBack, tr("后退"));
    m_forwardButton = createButton(QStyle::SP_ArrowForward, tr("前进"));
    m_upButton = createButton(QStyle::SP_ArrowUp, tr("上一级"));
    m_refreshButton = createButton(QStyle::SP_BrowserReload, tr("刷新"));
    layout->addWidget(m_backButton);
    layout->addWidget(m_forwardButton);
    layout->addWidget(m_upButton);
    layout->addWidget(m_refreshButton);

    m_crumbArea = new QWidget(this);
    m_crumbArea->setObjectName(QStringLiteral("addressCrumbArea"));
    m_crumbArea->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_crumbArea->installEventFilter(this);
    m_crumbLayout = new QHBoxLayout(m_crumbArea);
    m_crumbLayout->setContentsMargins(2, 0, 2, 0);
    m_crumbLayout->setSpacing(0);
    layout->addWidget(m_crumbArea, 1);

    m_edit = new QLineEdit(this);
    m_edit->setVisible(false);
    m_edit->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_edit->setPlaceholderText(tr("输入路径后回车"));
    layout->addWidget(m_edit, 1);

    m_favoriteButton = new QToolButton(this);
    m_favoriteButton->setObjectName(QStringLiteral("favoriteButton"));
    m_favoriteButton->setText(QStringLiteral("★"));
    m_favoriteButton->setCheckable(true);
    m_favoriteButton->setAutoRaise(true);
    m_favoriteButton->setToolTip(tr("收藏/取消收藏当前目录"));
    layout->addWidget(m_favoriteButton);

    connect(m_backButton, &QToolButton::clicked, this, &AddressBar::backRequested);
    connect(m_forwardButton, &QToolButton::clicked, this, &AddressBar::forwardRequested);
    connect(m_upButton, &QToolButton::clicked, this, &AddressBar::upRequested);
    connect(m_refreshButton, &QToolButton::clicked, this, &AddressBar::refreshRequested);
    connect(m_favoriteButton, &QToolButton::clicked, this, &AddressBar::favoriteToggled);
    connect(m_edit, &QLineEdit::returnPressed, this, &AddressBar::commitEdit);

    auto *escape = new QShortcut(QKeySequence(Qt::Key_Escape), m_edit);
    escape->setContext(Qt::WidgetShortcut);
    connect(escape, &QShortcut::activated, this, &AddressBar::cancelEdit);

    auto *focusShortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+L")), this);
    focusShortcut->setContext(Qt::WidgetWithChildrenShortcut);
    connect(focusShortcut, &QShortcut::activated, this, &AddressBar::beginEdit);
}

QToolButton *AddressBar::createButton(QStyle::StandardPixmap pixmap, const QString &tooltip)
{
    auto *button = new QToolButton(this);
    button->setIcon(style()->standardIcon(pixmap));
    button->setToolTip(tooltip);
    button->setAutoRaise(true);
    return button;
}

void AddressBar::setPath(const QString &path)
{
    m_path = path;
    rebuildCrumbs();
}

void AddressBar::setNavigationState(bool canBack, bool canForward, bool canUp)
{
    m_backButton->setEnabled(canBack);
    m_forwardButton->setEnabled(canForward);
    m_upButton->setEnabled(canUp);
}

void AddressBar::setFavorite(bool favorite)
{
    QSignalBlocker blocker(m_favoriteButton);
    m_favoriteButton->setChecked(favorite);
}

void AddressBar::setFavoriteVisible(bool visible)
{
    m_favoriteButton->setVisible(visible);
}

void AddressBar::rebuildCrumbs()
{
    while (QLayoutItem *item = m_crumbLayout->takeAt(0)) {
        if (QWidget *widget = item->widget()) {
            widget->hide();
            widget->deleteLater();
        }
        delete item;
    }

    if (m_path.isEmpty()) {
        m_crumbLayout->addStretch(1);
        return;
    }

    auto addCrumb = [this](const QString &label, const QString &tooltip,
                           const QString &targetPath) {
        auto *button = new QToolButton(m_crumbArea);
        button->setObjectName(QStringLiteral("crumbButton"));
        button->setText(label);
        button->setToolTip(tooltip);
        button->setAutoRaise(true);
        button->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
        connect(button, &QToolButton::clicked, this,
                [this, targetPath]() { emit pathSubmitted(targetPath); });
        m_crumbLayout->addWidget(button);
    };
    auto addSeparator = [this]() {
        auto *separator = new QLabel(QStringLiteral("›"), m_crumbArea);
        separator->setObjectName(QStringLiteral("crumbSeparator"));
        separator->setEnabled(false);
        m_crumbLayout->addWidget(separator);
    };

    QString remoteConnectionId;
    QString remotePath;
    if (domain::parseRemoteTabPath(m_path, &remoteConnectionId, &remotePath)) {
        const QString rootPath = domain::makeRemoteTabPath(remoteConnectionId, QStringLiteral("/"));
        addCrumb(tr("远程"), m_path, rootPath);
        const QStringList remoteSegments =
            remotePath.split(QLatin1Char('/'), QString::SkipEmptyParts);
        QString remoteCumulative = QStringLiteral("/");
        for (const QString &segment : remoteSegments) {
            addSeparator();
            remoteCumulative = remoteCumulative == QStringLiteral("/")
                                   ? QStringLiteral("/") + segment
                                   : remoteCumulative + QLatin1Char('/') + segment;
            addCrumb(segment, remoteCumulative,
                     domain::makeRemoteTabPath(remoteConnectionId, remoteCumulative));
        }
        m_crumbLayout->addStretch(1);
        return;
    }

    if (m_path == QStringLiteral("/")) {
        addCrumb(QStringLiteral("/"), m_path, m_path);
    } else {
        const QStringList segments = m_path.split(QLatin1Char('/'), QString::SkipEmptyParts);
        QString cumulative;
        addCrumb(QStringLiteral("/"), QStringLiteral("/"), QStringLiteral("/"));
        cumulative = QStringLiteral("/");
        for (const QString &segment : segments) {
            addSeparator();
            cumulative = cumulative == QStringLiteral("/")
                             ? QStringLiteral("/") + segment
                             : cumulative + QLatin1Char('/') + segment;
            addCrumb(segment, cumulative, cumulative);
        }
    }
    m_crumbLayout->addStretch(1);
}

bool AddressBar::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_crumbArea
        && (event->type() == QEvent::MouseButtonDblClick
            || event->type() == QEvent::MouseButtonRelease)) {
        beginEdit();
        return true;
    }
    return QWidget::eventFilter(watched, event);
}

void AddressBar::beginEdit()
{
    m_edit->setText(m_path);
    m_crumbArea->setVisible(false);
    m_edit->setVisible(true);
    m_edit->setFocus();
    m_edit->selectAll();
}

void AddressBar::commitEdit()
{
    const QString text = m_edit->text().trimmed();
    m_edit->setVisible(false);
    m_crumbArea->setVisible(true);
    if (!text.isEmpty()) {
        emit pathSubmitted(text);
    }
}

void AddressBar::cancelEdit()
{
    m_edit->setVisible(false);
    m_crumbArea->setVisible(true);
}

} // namespace ui
} // namespace miaolan
