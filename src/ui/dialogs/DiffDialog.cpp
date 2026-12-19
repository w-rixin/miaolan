#include "ui/dialogs/DiffDialog.h"

#include "domain/TextDiff.h"
#include "infra/PathUtils.h"

#include <QAbstractItemView>
#include <QColor>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QLabel>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

namespace miaolan {
namespace ui {

DiffDialog::DiffDialog(const QString &leftPath, const QString &rightPath,
                       const QStringList &leftLines, const QStringList &rightLines, QWidget *parent)
    : QDialog(parent),
      m_leftPath(leftPath),
      m_rightPath(rightPath),
      m_leftLines(leftLines),
      m_rightLines(rightLines)
{
    setWindowTitle(tr("文件对比"));
    setModal(true);
    resize(900, 560);

    auto *root = new QVBoxLayout(this);
    const QVector<domain::DiffLine> lines = domain::diffLines(m_leftLines, m_rightLines);
    const domain::DiffStats stats = domain::diffStats(lines);
    auto *summary = new QLabel(tr("相同 %1 行，仅左侧 %2 行，仅右侧 %3 行")
                                   .arg(stats.equal)
                                   .arg(stats.leftOnly)
                                   .arg(stats.rightOnly),
                               this);
    summary->setWordWrap(true);
    root->addWidget(summary);

    auto *table = new QTableWidget(this);
    table->setColumnCount(4);
    table->setHorizontalHeaderLabels(QStringList() << tr("左") << displayName(m_leftPath)
                                                   << tr("右") << displayName(m_rightPath));
    table->horizontalHeader()->setStretchLastSection(true);
    table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setAlternatingRowColors(false);
    table->verticalHeader()->setVisible(false);
    root->addWidget(table, 1);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, Qt::Horizontal, this);
    root->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    table->setRowCount(lines.size());
    const QColor onlyLeftColor(0xff, 0xeb, 0xeb);
    const QColor onlyRightColor(0xeb, 0xf7, 0xeb);
    for (int row = 0; row < lines.size(); ++row) {
        const domain::DiffLine &line = lines.at(row);
        const QString leftNo = line.leftNumber > 0 ? QString::number(line.leftNumber) : QString();
        const QString rightNo =
            line.rightNumber > 0 ? QString::number(line.rightNumber) : QString();
        const QString leftText =
            line.kind == domain::DiffKind::RightOnly ? QString() : line.text;
        const QString rightText =
            line.kind == domain::DiffKind::LeftOnly ? QString() : line.text;

        auto *leftNoItem = new QTableWidgetItem(leftNo);
        auto *leftTextItem = new QTableWidgetItem(leftText);
        auto *rightNoItem = new QTableWidgetItem(rightNo);
        auto *rightTextItem = new QTableWidgetItem(rightText);
        table->setItem(row, 0, leftNoItem);
        table->setItem(row, 1, leftTextItem);
        table->setItem(row, 2, rightNoItem);
        table->setItem(row, 3, rightTextItem);

        if (line.kind == domain::DiffKind::LeftOnly) {
            leftTextItem->setBackground(onlyLeftColor);
            rightTextItem->setBackground(onlyLeftColor);
        } else if (line.kind == domain::DiffKind::RightOnly) {
            leftTextItem->setBackground(onlyRightColor);
            rightTextItem->setBackground(onlyRightColor);
        }
    }
}

QString DiffDialog::displayName(const QString &path)
{
    const QString name = path::displayName(path);
    return name.isEmpty() ? path : name;
}

} // namespace ui
} // namespace miaolan
