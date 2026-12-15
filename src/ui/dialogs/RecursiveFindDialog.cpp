#include "ui/dialogs/RecursiveFindDialog.h"

#include "commands/FindToolsController.h"
#include "ui/quicksearch/SearchResultModel.h"

#include <QAbstractItemView>
#include <QAction>
#include <QCheckBox>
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
#include <QTableView>
#include <QVBoxLayout>
#include <QVariant>

namespace miaolan {
namespace ui {

RecursiveFindDialog::RecursiveFindDialog(commands::FindToolsController *controller,
                                         const QString &initialDirectory, QWidget *parent)
    : QDialog(parent), m_controller(controller)
{
    setWindowTitle(tr("递归查找"));
    resize(860, 560);

    auto *root = new QVBoxLayout(this);

    auto *dirRow = new QHBoxLayout();
    dirRow->addWidget(new QLabel(tr("目录"), this));
    m_dirEdit = new QLineEdit(initialDirectory, this);
    m_dirEdit->setPlaceholderText(tr("要递归查找的起始目录"));
    dirRow->addWidget(m_dirEdit, 1);
    auto *browseButton = new QPushButton(tr("浏览…"), this);
    dirRow->addWidget(browseButton);
    root->addLayout(dirRow);

    auto *patternRow = new QHBoxLayout();
    patternRow->addWidget(new QLabel(tr("名称"), this));
    m_patternEdit = new QLineEdit(this);
    m_patternEdit->setPlaceholderText(tr("为空不限；支持 * ? 通配符，勾选正则可写正则"));
    m_patternEdit->setClearButtonEnabled(true);
    patternRow->addWidget(m_patternEdit, 1);
    m_regexCheck = new QCheckBox(tr("正则"), this);
    m_caseCheck = new QCheckBox(tr("区分大小写"), this);
    patternRow->addWidget(m_regexCheck);
    patternRow->addWidget(m_caseCheck);
    root->addLayout(patternRow);

    auto *filterRow = new QHBoxLayout();
    filterRow->addWidget(new QLabel(tr("类型"), this));
    m_typeCombo = new QComboBox(this);
    m_typeCombo->addItem(tr("全部类型"), QString());
    m_typeCombo->addItem(tr("文档"), QStringLiteral("documents"));
    m_typeCombo->addItem(tr("表格"), QStringLiteral("sheets"));
    m_typeCombo->addItem(tr("演示"), QStringLiteral("slides"));
    m_typeCombo->addItem(tr("图片"), QStringLiteral("images"));
    m_typeCombo->addItem(tr("音视频"), QStringLiteral("media"));
    m_typeCombo->addItem(tr("压缩包"), QStringLiteral("archives"));
    m_typeCombo->addItem(tr("文件夹"), QStringLiteral("folders"));
    m_typeCombo->addItem(tr("其他"), QStringLiteral("others"));
    filterRow->addWidget(m_typeCombo);
    filterRow->addStretch(1);
    m_startButton = new QPushButton(tr("开始查找"), this);
    filterRow->addWidget(m_startButton);
    root->addLayout(filterRow);

    m_table = new QTableView(this);
    m_model = new SearchResultModel(this);
    m_table->setModel(m_model);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setAlternatingRowColors(true);
    m_table->setWordWrap(false);
    m_table->verticalHeader()->setVisible(false);
    m_table->setSortingEnabled(true);
    m_table->setContextMenuPolicy(Qt::CustomContextMenu);
    QHeaderView *header = m_table->horizontalHeader();
    header->setStretchLastSection(false);
    header->setSectionResizeMode(0, QHeaderView::Interactive);
    header->setSectionResizeMode(1, QHeaderView::Stretch);
    header->setSectionResizeMode(2, QHeaderView::Interactive);
    header->setSectionResizeMode(3, QHeaderView::Interactive);
    header->setSectionResizeMode(4, QHeaderView::Interactive);
    m_table->setColumnWidth(0, 200);
    m_table->setColumnWidth(2, 90);
    m_table->setColumnWidth(3, 140);
    m_table->setColumnWidth(4, 100);
    root->addWidget(m_table, 1);

    m_summaryLabel = new QLabel(tr("设置条件后点击「开始查找」"), this);
    root->addWidget(m_summaryLabel);

    connect(browseButton, &QPushButton::clicked, this, &RecursiveFindDialog::onBrowse);
    connect(m_startButton, &QPushButton::clicked, this, &RecursiveFindDialog::onStartClicked);
    connect(m_patternEdit, &QLineEdit::returnPressed, this, &RecursiveFindDialog::onStartClicked);
    connect(m_table, &QTableView::doubleClicked, this, &RecursiveFindDialog::onDoubleClicked);
    connect(m_table, &QWidget::customContextMenuRequested, this,
            &RecursiveFindDialog::onContextMenu);

    if (m_controller) {
        connect(m_controller, &commands::FindToolsController::recursiveBatch, this,
                &RecursiveFindDialog::onBatch);
        connect(m_controller, &commands::FindToolsController::recursiveFinished, this,
                &RecursiveFindDialog::onFinished);
        connect(m_controller, &commands::FindToolsController::recursiveFailed, this,
                &RecursiveFindDialog::onFailed);
    }
    m_startButton->setEnabled(m_controller != nullptr);
}

void RecursiveFindDialog::reject()
{
    if (m_running && m_controller) {
        m_controller->cancelRecursive();
    }
    QDialog::reject();
}

QString RecursiveFindDialog::currentDir() const
{
    return m_dirEdit ? m_dirEdit->text().trimmed() : QString();
}

void RecursiveFindDialog::setRunning(bool running)
{
    m_running = running;
    if (m_startButton) {
        m_startButton->setText(running ? tr("停止") : tr("开始查找"));
        m_startButton->setEnabled(m_controller != nullptr);
    }
}

void RecursiveFindDialog::onBrowse()
{
    const QString dir = QFileDialog::getExistingDirectory(this, tr("选择查找目录"), currentDir());
    if (!dir.isEmpty()) {
        m_dirEdit->setText(dir);
    }
}

void RecursiveFindDialog::onStartClicked()
{
    if (!m_controller) {
        return;
    }
    if (m_running) {
        m_controller->cancelRecursive();
        m_summaryLabel->setText(tr("正在停止…"));
        return;
    }
    domain::RecursiveQuery query;
    query.directory = currentDir();
    query.namePattern = m_patternEdit->text().trimmed();
    query.regexMode = m_regexCheck->isChecked();
    query.caseSensitive = m_caseCheck->isChecked();
    query.filter.typeCategory = m_typeCombo->currentData().toString();
    query.excludes = commands::FindToolsController::defaultExcludes();

    m_model->setResults(QVector<domain::SearchResult>());
    m_requestId = 0;
    m_lastScanned = 0;
    setRunning(true);
    m_summaryLabel->setText(tr("查找中…"));
    m_requestId = m_controller->startRecursive(query);
}

void RecursiveFindDialog::onBatch(quint64 requestId,
                                  const QVector<domain::SearchResult> &results, int scanned,
                                  int matched)
{
    Q_UNUSED(matched);
    if (requestId != m_requestId || requestId == 0) {
        return;
    }
    m_model->appendResults(results);
    m_lastScanned = scanned;
    m_summaryLabel->setText(tr("已找到 %1 项 · 已扫描 %2 个条目…")
                                .arg(m_model->rowCount())
                                .arg(scanned));
}

void RecursiveFindDialog::onFinished(quint64 requestId, int matched, bool cancelled,
                                     bool truncated, qint64 elapsedMs)
{
    Q_UNUSED(matched);
    if (requestId != m_requestId || requestId == 0) {
        return;
    }
    setRunning(false);
    QString text = cancelled ? tr("已取消：找到 %1 项 · 扫描 %2 个条目 · 耗时 %3 ms")
                                   .arg(m_model->rowCount())
                                   .arg(m_lastScanned)
                                   .arg(elapsedMs)
                             : tr("完成：找到 %1 项 · 扫描 %2 个条目 · 耗时 %3 ms")
                                   .arg(m_model->rowCount())
                                   .arg(m_lastScanned)
                                   .arg(elapsedMs);
    if (truncated) {
        text += tr("（结果过多，仅显示前 %1 项，请细化条件）").arg(m_model->rowCount());
    }
    m_summaryLabel->setText(text);
}

void RecursiveFindDialog::onFailed(quint64 requestId, const QString &error)
{
    if (m_requestId != 0 && requestId != m_requestId) {
        return;
    }
    m_requestId = requestId;
    setRunning(false);
    m_summaryLabel->setText(tr("查找失败：%1").arg(error));
}

void RecursiveFindDialog::onDoubleClicked(const QModelIndex &index)
{
    if (!index.isValid() || !m_model) {
        return;
    }
    const domain::SearchResult result = m_model->resultAt(index.row());
    if (!result.absPath.isEmpty()) {
        emit openRequested(result.absPath);
    }
}

void RecursiveFindDialog::onContextMenu(const QPoint &pos)
{
    if (!m_table || !m_model) {
        return;
    }
    const QModelIndex index = m_table->indexAt(pos);
    if (!index.isValid()) {
        return;
    }
    m_table->selectRow(index.row());
    const domain::SearchResult result = m_model->resultAt(index.row());
    if (result.absPath.isEmpty()) {
        return;
    }
    QMenu menu(this);
    QAction *openAction = menu.addAction(tr("打开"));
    QAction *revealAction = menu.addAction(tr("打开所在位置"));
    menu.addSeparator();
    QAction *copyPathAction = menu.addAction(tr("复制路径"));
    QAction *chosen = menu.exec(m_table->viewport()->mapToGlobal(pos));
    if (chosen == openAction) {
        emit openRequested(result.absPath);
    } else if (chosen == revealAction) {
        emit revealRequested(result.absPath);
    } else if (chosen == copyPathAction) {
        QGuiApplication::clipboard()->setText(result.absPath);
    }
}

} // namespace ui
} // namespace miaolan
