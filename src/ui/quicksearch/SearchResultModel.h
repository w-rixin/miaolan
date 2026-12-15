#pragma once

#include "domain/SearchModels.h"

#include <QAbstractTableModel>
#include <QStringList>
#include <QVector>

namespace miaolan {
namespace ui {

// 快速检索结果表模型：名称/路径/大小/修改时间/类型，支持列显隐与表头排序。
class SearchResultModel : public QAbstractTableModel
{
    Q_OBJECT

public:
    explicit SearchResultModel(QObject *parent = nullptr);

    void setResults(const QVector<domain::SearchResult> &results);
    void appendResults(const QVector<domain::SearchResult> &results);
    const QVector<domain::SearchResult> &results() const { return m_results; }

    void setColumns(const QStringList &keys);
    QStringList columns() const { return m_columns; }
    int columnIndex(const QString &key) const;
    static QStringList availableColumns();
    static QString columnTitle(const QString &key);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation,
                        int role = Qt::DisplayRole) const override;
    void sort(int column, Qt::SortOrder order = Qt::AscendingOrder) override;

    domain::SearchResult resultAt(int row) const;

private:
    QVector<domain::SearchResult> m_results;
    QStringList m_columns;
};

} // namespace ui
} // namespace miaolan
