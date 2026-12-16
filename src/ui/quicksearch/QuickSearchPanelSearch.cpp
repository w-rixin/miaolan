#include "ui/quicksearch/QuickSearchPanel.h"

#include "commands/QuickSearchController.h"
#include "ui/preview/PreviewPanel.h"
#include "ui/quicksearch/SearchResultModel.h"
#include "ui/widgets/TypeFilterCombo.h"

#include <QAction>
#include <QClipboard>
#include <QCheckBox>
#include <QComboBox>
#include <QDate>
#include <QDateTime>
#include <QGuiApplication>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QSignalBlocker>
#include <QTableView>
#include <QTime>
#include <QTimer>
#include <QVariant>

namespace miaolan {
namespace ui {

domain::FilterSpec QuickSearchPanel::buildFilter() const
{
    domain::FilterSpec filter;
    filter.pathPrefix = m_pathPrefix;
    if (m_typeCombo) {
        filter.typeCategory = currentTypeFilter(m_typeCombo);
    }
    if (m_locationCombo) {
        const QString location = m_locationCombo->currentData().toString();
        if (location == QStringLiteral("local")) {
            filter.filterSourceType = true;
            filter.sourceType = domain::SourceType::Local;
        } else if (location == QStringLiteral("remote")) {
            filter.filterSourceType = true;
            filter.sourceType = domain::SourceType::Ftp;
        }
    }
    if (m_sizeCombo) {
        const QString code = m_sizeCombo->currentData().toString();
        if (!code.isEmpty()) {
            const QStringList parts = code.split(QLatin1Char(','));
            if (parts.size() == 2) {
                if (!parts.at(0).isEmpty()) {
                    filter.minSize = parts.at(0).toLongLong();
                }
                if (!parts.at(1).isEmpty()) {
                    filter.maxSize = parts.at(1).toLongLong();
                }
            }
        }
    }
    if (m_timeCombo) {
        const QString code = m_timeCombo->currentData().toString();
        if (code == QStringLiteral("today")) {
            filter.minMtime =
                QDateTime(QDate::currentDate(), QTime(0, 0, 0)).toSecsSinceEpoch();
        } else if (!code.isEmpty()) {
            filter.minMtime = QDateTime::currentSecsSinceEpoch() - code.toLongLong();
        }
    }
    if (m_contentCheck) {
        filter.searchContent = m_contentCheck->isChecked();
    }
    return filter;
}

void QuickSearchPanel::onQueryChanged()
{
    if (m_debounce) {
        m_debounce->start();
    }
}

void QuickSearchPanel::onDebounceTimeout()
{
    runSearch();
}

void QuickSearchPanel::onFilterChanged()
{
    runSearch();
}

void QuickSearchPanel::onClearFilters()
{
    const QSignalBlocker blockType(m_typeCombo);
    const QSignalBlocker blockLocation(m_locationCombo);
    const QSignalBlocker blockSize(m_sizeCombo);
    const QSignalBlocker blockTime(m_timeCombo);
    const QSignalBlocker blockContent(m_contentCheck);
    m_typeCombo->setCurrentIndex(0);
    if (m_locationCombo) {
        m_locationCombo->setCurrentIndex(0);
    }
    m_sizeCombo->setCurrentIndex(0);
    m_timeCombo->setCurrentIndex(0);
    if (m_contentCheck) {
        m_contentCheck->setChecked(false);
    }
    runSearch();
}

void QuickSearchPanel::runSearch()
{
    if (!m_controller) {
        return;
    }
    m_searching = true;
    updateSummary();
    m_controller->search(m_searchEdit ? m_searchEdit->text() : QString(), buildFilter());
}

void QuickSearchPanel::onSearchStarted()
{
    m_searching = true;
    updateSummary();
}

void QuickSearchPanel::onResultsChanged(const QVector<domain::SearchResult> &results,
                                        bool truncated, qint64 elapsedMs)
{
    m_searching = false;
    m_hasSearched = true;
    m_truncated = truncated;
    m_elapsedMs = elapsedMs;
    if (m_model) {
        m_model->setResults(results);
        if (m_table) {
            const QHeaderView *header = m_table->horizontalHeader();
            if (header && header->sortIndicatorSection() >= 0) {
                m_model->sort(header->sortIndicatorSection(), header->sortIndicatorOrder());
            }
            if (m_model->rowCount() > 0) {
                m_table->selectRow(0);
                m_table->setCurrentIndex(m_model->index(0, 0));
            }
        }
    }
    if (results.isEmpty() && m_controller) {
        m_controller->clearPreview();
    }
    updateSummary();
}

void QuickSearchPanel::onStatusChanged(const QString &status)
{
    Q_UNUSED(status);
    updateSummary();
}

void QuickSearchPanel::onIndexChanged()
{
    if (m_refreshTimer) {
        m_refreshTimer->start();
    }
}

void QuickSearchPanel::onPreviewChanged(const domain::PreviewData &preview)
{
    if (!m_previewPanel) {
        return;
    }
    if (preview.kind == domain::PreviewKind::Empty && preview.title.isEmpty()) {
        m_previewPanel->clear();
    } else {
        m_previewPanel->setPreview(preview);
    }
}

void QuickSearchPanel::onCurrentRowChanged(const QModelIndex &current, const QModelIndex &previous)
{
    Q_UNUSED(previous);
    if (!m_controller) {
        return;
    }
    if (!current.isValid()) {
        m_controller->clearPreview();
        return;
    }
    domain::SearchResult result;
    if (m_model) {
        result = m_model->resultAt(current.row());
    }
    if (result.absPath.isEmpty()) {
        m_controller->clearPreview();
    } else {
        m_controller->previewPath(result.absPath);
    }
}

void QuickSearchPanel::onActivated(const QModelIndex &index)
{
    if (!index.isValid() || !m_model) {
        return;
    }
    const domain::SearchResult result = m_model->resultAt(index.row());
    if (!result.absPath.isEmpty()) {
        emit openRequested(result.absPath);
    }
}

void QuickSearchPanel::onContextMenuRequested(const QPoint &pos)
{
    if (!m_table || !m_model) {
        return;
    }
    const QModelIndex index = m_table->indexAt(pos);
    if (!index.isValid()) {
        return;
    }
    m_table->selectRow(index.row());
    m_table->setCurrentIndex(m_model->index(index.row(), 0));
    const domain::SearchResult result = m_model->resultAt(index.row());
    if (result.absPath.isEmpty()) {
        return;
    }

    QMenu menu(this);
    QAction *openAction = menu.addAction(tr("打开"));
    QAction *revealAction = menu.addAction(tr("打开所在位置"));
    menu.addSeparator();
    QAction *copyPathAction = menu.addAction(tr("复制路径"));
    QAction *copyNameAction = menu.addAction(tr("复制名称"));
    QAction *chosen = menu.exec(m_table->viewport()->mapToGlobal(pos));
    if (chosen == openAction) {
        emit openRequested(result.absPath);
    } else if (chosen == revealAction) {
        emit revealRequested(result.absPath);
    } else if (chosen == copyPathAction) {
        QGuiApplication::clipboard()->setText(result.absPath);
    } else if (chosen == copyNameAction) {
        QGuiApplication::clipboard()->setText(result.name);
    }
}

domain::SearchResult QuickSearchPanel::currentResult() const
{
    if (!m_model || !m_table) {
        return domain::SearchResult();
    }
    const QModelIndex index = m_table->currentIndex();
    if (!index.isValid()) {
        return domain::SearchResult();
    }
    return m_model->resultAt(index.row());
}

void QuickSearchPanel::updateSummary()
{
    if (!m_summaryLabel) {
        return;
    }
    if (m_searching) {
        m_summaryLabel->setText(tr("搜索中…"));
    } else if (m_model && m_model->rowCount() > 0) {
        QString text = tr("共 %1 项 · 耗时 %2 ms").arg(m_model->rowCount()).arg(m_elapsedMs);
        if (m_truncated) {
            text += tr("（结果过多，仅显示前 %1 项，请细化条件）")
                        .arg(commands::QuickSearchController::kResultLimit);
        }
        m_summaryLabel->setText(text);
    } else if (m_hasSearched) {
        m_summaryLabel->setText(tr("没有匹配的结果"));
    } else {
        m_summaryLabel->setText(tr("输入关键词开始检索"));
    }
    if (m_indexLabel) {
        const QString status = m_controller ? m_controller->status() : QString();
        m_indexLabel->setText(status.isEmpty() ? tr("索引准备中…") : status);
    }
}

} // namespace ui
} // namespace miaolan
