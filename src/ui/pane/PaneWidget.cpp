#include "ui/pane/PaneWidget.h"

#include "commands/MetadataController.h"
#include "commands/PaneController.h"
#include "commands/PreviewController.h"
#include "commands/RemoteController.h"
#include "commands/WorkspaceController.h"
#include "ui/fileview/FileView.h"
#include "ui/UiMetrics.h"
#include "ui/pane/AddressBar.h"
#include "ui/pane/PaneTabBar.h"
#include "ui/preview/PreviewPanel.h"
#include "ui/widgets/TypeFilterCombo.h"

#include <QButtonGroup>
#include <QFrame>
#include <QIcon>
#include <QComboBox>
#include <QHBoxLayout>
#include <QItemSelectionModel>
#include <QPalette>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QSplitter>
#include <QTabBar>
#include <QTableView>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

namespace miaolan {
namespace ui {

PaneWidget::PaneWidget(commands::WorkspaceController *workspace, int paneIndex, QWidget *parent)
    : QWidget(parent),
      m_workspace(workspace),
      m_paneIndex(paneIndex)
{
    setObjectName(QStringLiteral("paneWidget"));
    // 焦点栏用主题高亮色加粗边框，非焦点栏用分隔线色，双栏时一眼可辨当前操作栏。
    setStyleSheet(QStringLiteral("QWidget#paneWidget { border: 2px solid %1; } QWidget#paneWidget[active=\"true\"] { border: 2px solid %2; }")
                      .arg(separatorColorName(palette()), palette().color(QPalette::Highlight).name()));
    buildUi();
    m_fileView->setDragSourceId(QString::number(m_paneIndex));
    connectSignals();
    if (m_workspace && m_workspace->previewVisible()) {
        setPreviewVisible(true);
    }
    refreshCurrentTab();
}

namespace {

QFrame *makeSeparatorLine(QWidget *parent)
{
    auto *line = new QFrame(parent);
    line->setFrameShape(QFrame::NoFrame);
    line->setFixedHeight(1);
    line->setStyleSheet(QStringLiteral("background-color: %1;")
                            .arg(separatorColorName(parent->palette())));
    return line;
}

} // namespace

void PaneWidget::buildUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(1, 1, 1, 1);
    root->setSpacing(0);

    m_tabBar = new PaneTabBar(this);
    m_tabBar->setExpanding(false);
    m_tabBar->setDrawBase(false);
    m_tabBar->setMovable(false);
    m_tabBar->setUsesScrollButtons(true);
    m_tabBar->setElideMode(Qt::ElideMiddle);
    m_tabBar->setFixedHeight(kBarHeight);
    root->addWidget(m_tabBar);
    m_tabSeparator = makeSeparatorLine(this);
    root->addWidget(m_tabSeparator);
    m_newTabButton = new QToolButton(m_tabBar);
    m_newTabButton->setText(QStringLiteral("+"));
    m_newTabButton->setToolTip(tr("新标签页"));
    m_newTabButton->setAutoRaise(true);
    m_newTabButton->setFixedSize(28, kBarHeight);
    m_newTabButton->setFocusPolicy(Qt::NoFocus);
    m_tabBar->setAddButton(m_newTabButton);

    m_addressBar = new AddressBar(this);
    // 快速过滤框与类型选择框并入地址栏右侧，减少一条横栏。
    m_filterEdit = new QLineEdit(m_addressBar);
    m_filterEdit->setClearButtonEnabled(true);
    m_filterEdit->setFixedHeight(kFieldHeight);
    m_filterEdit->setFixedWidth(150);
    m_filterEdit->setPlaceholderText(tr("快速过滤：多个词用空格分隔（同时满足）；* ? 通配符；/正则/"));
    m_typeCombo = new QComboBox(m_addressBar);
    populateTypeFilterCombo(m_typeCombo);
    m_typeCombo->setFixedHeight(kFieldHeight);
    m_typeCombo->setMaximumWidth(96);
    m_typeCombo->setToolTip(tr("按文件类型筛选当前目录"));
    m_addressBar->addTrailingWidget(m_filterEdit);
    m_addressBar->addTrailingWidget(m_typeCombo);
    root->addWidget(m_addressBar);
    root->addWidget(makeSeparatorLine(this));

    m_splitter = new QSplitter(Qt::Horizontal, this);
    m_splitter->setChildrenCollapsible(false);
    m_splitter->setHandleWidth(2);
    m_splitter->setStyleSheet(QStringLiteral("QSplitter::handle { background-color: %1; }")
                                  .arg(separatorColorName(palette())));

    auto *content = new QWidget(m_splitter);
    auto *contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(0);

