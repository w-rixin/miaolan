#include "ui/quicksearch/QuickSearchPanel.h"

#include "commands/SearchPresetController.h"
#include "ui/widgets/TypeFilterCombo.h"

#include <QAction>
#include <QComboBox>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QStringList>
#include <QTimer>
#include <QToolButton>

namespace miaolan {
namespace ui {
namespace {

QString querySummary(const domain::SearchPreset &preset)
{
    QStringList parts;
    if (!preset.query.isEmpty()) {
        parts.append(QStringLiteral("关键词：%1").arg(preset.query));
    }
    if (!preset.typeCategory.isEmpty()) {
        parts.append(QStringLiteral("类型：%1").arg(preset.typeCategory));
    }
    if (!preset.sizeCode.isEmpty()) {
        parts.append(QStringLiteral("大小：%1").arg(preset.sizeCode));
    }
    if (!preset.timeCode.isEmpty()) {
        parts.append(QStringLiteral("时间：%1").arg(preset.timeCode));
    }
    if (!preset.pathPrefix.isEmpty()) {
        parts.append(QStringLiteral("范围：%1").arg(preset.pathPrefix));
    }
    return parts.join(QStringLiteral("；"));
}

} // namespace

void QuickSearchPanel::setScopePrefix(const QString &path)
{
    const QString prefix = path.trimmed();
    if (m_pathPrefix == prefix) {
        updateScopeLabel();
        return;
    }
    m_pathPrefix = prefix;
    updateScopeLabel();
    if (m_initialSearchDone) {
        runSearch();
    }
}

void QuickSearchPanel::onClearScope()
{
    setScopePrefix(QString());
}

void QuickSearchPanel::updateScopeLabel()
{
    if (!m_scopeLabel || !m_clearScopeButton) {
        return;
    }
    const bool active = !m_pathPrefix.isEmpty();
    m_scopeLabel->setText(tr("范围：%1").arg(m_pathPrefix));
    m_scopeLabel->setToolTip(m_pathPrefix);
    m_scopeLabel->setVisible(active);
    m_clearScopeButton->setVisible(active);
}

void QuickSearchPanel::onSaveSearchClicked()
{
    if (!m_presets) {
        return;
    }
    const QString defaultName = m_searchEdit->text().trimmed().left(40);
    bool accepted = false;
    const QString name = QInputDialog::getText(this, tr("保存搜索"), tr("搜索名称："),
                                               QLineEdit::Normal, defaultName, &accepted);
    if (!accepted) {
        return;
    }
    domain::SearchPreset preset;
    preset.name = name;
    preset.query = m_searchEdit->text().trimmed();
    preset.typeCategory = currentTypeFilter(m_typeCombo);
    preset.sizeCode = m_sizeCombo ? m_sizeCombo->currentData().toString() : QString();
    preset.timeCode = m_timeCombo ? m_timeCombo->currentData().toString() : QString();
    preset.pathPrefix = m_pathPrefix;
    QString error;
    if (!m_presets->addPreset(preset, &error)) {
        QMessageBox::warning(this, tr("保存搜索失败"),
                             error.isEmpty() ? tr("无法保存搜索条件") : error);
        return;
    }
    QMessageBox::information(this, tr("保存搜索"),
                             tr("已保存搜索：%1").arg(preset.name.trimmed()));
}

void QuickSearchPanel::applyPreset(const domain::SearchPreset &preset)
{
    const QSignalBlocker blockSearch(m_searchEdit);
    const QSignalBlocker blockType(m_typeCombo);
    const QSignalBlocker blockSize(m_sizeCombo);
    const QSignalBlocker blockTime(m_timeCombo);
    m_searchEdit->setText(preset.query);
    const int typeIndex = m_typeCombo->findData(preset.typeCategory);
    m_typeCombo->setCurrentIndex(typeIndex >= 0 ? typeIndex : 0);
    const int sizeIndex = m_sizeCombo->findData(preset.sizeCode);
    m_sizeCombo->setCurrentIndex(sizeIndex >= 0 ? sizeIndex : 0);
    const int timeIndex = m_timeCombo->findData(preset.timeCode);
    m_timeCombo->setCurrentIndex(timeIndex >= 0 ? timeIndex : 0);
    m_pathPrefix = preset.pathPrefix;
    updateScopeLabel();
    if (m_debounce) {
        m_debounce->stop();
    }
    if (m_presets && !preset.query.isEmpty()) {
        m_presets->recordHistory(preset.query);
    }
    runSearch();
}

void QuickSearchPanel::onSavedMenuAboutToShow()
{
    if (!m_savedButton || !m_savedButton->menu()) {
        return;
    }
    QMenu *menu = m_savedButton->menu();
    menu->clear();
    if (!m_presets) {
        return;
    }
    const QList<domain::SearchPreset> presets = m_presets->presets();
    if (presets.isEmpty()) {
        QAction *empty = menu->addAction(tr("（暂无已保存搜索）"));
        empty->setEnabled(false);
        return;
    }
    for (const domain::SearchPreset &preset : presets) {
        QAction *action = menu->addAction(preset.name);
        action->setToolTip(querySummary(preset));
        connect(action, &QAction::triggered, this, [this, preset]() { applyPreset(preset); });
    }
    menu->addSeparator();
    QMenu *removeMenu = menu->addMenu(tr("删除已保存搜索"));
    for (int index = 0; index < presets.size(); ++index) {
        const QString name = presets.at(index).name;
        QAction *removeAction = removeMenu->addAction(name);
        connect(removeAction, &QAction::triggered, this, [this, name]() {
            if (!m_presets) {
                return;
            }
            QString error;
            if (!m_presets->removePreset(name, &error)) {
                QMessageBox::warning(this, tr("删除失败"), error);
            }
        });
    }
}

void QuickSearchPanel::onHistoryMenuAboutToShow()
{
    if (!m_historyButton || !m_historyButton->menu()) {
        return;
    }
    QMenu *menu = m_historyButton->menu();
    menu->clear();
    if (!m_presets) {
        return;
    }
    const QStringList history = m_presets->history();
    if (history.isEmpty()) {
        QAction *empty = menu->addAction(tr("（暂无搜索历史）"));
        empty->setEnabled(false);
        return;
    }
    for (const QString &query : history) {
        QAction *action = menu->addAction(query);
        connect(action, &QAction::triggered, this, [this, query]() {
            const QSignalBlocker blocker(m_searchEdit);
            m_searchEdit->setText(query);
            if (m_debounce) {
                m_debounce->stop();
            }
            if (m_presets) {
                m_presets->recordHistory(query);
            }
            runSearch();
        });
    }
    menu->addSeparator();
    QAction *clearAction = menu->addAction(tr("清空搜索历史"));
    connect(clearAction, &QAction::triggered, this, [this]() {
        if (m_presets) {
            m_presets->clearHistory();
        }
    });
}

} // namespace ui
} // namespace miaolan
