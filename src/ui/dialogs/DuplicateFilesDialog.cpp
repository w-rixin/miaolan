#include "ui/dialogs/DuplicateFilesDialog.h"

#include "commands/FindToolsController.h"
#include "infra/FormatUtils.h"

#include <QAction>
#include <QClipboard>
#include <QComboBox>
#include <QFileDialog>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QTreeWidget>
#include <QVariant>
#include <QVBoxLayout>

namespace miaolan {
namespace ui {

DuplicateFilesDialog::DuplicateFilesDialog(commands::FindToolsController *controller,
                                           const QString &initialDirectory, QWidget *parent)
    : QDialog(parent), m_controller(controller)
{
    setWindowTitle(tr("重复文件查找"));
    resize(880, 560);

    auto *root = new QVBoxLayout(this);

    auto *dirRow = new QHBoxLayout();
    dirRow->addWidget(new QLabel(tr("目录"), this));
    m_dirEdit = new QLineEdit(initialDirectory, this);
    m_dirEdit->setPlaceholderText(tr("要查找重复文件的目录（含子目录）"));
    dirRow->addWidget(m_dirEdit, 1);
    auto *browseButton = new QPushButton(tr("浏览…"), this);
    dirRow->addWidget(browseButton);
    root->addLayout(dirRow);

    auto *optionRow = new QHBoxLayout();
    optionRow->addWidget(new QLabel(tr("最小大小"), this));
    m_sizeCombo = new QComboBox(this);
    m_sizeCombo->addItem(tr("跳过空文件"), qint64(1));
    m_sizeCombo->addItem(tr("1 KB 及以上"), qint64(1024));
    m_sizeCombo->addItem(tr("1 MB 及以上"), qint64(1048576));
    optionRow->addWidget(m_sizeCombo);
    optionRow->addStretch(1);
    m_startButton = new QPushButton(tr("开始查找"), this);
    optionRow->addWidget(m_startButton);
    root->addLayout(optionRow);

    auto *hint = new QLabel(
        tr("比较方式：先按大小分组，再比对前 4KB 哈希，最后计算完整 SHA-256；"
           "隐藏项、默认/自定义排除目录与符号链接不参与。"),
        this);
    hint->setWordWrap(true);
    root->addWidget(hint);

    m_tree = new QTreeWidget(this);
    m_tree->setColumnCount(2);
    m_tree->setHeaderLabels(QStringList{tr("文件 / 重复组"), tr("大小")});
    m_tree->setAlternatingRowColors(true);
    m_tree->setUniformRowHeights(true);
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    m_tree->header()->setStretchLastSection(false);
    m_tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_tree->header()->setSectionResizeMode(1, QHeaderView::Interactive);
    m_tree->setColumnWidth(1, 110);
    root->addWidget(m_tree, 1);

    m_summaryLabel = new QLabel(tr("选择目录后点击「开始查找」"), this);
    root->addWidget(m_summaryLabel);

    connect(browseButton, &QPushButton::clicked, this, &DuplicateFilesDialog::onBrowse);
    connect(m_startButton, &QPushButton::clicked, this, &DuplicateFilesDialog::onStartClicked);
    connect(m_tree, &QTreeWidget::itemDoubleClicked, this,
            &DuplicateFilesDialog::onItemDoubleClicked);
    connect(m_tree, &QWidget::customContextMenuRequested, this,
            &DuplicateFilesDialog::onContextMenu);

    if (m_controller) {
        connect(m_controller, &commands::FindToolsController::duplicateProgress, this,
                &DuplicateFilesDialog::onProgress);
        connect(m_controller, &commands::FindToolsController::duplicateFinished, this,
                &DuplicateFilesDialog::onFinished);
        connect(m_controller, &commands::FindToolsController::duplicateFailed, this,
                &DuplicateFilesDialog::onFailed);
    }
    m_startButton->setEnabled(m_controller != nullptr);
}

void DuplicateFilesDialog::reject()
{
    if (m_running && m_controller) {
        m_controller->cancelDuplicate();
    }
    QDialog::reject();
}

QString DuplicateFilesDialog::currentDir() const
{
    return m_dirEdit ? m_dirEdit->text().trimmed() : QString();
}

void DuplicateFilesDialog::setRunning(bool running)
{
    m_running = running;
    if (m_startButton) {
        m_startButton->setText(running ? tr("停止") : tr("开始查找"));
        m_startButton->setEnabled(m_controller != nullptr);
    }
}

void DuplicateFilesDialog::onBrowse()
{
    const QString dir = QFileDialog::getExistingDirectory(this, tr("选择查找目录"), currentDir());
    if (!dir.isEmpty()) {
        m_dirEdit->setText(dir);
    }
}

void DuplicateFilesDialog::onStartClicked()
{
    if (!m_controller) {
        return;
    }
    if (m_running) {
        m_controller->cancelDuplicate();
        m_summaryLabel->setText(tr("正在停止…"));
        return;
    }
    domain::DuplicateQuery query;
    query.roots = QStringList{currentDir()};
    query.minSize = m_sizeCombo->currentData().toLongLong();
    query.excludes = commands::FindToolsController::defaultExcludes();

    m_tree->clear();
    m_requestId = 0;
    setRunning(true);
    m_summaryLabel->setText(tr("正在扫描并比对文件…"));
    m_requestId = m_controller->startDuplicate(query);
}

void DuplicateFilesDialog::onProgress(quint64 requestId, int scannedFiles, int candidateFiles,
                                      const QString &currentPath)
{
    Q_UNUSED(currentPath);
    if (requestId != m_requestId || requestId == 0) {
        return;
    }
    if (candidateFiles > 0) {
        m_summaryLabel->setText(tr("正在比对：已扫描 %1 个文件 · 待比对 %2 个文件…")
                                    .arg(scannedFiles)
                                    .arg(candidateFiles));
    } else {
        m_summaryLabel->setText(tr("正在扫描：已收录 %1 个文件…").arg(scannedFiles));
    }
}

void DuplicateFilesDialog::onFinished(
    quint64 requestId, const QVector<miaolan::domain::DuplicateGroup> &groups, int scannedFiles,
    bool cancelled, qint64 elapsedMs)
{
    if (requestId != m_requestId || requestId == 0) {
        return;
    }
    setRunning(false);
    m_tree->clear();
    qint64 reclaimable = 0;
    for (const domain::DuplicateGroup &group : groups) {
        auto *top = new QTreeWidgetItem(m_tree);
        top->setText(0, tr("%1 个相同文件 · SHA-256 %2…")
                           .arg(group.files.size())
                           .arg(group.hash.left(12)));
        top->setText(1, infra::formatByteSize(group.size));
        for (const domain::DuplicateFile &file : group.files) {
            auto *child = new QTreeWidgetItem(top);
            child->setText(0, file.absPath);
            child->setText(1, infra::formatByteSize(file.size));
            child->setData(0, Qt::UserRole, file.absPath);
            child->setToolTip(0, file.absPath);
        }
        top->setExpanded(true);
        reclaimable += static_cast<qint64>(group.files.size() - 1) * group.size;
    }
    m_tree->setColumnWidth(1, 110);

    QString text;
    if (groups.isEmpty()) {
        text = tr("没有发现重复文件（扫描 %1 个文件 · 耗时 %2 ms）")
                   .arg(scannedFiles)
                   .arg(elapsedMs);
    } else {
        text = tr("发现 %1 组重复文件 · 可释放 %2 · 扫描 %3 个文件 · 耗时 %4 ms")
                   .arg(groups.size())
                   .arg(infra::formatByteSize(reclaimable))
                   .arg(scannedFiles)
                   .arg(elapsedMs);
    }
    if (cancelled) {
        text = tr("已取消 · ") + text;
    }
    m_summaryLabel->setText(text);
}

void DuplicateFilesDialog::onFailed(quint64 requestId, const QString &error)
{
    if (m_requestId != 0 && requestId != m_requestId) {
        return;
    }
    m_requestId = requestId;
    setRunning(false);
    m_summaryLabel->setText(tr("查找失败：%1").arg(error));
}

void DuplicateFilesDialog::onItemDoubleClicked(QTreeWidgetItem *item, int column)
{
    Q_UNUSED(column);
    if (!item) {
        return;
    }
    const QString path = item->data(0, Qt::UserRole).toString();
    if (!path.isEmpty()) {
        emit revealRequested(path);
    }
}

void DuplicateFilesDialog::onContextMenu(const QPoint &pos)
{
    if (!m_tree) {
        return;
    }
    QTreeWidgetItem *item = m_tree->itemAt(pos);
    if (!item) {
        return;
    }
    const QString path = item->data(0, Qt::UserRole).toString();
    if (path.isEmpty()) {
        return;
    }
    QMenu menu(this);
    QAction *revealAction = menu.addAction(tr("打开所在位置"));
    QAction *copyPathAction = menu.addAction(tr("复制路径"));
    QAction *chosen = menu.exec(m_tree->viewport()->mapToGlobal(pos));
    if (chosen == revealAction) {
        emit revealRequested(path);
    } else if (chosen == copyPathAction) {
        QGuiApplication::clipboard()->setText(path);
    }
}

} // namespace ui
} // namespace miaolan
