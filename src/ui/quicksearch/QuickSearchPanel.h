#pragma once

#include "domain/PreviewData.h"
#include "domain/SearchModels.h"

#include <QVector>
#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;
class QModelIndex;
class QPoint;
class QPushButton;
class QShowEvent;
class QTableView;
class QTimer;

namespace miaolan {
namespace commands {
class QuickSearchController;
}
namespace ui {

class PreviewPanel;
class SearchResultModel;

// 快速检索页（移植秒搜交互）：搜索框（120ms 防抖）+ 类型/大小/时间筛选 + 结果表 + 预览 + 底栏。
// 结果表双击/回车请求打开，右键可「打开所在位置」；索引维护入口为「索引设置…」对话框。
class QuickSearchPanel : public QWidget
{
    Q_OBJECT

public:
    explicit QuickSearchPanel(commands::QuickSearchController *controller,
                              QWidget *parent = nullptr);

    void focusSearch();
    void showIndexSettings();
    void showColumnsMenu();

signals:
    void backRequested();
    void openRequested(const QString &absPath);
    void revealRequested(const QString &absPath);

protected:
    void showEvent(QShowEvent *event) override;

private slots:
    void onQueryChanged();
    void onDebounceTimeout();
    void runSearch();
    void onFilterChanged();
    void onClearFilters();
    void onSearchStarted();
    void onResultsChanged(const QVector<miaolan::domain::SearchResult> &results, bool truncated,
                          qint64 elapsedMs);
    void onStatusChanged(const QString &status);
    void onIndexChanged();
    void onPreviewChanged(const miaolan::domain::PreviewData &preview);
    void onCurrentRowChanged(const QModelIndex &current, const QModelIndex &previous);
    void onActivated(const QModelIndex &index);
    void onContextMenuRequested(const QPoint &pos);

private:
    void buildUi();
    void connectSignals();
    void updateSummary();
    domain::FilterSpec buildFilter() const;
    domain::SearchResult currentResult() const;

    commands::QuickSearchController *m_controller = nullptr;
    QPushButton *m_backButton = nullptr;
    QPushButton *m_settingsButton = nullptr;
    QLineEdit *m_searchEdit = nullptr;
    QComboBox *m_typeCombo = nullptr;
    QComboBox *m_sizeCombo = nullptr;
    QComboBox *m_timeCombo = nullptr;
    QPushButton *m_clearFilterButton = nullptr;
    QPushButton *m_columnsButton = nullptr;
    QTableView *m_table = nullptr;
    SearchResultModel *m_model = nullptr;
    PreviewPanel *m_previewPanel = nullptr;
    QLabel *m_summaryLabel = nullptr;
    QLabel *m_indexLabel = nullptr;
    QTimer *m_debounce = nullptr;
    QTimer *m_refreshTimer = nullptr;
    bool m_initialSearchDone = false;
    bool m_hasSearched = false;
    bool m_searching = false;
    bool m_truncated = false;
    qint64 m_elapsedMs = 0;
};

} // namespace ui
} // namespace miaolan
