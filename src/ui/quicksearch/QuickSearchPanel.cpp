#include "ui/quicksearch/QuickSearchPanel.h"

#include "commands/QuickSearchController.h"
#include "commands/SearchPresetController.h"
#include "ui/dialogs/IndexSettingsDialog.h"
#include "ui/preview/PreviewPanel.h"
#include "ui/quicksearch/SearchResultModel.h"
#include "ui/widgets/TypeFilterCombo.h"

#include <QAbstractItemView>
#include <QCheckBox>
#include <QComboBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QShowEvent>
#include <QShortcut>
#include <QSplitter>
#include <QTableView>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

namespace miaolan {
namespace ui {

QuickSearchPanel::QuickSearchPanel(commands::QuickSearchController *controller,
                                   commands::SearchPresetController *presets, QWidget *parent)
    : QWidget(parent), m_controller(controller), m_presets(presets)
{
    buildUi();
    connectSignals();
}

void QuickSearchPanel::buildUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(8, 8, 8, 6);
    root->setSpacing(6);

    // 搜索框与筛选/设置合并为单行，减少纵向占用。
    auto *top = new QHBoxLayout();
    top->setSpacing(4);
    m_backButton = new QPushButton(QStringLiteral("←"), this);
    m_backButton->setToolTip(tr("返回双栏浏览（Esc）"));
    m_backButton->setFixedWidth(32);
    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setPlaceholderText(tr("搜索文件名（空格分隔多个关键词，引号保留空格）"));
    m_searchEdit->setClearButtonEnabled(true);
    m_searchEdit->setMinimumWidth(160);
    m_searchEdit->setMinimumHeight(28);
    top->addWidget(m_backButton);
    top->addWidget(m_searchEdit, 1);

    m_typeCombo = new QComboBox(this);
    populateTypeFilterCombo(m_typeCombo);
    m_typeCombo->setToolTip(tr("按文件类型筛选"));
    m_typeCombo->setMaximumWidth(96);
    top->addWidget(m_typeCombo);

    m_locationCombo = new QComboBox(this);
    m_locationCombo->setToolTip(tr("按位置筛选：本地磁盘或已配置的远程索引源"));
    m_locationCombo->addItem(tr("全部位置"), QString());
    m_locationCombo->addItem(tr("仅本地"), QStringLiteral("local"));
    m_locationCombo->addItem(tr("仅远程"), QStringLiteral("remote"));
    m_locationCombo->setMaximumWidth(88);
    top->addWidget(m_locationCombo);

    m_sizeCombo = new QComboBox(this);
    m_sizeCombo->setToolTip(tr("按文件大小筛选"));
    m_sizeCombo->addItem(tr("大小不限"), QString());
    m_sizeCombo->addItem(tr("小于 100 KB"), QStringLiteral("0,102400"));
    m_sizeCombo->addItem(tr("100 KB – 1 MB"), QStringLiteral("102400,1048576"));
    m_sizeCombo->addItem(tr("1 – 10 MB"), QStringLiteral("1048576,10485760"));
    m_sizeCombo->addItem(tr("10 – 100 MB"), QStringLiteral("10485760,104857600"));
    m_sizeCombo->addItem(tr("大于 100 MB"), QStringLiteral("104857600,"));
    m_sizeCombo->setMaximumWidth(100);
    top->addWidget(m_sizeCombo);

    m_timeCombo = new QComboBox(this);
    m_timeCombo->setToolTip(tr("按修改时间筛选"));
    m_timeCombo->addItem(tr("时间不限"), QString());
    m_timeCombo->addItem(tr("今天"), QStringLiteral("today"));
    m_timeCombo->addItem(tr("最近 7 天"), QStringLiteral("7"));
    m_timeCombo->addItem(tr("最近 30 天"), QStringLiteral("30"));
    m_timeCombo->addItem(tr("最近一年"), QStringLiteral("365"));
    m_timeCombo->setMaximumWidth(92);
    top->addWidget(m_timeCombo);

    m_contentCheck = new QCheckBox(tr("内容"), this);
    m_contentCheck->setToolTip(tr("同时按文本文件内容匹配（需先在索引设置中开启内容索引）"));
    top->addWidget(m_contentCheck);

    m_scopeLabel = new QLabel(this);
    m_scopeLabel->setVisible(false);
    top->addWidget(m_scopeLabel);
    m_clearScopeButton = new QPushButton(tr("清除范围"), this);
    m_clearScopeButton->setVisible(false);
    top->addWidget(m_clearScopeButton);

