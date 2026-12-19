#include "ui/fileview/FileView.h"

#include "domain/ColumnEntry.h"
#include "ui/fileview/FileItemDelegate.h"
#include "ui/fileview/IconGridDelegate.h"
#include "ui/fileview/MillerView.h"

#include <QAbstractItemView>
#include <QAction>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QListView>
#include <QMenu>
#include <QStackedWidget>
#include <QTableView>
#include <QVBoxLayout>

#include <utility>

namespace miaolan {
namespace ui {

FileView::FileView(QWidget *parent)
    : QWidget(parent)
{
    m_model = new FileListModel(this);

    m_details = new QTableView(this);
    m_details->setObjectName(QStringLiteral("detailsView"));
    m_details->setModel(m_model);
    m_details->setItemDelegate(new FileItemDelegate(this));
    m_details->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_details->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_details->setEditTriggers(QAbstractItemView::EditKeyPressed);
    m_details->setAlternatingRowColors(true);
    m_details->setShowGrid(false);
    m_details->setIconSize(QSize(16, 16));
    m_details->setSortingEnabled(false);
    m_details->verticalHeader()->setVisible(false);
    m_details->verticalHeader()->setDefaultSectionSize(24);
    QHeaderView *header = m_details->horizontalHeader();
    header->setSectionsClickable(true);
    header->setHighlightSections(false);
    header->setSortIndicatorShown(true);
    header->setStretchLastSection(false);
    header->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(header, &QHeaderView::sectionClicked, this, &FileView::onHeaderClicked);
    connect(header, &QHeaderView::customContextMenuRequested, this,
            &FileView::onHeaderContextMenu);
    connect(header, &QHeaderView::sectionResized, this, &FileView::onSectionResized);
    header->setSectionsMovable(true);
    connect(header, &QHeaderView::sectionMoved, this, [this]() {
        if (m_applyingColumns) {
            return;
        }
        QVector<int> order;
        const QHeaderView *h = m_details->horizontalHeader();
        for (int visual = 0; visual < domain::kColumnCount; ++visual) {
            order.append(h->logicalIndex(visual));
        }
        emit columnOrderChanged(order);
    });
    connect(m_details, &QTableView::doubleClicked, this, &FileView::onDetailsDoubleClicked);
    m_details->setDragEnabled(true);
    m_details->setDragDropMode(QAbstractItemView::DragDrop);
    m_details->setDefaultDropAction(Qt::CopyAction);
    m_details->setContextMenuPolicy(Qt::CustomContextMenu);
    m_details->viewport()->setAttribute(Qt::WA_Hover, true);
    m_details->viewport()->setAcceptDrops(true);
    m_details->viewport()->installEventFilter(this);
    connect(m_details, &QWidget::customContextMenuRequested, this,
            [this](const QPoint &position) { handleContextMenu(m_details, position); });
    connect(m_details->selectionModel(), &QItemSelectionModel::selectionChanged, this,
            &FileView::onViewSelectionChanged);

    m_icons = new QListView(this);
    m_icons->setObjectName(QStringLiteral("iconsView"));
    m_icons->setModel(m_model);
    m_icons->setViewMode(QListView::IconMode);
    m_icons->setIconSize(QSize(48, 48));
    // 大图标固定网格 + 自绘委托（最多两行居中文件名），不再依赖 QListView 图标模式的默认文字排版。
    m_icons->setGridSize(IconGridDelegate::defaultCellSize());
    m_iconDelegate = new IconGridDelegate(m_icons);
    m_icons->setItemDelegate(m_iconDelegate);
    setupFade();
    m_icons->setResizeMode(QListView::Adjust);
    m_icons->setMovement(QListView::Static);
    m_icons->setUniformItemSizes(true);
    m_icons->setSpacing(0);
    m_icons->viewport()->setAttribute(Qt::WA_Hover, true);
    m_icons->setEditTriggers(QAbstractItemView::EditKeyPressed);
    m_icons->setSelectionMode(QAbstractItemView::ExtendedSelection);
    connect(m_icons, &QListView::doubleClicked, this, &FileView::onIconsDoubleClicked);
    m_icons->setDragEnabled(true);
    m_icons->setDragDropMode(QAbstractItemView::DragDrop);
    m_icons->setDefaultDropAction(Qt::CopyAction);
    m_icons->setContextMenuPolicy(Qt::CustomContextMenu);
    m_icons->viewport()->setAcceptDrops(true);
    m_icons->viewport()->installEventFilter(this);
    connect(m_icons, &QWidget::customContextMenuRequested, this,
            [this](const QPoint &position) { handleContextMenu(m_icons, position); });
    connect(m_icons->selectionModel(), &QItemSelectionModel::selectionChanged, this,
            &FileView::onViewSelectionChanged);

    m_miller = new MillerView(this);
    connect(m_miller, &MillerView::fileActivated, this, &FileView::millerFileActivated);
    connect(m_miller, &MillerView::directoryActivated, this, &FileView::millerDirectoryActivated);

    m_stack = new QStackedWidget(this);
    m_stack->addWidget(m_details);
    m_stack->addWidget(m_icons);
    m_stack->addWidget(m_miller);
    setupEmptyState();

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_stack);
}

bool FileView::beginRenameByName(const QString &name)
{
    const int row = m_model->rowForName(name);
    if (row < 0) {
        return false;
    }
    const QModelIndex index = m_model->index(row, 0);
    if (!(m_model->flags(index) & Qt::ItemIsEditable)) {
        return false;
    }
    QAbstractItemView *view = activeView();
    if (!view) {
        return false;
    }
    view->setCurrentIndex(index);
    view->scrollTo(index);
    view->edit(index);
    return true;
}

void FileView::setViewMode(domain::ViewMode mode)
{
    int index = 0;
    if (mode == domain::ViewMode::Icons) {
        index = 1;
    } else if (mode == domain::ViewMode::Columns) {
        index = 2;
    }
    m_stack->setCurrentIndex(index);
}

void FileView::setMillerEntryProvider(
    std::function<QList<domain::ColumnEntry>(const QString &)> provider)
{
    m_miller->setEntryProvider(std::move(provider));
}

void FileView::setMetadataController(commands::MetadataController *metadata)
{
    m_model->setMetadataController(metadata);
}

void FileView::refreshMetadata()
{
    m_model->refreshMetadata();
}

void FileView::setSortState(domain::SortField field, domain::SortOrder order)
{
    m_details->horizontalHeader()->setSortIndicator(
        static_cast<int>(field), order == domain::SortOrder::Ascending ? Qt::AscendingOrder
                                                                       : Qt::DescendingOrder);
}

void FileView::applyColumnLayout(const QVector<int> &widths, const QVector<int> &hiddenColumns)
{
    m_applyingColumns = true;
    m_hiddenColumns = hiddenColumns;
    QHeaderView *header = m_details->horizontalHeader();
    for (int column = 0; column < domain::kColumnCount; ++column) {
        if (column < widths.size() && widths.at(column) > 0) {
            header->resizeSection(column, widths.at(column));
        }
        m_details->setColumnHidden(column, hiddenColumns.contains(column));
    }
    m_applyingColumns = false;
}

void FileView::applyColumnOrder(const QVector<int> &order)
{
    if (order.size() != domain::kColumnCount) {
        return;
    }
    QHeaderView *header = m_details->horizontalHeader();
    m_applyingColumns = true;
    // 依次把目标逻辑列搬到当前视觉位置。
    for (int visual = 0; visual < domain::kColumnCount; ++visual) {
        const int wanted = order.at(visual);
        if (wanted < 0 || wanted >= domain::kColumnCount) {
            continue;
        }
        const int current = header->logicalIndex(visual);
        if (current != wanted) {
            const int from = header->visualIndex(wanted);
            header->moveSection(from, visual);
        }
    }
    m_applyingColumns = false;
}

int FileView::selectedEntryCount() const
{
    const int index = m_stack->currentIndex();
    if (index == 3) {
        return 0; // 传输视图无文件选择
    }
    if (index == 1) {
        return m_icons->selectionModel() ? m_icons->selectionModel()->selectedIndexes().size()
                                         : 0;
    }
    return m_details->selectionModel() ? m_details->selectionModel()->selectedRows().size() : 0;
}

bool FileView::isSortableColumn(int column)
{
    return column >= 0 && column < domain::kColumnCount;
}

void FileView::emitActivated(const QModelIndex &index)
{
    if (!index.isValid()) {
        return;
    }
    const int entryIndex = m_model->entryIndexAt(index.row());
    if (entryIndex >= 0) {
        emit entryActivated(entryIndex);
    }
}

void FileView::onDetailsDoubleClicked(const QModelIndex &index)
{
    emitActivated(index);
}

void FileView::onIconsDoubleClicked(const QModelIndex &index)
{
    emitActivated(index);
}

void FileView::onHeaderClicked(int section)
{
    if (isSortableColumn(section)) {
        emit sortRequested(static_cast<domain::SortField>(section));
    }
}

void FileView::onHeaderContextMenu(const QPoint &position)
{
    QMenu menu(this);
    const QHeaderView *header = m_details->horizontalHeader();
    for (int column = 0; column < domain::kColumnCount; ++column) {
        const QString title =
            m_model->headerData(column, Qt::Horizontal, Qt::DisplayRole).toString();
        QAction *action = menu.addAction(title);
        action->setCheckable(true);
        action->setChecked(!m_hiddenColumns.contains(column));
        connect(action, &QAction::triggered, this,
                [this, column](bool visible) { emit columnVisibilityChanged(column, !visible); });
    }
    menu.exec(header->viewport()->mapToGlobal(position));
}

void FileView::onSectionResized(int logicalIndex, int oldSize, int newSize)
{
    Q_UNUSED(oldSize);
    if (m_applyingColumns || newSize <= 0) {
        return;
    }
    emit columnWidthChanged(logicalIndex, newSize);
}

} // namespace ui
} // namespace miaolan