    m_fileView = new FileView(content);
    m_fileView->setMetadataController(m_workspace ? m_workspace->metadataController() : nullptr);
    contentLayout->addWidget(m_fileView, 1);

    auto *statusRow = new QHBoxLayout();
    statusRow->setContentsMargins(6, 2, 6, 2);
    statusRow->setSpacing(4);
    m_statusLabel = new QLabel(content);
    statusRow->addWidget(m_statusLabel, 1);

    m_groupCombo = new QComboBox(content);
    m_groupCombo->addItem(tr("不分组"), static_cast<int>(domain::GroupBy::None));
    m_groupCombo->addItem(tr("按类型分组"), static_cast<int>(domain::GroupBy::Kind));
    m_groupCombo->setToolTip(tr("分组方式"));
    statusRow->addWidget(m_groupCombo);

    auto makeToggle = [content](const QString &text, const QString &tooltip) {
        auto *button = new QToolButton(content);
        button->setText(text);
        button->setToolTip(tooltip);
        button->setCheckable(true);
        button->setAutoRaise(true);
        return button;
    };
    m_detailsButton = makeToggle(tr("详细信息"), tr("详细信息视图"));
    m_detailsButton->setIcon(QIcon(QStringLiteral(":/icons/view-details.svg")));
    m_detailsButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_iconsButton = makeToggle(tr("大图标"), tr("大图标视图"));
    m_iconsButton->setIcon(QIcon(QStringLiteral(":/icons/view-icons.svg")));
    m_iconsButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    m_columnsButton = makeToggle(tr("分栏"), tr("分栏视图（逐级展开子目录）"));
    m_columnsButton->setIcon(QIcon(QStringLiteral(":/icons/view-columns.svg")));
    m_columnsButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    auto *modeGroup = new QButtonGroup(this);
    modeGroup->setExclusive(true);
    modeGroup->addButton(m_detailsButton);
    modeGroup->addButton(m_iconsButton);
    modeGroup->addButton(m_columnsButton);
    statusRow->addWidget(m_detailsButton);
    statusRow->addWidget(m_iconsButton);
    statusRow->addWidget(m_columnsButton);
    contentLayout->addWidget(makeSeparatorLine(content));
    contentLayout->addLayout(statusRow);

    m_splitter->addWidget(content);
    m_previewPanel = new PreviewPanel(m_splitter);
    m_previewPanel->setVisible(false);
    m_splitter->addWidget(m_previewPanel);
    m_splitter->setStretchFactor(0, 1);
    m_splitter->setStretchFactor(1, 0);
    m_splitter->setSizes(QList<int>{600, 300});
    root->addWidget(m_splitter, 1);

    m_filterTimer = new QTimer(this);
    m_filterTimer->setSingleShot(true);
    m_filterTimer->setInterval(150);
    m_previewTimer = new QTimer(this);
    m_previewTimer->setSingleShot(true);
    m_previewTimer->setInterval(120);
}

void PaneWidget::connectSignals()
{
    commands::PaneController *ctrl = controller();
    if (!ctrl) {
        return;
    }

    connect(m_newTabButton, &QToolButton::clicked, this,
            [ctrl]() { ctrl->openInNewTab(ctrl->currentTab().path); });
    connect(m_tabBar, &QTabBar::currentChanged, this, [ctrl](int index) {
        if (index >= 0) {
            ctrl->activateTab(index);
        }
    });
    connect(m_tabBar, &QTabBar::tabCloseRequested, this,
            [ctrl](int index) { ctrl->closeTab(index); });

    connect(m_addressBar, &AddressBar::backRequested, this, [ctrl]() { ctrl->goBack(); });
    connect(m_addressBar, &AddressBar::forwardRequested, this, [ctrl]() { ctrl->goForward(); });
    connect(m_addressBar, &AddressBar::upRequested, this, [ctrl]() { ctrl->goUp(); });
    connect(m_addressBar, &AddressBar::refreshRequested, this, [ctrl]() { ctrl->refresh(); });
    connect(m_addressBar, &AddressBar::pathSubmitted, this,
            [ctrl](const QString &path) { ctrl->openPath(path); });
    connect(m_addressBar, &AddressBar::favoriteToggled, this, [this, ctrl]() {
        m_workspace->toggleFavorite(ctrl->currentTab().path);
    });

    connect(m_filterEdit, &QLineEdit::textChanged, this,
            [this](const QString &) { m_filterTimer->start(); });
    connect(m_filterTimer, &QTimer::timeout, this, &PaneWidget::onFilterTimeout);
    connect(m_typeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this, ctrl](int index) {
                if (index >= 0) {
                    ctrl->setTypeFilter(currentTypeFilter(m_typeCombo));
                }
            });