    m_savedButton = new QToolButton(this);
    m_savedButton->setText(tr("已保存"));
    m_savedButton->setToolTip(tr("载入或删除已保存的搜索"));
    m_savedButton->setPopupMode(QToolButton::InstantPopup);
    m_savedButton->setMenu(new QMenu(m_savedButton));
    top->addWidget(m_savedButton);
    m_historyButton = new QToolButton(this);
    m_historyButton->setText(tr("历史"));
    m_historyButton->setToolTip(tr("最近执行过的搜索"));
    m_historyButton->setPopupMode(QToolButton::InstantPopup);
    m_historyButton->setMenu(new QMenu(m_historyButton));
    top->addWidget(m_historyButton);
    m_saveSearchButton = new QPushButton(tr("保存"), this);
    m_saveSearchButton->setToolTip(tr("保存当前关键词与筛选条件，便于以后一键复用"));
    top->addWidget(m_saveSearchButton);
    if (!m_presets) {
        m_saveSearchButton->setEnabled(false);
        m_savedButton->setEnabled(false);
        m_historyButton->setEnabled(false);
    }
    m_columnsButton = new QPushButton(tr("列设置"), this);
    m_columnsButton->setToolTip(tr("选择结果表显示的列"));
    top->addWidget(m_columnsButton);
    m_settingsButton = new QPushButton(tr("索引设置"), this);
    m_settingsButton->setToolTip(tr("配置索引目录、远程索引源与内容索引"));
    top->addWidget(m_settingsButton);
    m_clearFilterButton = new QPushButton(tr("清除"), this);
    m_clearFilterButton->setToolTip(tr("清除全部筛选条件"));
    top->addWidget(m_clearFilterButton);
    root->addLayout(top);

    auto *splitter = new QSplitter(Qt::Horizontal, this);
    splitter->setChildrenCollapsible(false);
    m_splitter = splitter;

    m_table = new QTableView(splitter);
    m_model = new SearchResultModel(this);
    m_table->setModel(m_model);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setAlternatingRowColors(true);
    m_table->setWordWrap(false);
    m_table->verticalHeader()->setVisible(false);
    m_table->setSortingEnabled(true);
    m_table->sortByColumn(0, Qt::AscendingOrder);
    m_table->setContextMenuPolicy(Qt::CustomContextMenu);
    QHeaderView *header = m_table->horizontalHeader();
    header->setStretchLastSection(false);
    // 3.4.5：名称列自适应拉伸，路径列限宽可拖动（不再让长路径吃满表格，
    // 把名称列和右侧预览窗挤窄）。
    header->setSectionResizeMode(0, QHeaderView::Stretch);
    header->setSectionResizeMode(1, QHeaderView::Interactive);
    header->setSectionResizeMode(2, QHeaderView::Interactive);
    header->setSectionResizeMode(3, QHeaderView::Interactive);
    header->setSectionResizeMode(4, QHeaderView::Interactive);
    m_table->setColumnWidth(1, 260);
    m_table->setColumnWidth(2, 80);
    m_table->setColumnWidth(3, 120);
    m_table->setColumnWidth(4, 100);

    m_previewPanel = new PreviewPanel(splitter);
    m_previewPanel->setMinimumWidth(180);

    splitter->addWidget(m_table);
    splitter->addWidget(m_previewPanel);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 0);
    splitter->setSizes(QList<int>{700, 280});
    root->addWidget(splitter, 1);

    auto *footer = new QHBoxLayout();
    m_summaryLabel = new QLabel(this);
    m_indexLabel = new QLabel(this);
    m_indexLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    footer->addWidget(m_summaryLabel, 1);
    footer->addWidget(m_indexLabel, 0);
    root->addLayout(footer);

    m_debounce = new QTimer(this);
    m_debounce->setSingleShot(true);
    m_debounce->setInterval(120);
    connect(m_debounce, &QTimer::timeout, this, &QuickSearchPanel::onDebounceTimeout);

    m_refreshTimer = new QTimer(this);
    m_refreshTimer->setSingleShot(true);
    m_refreshTimer->setInterval(400);
    connect(m_refreshTimer, &QTimer::timeout, this, [this]() {
        if (m_hasSearched) {
            runSearch();
        }
    });

    updateSummary();
}

