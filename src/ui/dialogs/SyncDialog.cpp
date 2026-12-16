#include "ui/dialogs/SyncDialog.h"

#include "commands/SyncController.h"
#include "infra/FormatUtils.h"

#include <QAbstractItemView>
#include <QCheckBox>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QVBoxLayout>

namespace miaolan {
namespace ui {
namespace {

constexpr int kPathColumn = 0;
constexpr int kDiffColumn = 1;
constexpr int kLeftColumn = 2;
constexpr int kRightColumn = 3;
constexpr int kActionColumn = 4;

} // namespace

SyncDialog::SyncDialog(commands::SyncController *controller, const QString &leftRoot,
                       const QString &rightRoot, QWidget *parent)
    : QDialog(parent), m_controller(controller)
{
    setWindowTitle(tr("双栏目录比较与同步"));
    resize(1020, 640);

    auto *root = new QVBoxLayout(this);
    auto *hint = new QLabel(
        tr("比较左右两个目录的差异，仅对勾选的动作执行同步；默认按「仅一侧复制、两侧取较新」建议，"
           "可逐项改向或不处理。同步会覆盖目标中的同名文件，建议先保存计划核对。"),
        this);
    hint->setWordWrap(true);
    root->addWidget(hint);

    auto *leftRow = new QHBoxLayout();
    leftRow->addWidget(new QLabel(tr("左目录"), this));
    m_leftEdit = new QLineEdit(leftRoot, this);
    leftRow->addWidget(m_leftEdit, 1);
    auto *leftBrowse = new QPushButton(tr("浏览…"), this);
    leftRow->addWidget(leftBrowse);
    root->addLayout(leftRow);
    connect(leftBrowse, &QPushButton::clicked, this, &SyncDialog::onBrowseLeft);

    auto *rightRow = new QHBoxLayout();
    rightRow->addWidget(new QLabel(tr("右目录"), this));
    m_rightEdit = new QLineEdit(rightRoot, this);
    rightRow->addWidget(m_rightEdit, 1);
    auto *rightBrowse = new QPushButton(tr("浏览…"), this);
    rightRow->addWidget(rightBrowse);
    root->addLayout(rightRow);
    connect(rightBrowse, &QPushButton::clicked, this, &SyncDialog::onBrowseRight);

    auto *optionsRow = new QHBoxLayout();
    m_recursiveCheck = new QCheckBox(tr("递归比较子目录"), this);
    m_recursiveCheck->setChecked(true);
    optionsRow->addWidget(m_recursiveCheck);
    m_hiddenCheck = new QCheckBox(tr("包含隐藏项"), this);
    optionsRow->addWidget(m_hiddenCheck);
    m_onlyDiffCheck = new QCheckBox(tr("仅显示差异"), this);
    m_onlyDiffCheck->setChecked(true);
    optionsRow->addWidget(m_onlyDiffCheck);
    optionsRow->addStretch(1);
    auto *compareButton = new QPushButton(tr("比较"), this);
    compareButton->setDefault(true);
    optionsRow->addWidget(compareButton);
    root->addLayout(optionsRow);
    connect(compareButton, &QPushButton::clicked, this, &SyncDialog::onCompare);
    connect(m_onlyDiffCheck, &QCheckBox::toggled, this, [this](bool) { fillTable(); });

    auto *actionsRow = new QHBoxLayout();
    m_copyRightButton = new QPushButton(tr("左 → 右"), this);
    m_copyLeftButton = new QPushButton(tr("右 → 左"), this);
    m_noneButton = new QPushButton(tr("不处理"), this);
    actionsRow->addWidget(m_copyRightButton);
    actionsRow->addWidget(m_copyLeftButton);
    actionsRow->addWidget(m_noneButton);
    actionsRow->addStretch(1);
    m_savePlanButton = new QPushButton(tr("保存计划…"), this);
    auto *loadPlanButton = new QPushButton(tr("导入计划…"), this);
    m_executeButton = new QPushButton(tr("开始同步"), this);
    actionsRow->addWidget(m_savePlanButton);
    actionsRow->addWidget(loadPlanButton);
    actionsRow->addWidget(m_executeButton);
    root->addLayout(actionsRow);
    connect(m_copyRightButton, &QPushButton::clicked, this, &SyncDialog::onSetCopyRight);
    connect(m_copyLeftButton, &QPushButton::clicked, this, &SyncDialog::onSetCopyLeft);
    connect(m_noneButton, &QPushButton::clicked, this, &SyncDialog::onSetNone);
    connect(m_savePlanButton, &QPushButton::clicked, this, &SyncDialog::onSavePlan);
    connect(loadPlanButton, &QPushButton::clicked, this, &SyncDialog::onLoadPlan);
    connect(m_executeButton, &QPushButton::clicked, this, &SyncDialog::onExecute);

    m_tree = new QTreeWidget(this);
    m_tree->setColumnCount(5);
    m_tree->setHeaderLabels(
        QStringList{tr("相对路径"), tr("状态"), tr("左侧"), tr("右侧"), tr("动作")});
    m_tree->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_tree->setRootIsDecorated(false);
    m_tree->setAlternatingRowColors(true);
    m_tree->header()->setSectionResizeMode(kPathColumn, QHeaderView::Stretch);
    m_tree->header()->setSectionResizeMode(kDiffColumn, QHeaderView::ResizeToContents);
    m_tree->header()->setSectionResizeMode(kLeftColumn, QHeaderView::ResizeToContents);
    m_tree->header()->setSectionResizeMode(kRightColumn, QHeaderView::ResizeToContents);
    m_tree->header()->setSectionResizeMode(kActionColumn, QHeaderView::ResizeToContents);
    root->addWidget(m_tree, 1);

    auto *footer = new QHBoxLayout();
    m_summaryLabel = new QLabel(this);
    footer->addWidget(m_summaryLabel, 1);
    auto *closeButton = new QPushButton(tr("关闭"), this);
    footer->addWidget(closeButton);
    root->addLayout(footer);
    connect(closeButton, &QPushButton::clicked, this, &QDialog::reject);

    if (m_controller) {
        connect(m_controller, &commands::SyncController::compareChanged, this,
                &SyncDialog::onRefresh);
        connect(m_controller, &commands::SyncController::actionsChanged, this,
                &SyncDialog::onRefresh);
    }
    updateSummary();
    if (m_controller && !leftRoot.isEmpty() && !rightRoot.isEmpty()) {
        onCompare();
    }
}

} // namespace ui
} // namespace miaolan
