#pragma once

#include "domain/ColumnEntry.h"

#include <QList>
#include <QModelIndex>
#include <QString>
#include <QWidget>

#include <functional>

class QHBoxLayout;
class QListView;
class QScrollArea;
class QShowEvent;

namespace miaolan {
namespace ui {

// 分栏视图（Miller columns）：一列列向右逐级展开子目录。
// 数据由外部注入 provider（命令层），UI 不直接做文件 IO；点击目录向右展开新列，
// 点击文件通过 fileActivated 信号交给上层打开，双击目录通过 directoryActivated 进入。
class MillerView : public QWidget
{
    Q_OBJECT

public:
    using EntryProvider = std::function<QList<domain::ColumnEntry>(const QString &)>;

    explicit MillerView(QWidget *parent = nullptr);

    void setEntryProvider(EntryProvider provider);
    // 从 root 目录重建首列；root 为完整路径（本地或 archive: 伪路径）。
    void setRootPath(const QString &root);
    QString rootPath() const { return m_root; }
    void clear();

signals:
    void fileActivated(const QString &path);
    void directoryActivated(const QString &path);

protected:
    void showEvent(QShowEvent *event) override;

private slots:
    void onColumnClicked(const QModelIndex &index);
    void onColumnDoubleClicked(const QModelIndex &index);

private:
    void ensureColumns();
    void appendColumn(const QString &path);
    void scrollToEnd();

    EntryProvider m_provider;
    QString m_root;
    QScrollArea *m_scroll = nullptr;
    QWidget *m_columnsHost = nullptr;
    QHBoxLayout *m_columnsLayout = nullptr;
    bool m_pendingEnsure = false;
};

} // namespace ui
} // namespace miaolan