void QuickSearchPanel::connectSignals()
{
    connect(m_backButton, &QPushButton::clicked, this, &QuickSearchPanel::backRequested);
    connect(m_settingsButton, &QPushButton::clicked, this, &QuickSearchPanel::showIndexSettings);
    connect(m_searchEdit, &QLineEdit::textChanged, this, &QuickSearchPanel::onQueryChanged);
    connect(m_searchEdit, &QLineEdit::returnPressed, this, [this]() {
        if (m_debounce) {
            m_debounce->stop();
        }
        if (m_presets) {
            m_presets->recordHistory(m_searchEdit->text());
        }
        runSearch();
    });
    const auto indexChanged = QOverload<int>::of(&QComboBox::currentIndexChanged);
    connect(m_typeCombo, indexChanged, this, &QuickSearchPanel::onFilterChanged);
    connect(m_locationCombo, indexChanged, this, &QuickSearchPanel::onFilterChanged);
    connect(m_sizeCombo, indexChanged, this, &QuickSearchPanel::onFilterChanged);
    connect(m_timeCombo, indexChanged, this, &QuickSearchPanel::onFilterChanged);
    connect(m_contentCheck, &QCheckBox::toggled, this, &QuickSearchPanel::onFilterChanged);
    connect(m_clearFilterButton, &QPushButton::clicked, this, &QuickSearchPanel::onClearFilters);
    connect(m_columnsButton, &QPushButton::clicked, this, &QuickSearchPanel::showColumnsMenu);
    connect(m_saveSearchButton, &QPushButton::clicked, this, &QuickSearchPanel::onSaveSearchClicked);
    connect(m_savedButton->menu(), &QMenu::aboutToShow, this,
            &QuickSearchPanel::onSavedMenuAboutToShow);
    connect(m_historyButton->menu(), &QMenu::aboutToShow, this,
            &QuickSearchPanel::onHistoryMenuAboutToShow);
    connect(m_clearScopeButton, &QPushButton::clicked, this, &QuickSearchPanel::onClearScope);

    connect(m_table, &QTableView::doubleClicked, this, &QuickSearchPanel::onActivated);
    connect(m_table, &QWidget::customContextMenuRequested, this,
            &QuickSearchPanel::onContextMenuRequested);
    if (QItemSelectionModel *selection = m_table->selectionModel()) {
        connect(selection, &QItemSelectionModel::currentRowChanged, this,
                &QuickSearchPanel::onCurrentRowChanged);
    }
    connect(m_previewPanel, &PreviewPanel::morePagesRequested, this,
            [this](int firstPage, int lastPage) {
                if (m_controller) {
                    m_controller->previewMorePages(firstPage, lastPage);
                }
            });

    auto *enterKey = new QShortcut(QKeySequence(Qt::Key_Return), m_table);
    enterKey->setContext(Qt::WidgetWithChildrenShortcut);
    connect(enterKey, &QShortcut::activated, this, [this]() {
        const domain::SearchResult result = currentResult();
        if (!result.absPath.isEmpty()) {
            emit openRequested(result.absPath);
        }
    });

    if (!m_controller) {
        return;
    }
    connect(m_controller, &commands::QuickSearchController::searchStarted, this,
            &QuickSearchPanel::onSearchStarted);
    connect(m_controller, &commands::QuickSearchController::resultsChanged, this,
            &QuickSearchPanel::onResultsChanged);
    connect(m_controller, &commands::QuickSearchController::statusChanged, this,
            &QuickSearchPanel::onStatusChanged);
    connect(m_controller, &commands::QuickSearchController::indexChanged, this,
            &QuickSearchPanel::onIndexChanged);
    connect(m_controller, &commands::QuickSearchController::previewChanged, this,
            &QuickSearchPanel::onPreviewChanged);
}

void QuickSearchPanel::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    if (!m_initialSearchDone) {
        m_initialSearchDone = true;
        applyInitialSplitterSizes();
        runSearch();
    }
    focusSearch();
}

void QuickSearchPanel::focusSearch()
{
    if (m_searchEdit) {
        m_searchEdit->setFocus(Qt::OtherFocusReason);
        m_searchEdit->selectAll();
    }
}

void QuickSearchPanel::showIndexSettings()
{
    if (!m_controller) {
        return;
    }
    IndexSettingsDialog dialog(m_controller, this);
    dialog.exec();
}

} // namespace ui
} // namespace miaolan
