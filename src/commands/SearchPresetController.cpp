#include "commands/SearchPresetController.h"

#include "services/settings/SettingsStore.h"

#include <QJsonArray>
#include <QJsonValue>

namespace miaolan {
namespace commands {
namespace {

const char *const kSavedKey = "search/saved";
const char *const kHistoryKey = "search/history";
constexpr int kMaxHistoryQueryLength = 512;

bool hasControlChar(const QString &text)
{
    for (const QChar ch : text) {
        const ushort code = ch.unicode();
        if (code < 0x20 || code == 0x7f) {
            return true;
        }
    }
    return false;
}

bool fail(QString *error, const QString &message)
{
    if (error) {
        *error = message;
    }
    return false;
}

QJsonArray presetsToJson(const QList<domain::SearchPreset> &presets)
{
    QJsonArray array;
    for (const domain::SearchPreset &preset : presets) {
        array.append(domain::searchPresetToJson(preset));
    }
    return array;
}

} // namespace

SearchPresetController::SearchPresetController(services::SettingsStore *settings, QObject *parent)
    : QObject(parent), m_settings(settings)
{
}

QStringList SearchPresetController::historyFromJson(const QJsonValue &value)
{
    QStringList result;
    if (!value.isArray()) {
        return result;
    }
    const QJsonArray array = value.toArray();
    for (const QJsonValue &item : array) {
        if (!item.isString()) {
            continue;
        }
        const QString text = item.toString().trimmed();
        if (text.isEmpty() || text.size() > kMaxHistoryQueryLength || hasControlChar(text)) {
            continue;
        }
        if (!result.contains(text)) {
            result.append(text);
        }
        if (result.size() >= kMaxHistory) {
            break;
        }
    }
    return result;
}

void SearchPresetController::load()
{
    m_presets.clear();
    m_history.clear();
    if (m_settings) {
        const QJsonValue savedValue = m_settings->value(QString::fromLatin1(kSavedKey));
        if (savedValue.isArray()) {
            const QJsonArray array = savedValue.toArray();
            for (const QJsonValue &item : array) {
                if (m_presets.size() >= kMaxPresets) {
                    break;
                }
                if (!item.isObject()) {
                    continue;
                }
                domain::SearchPreset preset;
                QString error;
                if (!domain::searchPresetFromJson(item.toObject(), &preset, &error)) {
                    continue;
                }
                if (containsPreset(preset.name)) {
                    continue;
                }
                m_presets.append(preset);
            }
        }
        m_history = historyFromJson(m_settings->value(QString::fromLatin1(kHistoryKey)));
    }
    emit presetsChanged();
    emit historyChanged();
}

bool SearchPresetController::containsPreset(const QString &name) const
{
    for (const domain::SearchPreset &preset : m_presets) {
        if (preset.name == name) {
            return true;
        }
    }
    return false;
}

bool SearchPresetController::persistPresets(const QList<domain::SearchPreset> &next,
                                            QString *error)
{
    if (!m_settings) {
        return fail(error, tr("配置不可用"));
    }
    const QJsonValue previousValue = m_settings->value(QString::fromLatin1(kSavedKey));
    const QList<domain::SearchPreset> previous = m_presets;
    m_presets = next;
    m_settings->setValue(QString::fromLatin1(kSavedKey), presetsToJson(m_presets));
    if (!m_settings->save(error)) {
        m_presets = previous;
        m_settings->setValue(QString::fromLatin1(kSavedKey), previousValue);
        return false;
    }
    emit presetsChanged();
    return true;
}

bool SearchPresetController::addPreset(const domain::SearchPreset &preset, QString *error)
{
    if (error) {
        error->clear();
    }
    domain::SearchPreset normalized;
    if (!domain::normalizeSearchPreset(preset, &normalized, error)) {
        return false;
    }
    if (containsPreset(normalized.name)) {
        return fail(error, tr("已存在同名搜索：%1").arg(normalized.name));
    }
    if (m_presets.size() >= kMaxPresets) {
        return fail(error, tr("最多保存 %1 个搜索条件").arg(kMaxPresets));
    }
    QList<domain::SearchPreset> next = m_presets;
    next.append(normalized);
    return persistPresets(next, error);
}

bool SearchPresetController::updatePreset(const QString &originalName,
                                          const domain::SearchPreset &preset, QString *error)
{
    if (error) {
        error->clear();
    }
    const QString key = originalName.trimmed();
    int index = -1;
    for (int i = 0; i < m_presets.size(); ++i) {
        if (m_presets.at(i).name == key) {
            index = i;
            break;
        }
    }
    if (index < 0) {
        return fail(error, tr("未找到已保存搜索：%1").arg(key));
    }
    domain::SearchPreset normalized;
    if (!domain::normalizeSearchPreset(preset, &normalized, error)) {
        return false;
    }
    if (normalized.name != key && containsPreset(normalized.name)) {
        return fail(error, tr("已存在同名搜索：%1").arg(normalized.name));
    }
    QList<domain::SearchPreset> next = m_presets;
    next[index] = normalized;
    return persistPresets(next, error);
}

bool SearchPresetController::removePreset(const QString &name, QString *error)
{
    if (error) {
        error->clear();
    }
    const QString key = name.trimmed();
    QList<domain::SearchPreset> next = m_presets;
    for (int i = 0; i < next.size(); ++i) {
        if (next.at(i).name == key) {
            next.removeAt(i);
            return persistPresets(next, error);
        }
    }
    return fail(error, tr("未找到已保存搜索：%1").arg(key));
}

bool SearchPresetController::persistHistory(const QStringList &next)
{
    if (!m_settings) {
        return false;
    }
    const QJsonValue previousValue = m_settings->value(QString::fromLatin1(kHistoryKey));
    const QStringList previous = m_history;
    m_history = next;
    m_settings->setValue(QString::fromLatin1(kHistoryKey), QJsonArray::fromStringList(m_history));
    if (!m_settings->save()) {
        m_history = previous;
        m_settings->setValue(QString::fromLatin1(kHistoryKey), previousValue);
        return false;
    }
    emit historyChanged();
    return true;
}

void SearchPresetController::recordHistory(const QString &query)
{
    const QString cleaned = query.trimmed();
    if (cleaned.isEmpty() || cleaned.size() > kMaxHistoryQueryLength || hasControlChar(cleaned)) {
        return;
    }
    QStringList next = m_history;
    next.removeAll(cleaned);
    next.prepend(cleaned);
    while (next.size() > kMaxHistory) {
        next.removeLast();
    }
    if (next == m_history) {
        return;
    }
    persistHistory(next);
}

void SearchPresetController::clearHistory()
{
    if (m_history.isEmpty()) {
        return;
    }
    persistHistory(QStringList());
}

} // namespace commands
} // namespace miaolan
