#pragma once

#include "domain/PreviewData.h"
#include "domain/SearchModels.h"
#include "domain/SearchPreset.h"

#include <QVector>
#include <QWidget>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QModelIndex;
class QPoint;
class QPushButton;
class QShowEvent;
class QSplitter;
class QTableView;
class QTimer;
class QToolButton;

namespace miaolan {
namespace commands {
class QuickSearchController;
class SearchPresetController;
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
    QuickSearchPanel(commands::QuickSearchController *controller,
                     commands::SearchPresetController *presets, QWidget *parent = nullptr);

    void focusSearch();
    void showIndexSettings();
    void showColumnsMenu();
    // 限定检索范围到指定目录（空串清除范围），立即按当前条件重搜。
    void setScopePrefix(const QString &path);
    QString scopePrefix() const { return m_pathPrefix; }

signals:
    void backRequested();
    void openRequested(const QString &absPath);
    void revealRequested(const QString &absPath);

protected:
    void showEvent(QShowEvent *event) override;
    void applyInitialSplitterSizes();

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
    void onSaveSearchClicked();
    void onSavedMenuAboutToShow();
    void onHistoryMenuAboutToShow();
    void onClearScope();

private:
    void buildUi();
    void connectSignals();
    void updateSummary();
    domain::FilterSpec buildFilter() const;
    domain::SearchResult currentResult() const;
    void updateScopeLabel();
    void applyPreset(const domain::SearchPreset &preset);

    commands::QuickSearchController *m_controller = nullptr;
    commands::SearchPresetController *m_presets = nullptr;
    QPushButton *m_backButton = nullptr;
    QPushButton *m_settingsButton = nullptr;
    QLineEdit *m_searchEdit = nullptr;
    QComboBox *m_typeCombo = nullptr;
    QComboBox *m_locationCombo = nullptr;
    QComboBox *m_sizeCombo = nullptr;
    QComboBox *m_timeCombo = nullptr;
    QCheckBox *m_contentCheck = nullptr;
    QPushButton *m_clearFilterButton = nullptr;
    QPushButton *m_columnsButton = nullptr;
    QPushButton *m_saveSearchButton = nullptr;
    QToolButton *m_savedButton = nullptr;
    QToolButton *m_historyButton = nullptr;
    QLabel *m_scopeLabel = nullptr;
    QPushButton *m_clearScopeButton = nullptr;
    QString m_pathPrefix;
    QSplitter *m_splitter = nullptr;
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