    connect(m_fileView, &FileView::sortRequested, this,
            [ctrl](domain::SortField field) { ctrl->setSortField(field); });
    connect(m_fileView, &FileView::columnWidthChanged, this,
            [ctrl](int column, int width) { ctrl->setColumnWidth(column, width); });
    connect(m_fileView, &FileView::columnVisibilityChanged, this,
            [ctrl](int column, bool hidden) { ctrl->setColumnHidden(column, hidden); });
    connect(m_fileView, &FileView::columnOrderChanged, this,
            [ctrl](const QVector<int> &order) { ctrl->setColumnOrder(order); });
    connect(m_fileView, &FileView::entryActivated, this, &PaneWidget::onEntryActivated);
    connect(m_fileView, &FileView::blankDoubleClicked, this, [ctrl]() { ctrl->goUp(); });
    connect(m_fileView, &FileView::selectionChanged, this, &PaneWidget::onViewSelectionChanged);
    connect(m_fileView, &FileView::contextMenuRequested, this,
            &PaneWidget::onContextMenuRequested);
    connect(m_fileView, &FileView::filesDropped, this, &PaneWidget::onFilesDropped);
    connectMillerSignals();
    if (commands::RemoteController *remote =
            m_workspace ? m_workspace->remoteController() : nullptr) {
        connect(remote, &commands::RemoteController::transferFinished, this,
                &PaneWidget::onRemoteTransferFinished);
        connect(remote, &commands::RemoteController::transferProgress, this,
                &PaneWidget::onRemoteTransferProgress);
    }
    if (commands::MetadataController *metadata =
            m_workspace ? m_workspace->metadataController() : nullptr) {
        connect(metadata, &commands::MetadataController::metadataChanged, this,
                [this](const QString &) { m_fileView->refreshMetadata(); });
        connect(metadata, &commands::MetadataController::cacheReloaded, this,
                [this]() { m_fileView->refreshMetadata(); });
    }

    connect(m_groupCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this, ctrl](int index) {
                if (index < 0) {
                    return;
                }
                const int value = m_groupCombo->itemData(index).toInt();
                if (value != static_cast<int>(ctrl->currentTab().groupBy)) {
                    ctrl->setGroupBy(static_cast<domain::GroupBy>(value));
                }
            });
    connect(m_detailsButton, &QToolButton::clicked, this,
            [ctrl]() { ctrl->setViewMode(domain::ViewMode::Details); });
    connect(m_iconsButton, &QToolButton::clicked, this,
            [ctrl]() { ctrl->setViewMode(domain::ViewMode::Icons); });
    connect(m_columnsButton, &QToolButton::clicked, this,
            [ctrl]() { ctrl->setViewMode(domain::ViewMode::Columns); });

    connect(ctrl, &commands::PaneController::tabListChanged, this, &PaneWidget::refreshTabs);
    connect(ctrl, &commands::PaneController::currentTabChanged, this,
            &PaneWidget::refreshCurrentTab);
    connect(ctrl, &commands::PaneController::viewChanged, this, &PaneWidget::refreshView);
    connect(ctrl, &commands::PaneController::viewStateChanged, this,
            &PaneWidget::refreshViewState);
    connect(ctrl, &commands::PaneController::historyChanged, this,
            &PaneWidget::refreshHistoryState);
    connect(m_workspace, &commands::WorkspaceController::placesChanged, this, [this, ctrl]() {
        const bool remote = ctrl->isRemoteTab();
        m_addressBar->setFavorite(!remote && m_workspace->isFavorite(ctrl->currentTab().path));
    });
    connect(ctrl, &commands::PaneController::selectionChanged, this, [this]() {
        if (!m_syncingSelection) {
            syncSelectionFromController();
        }
    });
    connect(m_previewTimer, &QTimer::timeout, this, &PaneWidget::onPreviewTimerTimeout);
    connect(m_workspace, &commands::WorkspaceController::previewVisibleChanged, this,
            &PaneWidget::setPreviewVisible);
    connect(m_workspace, &commands::WorkspaceController::recentPathsChanged, this, [this]() {
        m_addressBar->setRecentPaths(m_workspace->recentPaths());
    });
    m_addressBar->setRecentPaths(m_workspace->recentPaths());
    if (commands::PreviewController *preview = m_workspace->previewController(m_paneIndex)) {
        connect(preview, &commands::PreviewController::previewUpdated, this,
                &PaneWidget::onPreviewUpdated);
        connect(m_previewPanel, &PreviewPanel::morePagesRequested, this,
                [preview](int firstPage, int lastPage) {
                    preview->requestPreviewRange(firstPage, lastPage);
                });
    }
    connectExtraSignals(ctrl);
}

} // namespace ui
} // namespace miaolan
