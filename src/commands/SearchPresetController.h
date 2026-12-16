#pragma once

#include "domain/SearchPreset.h"

#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

class QJsonValue;

namespace miaolan {
namespace services {
class SettingsStore;
}

namespace commands {

// 已保存搜索与最近搜索历史：读写 settings.json 的 search/saved 与 search/history 键。
// 写入失败时回滚内存与设置根对象；载入时忽略损坏项、重复名称与非数组配置。
class SearchPresetController : public QObject
{
    Q_OBJECT

public:
    explicit SearchPresetController(services::SettingsStore *settings, QObject *parent = nullptr);

    static constexpr int kMaxPresets = 50;
    static constexpr int kMaxHistory = 20;

    void load();

    const QList<domain::SearchPreset> &presets() const { return m_presets; }
    const QStringList &history() const { return m_history; }
    bool containsPreset(const QString &name) const;

    bool addPreset(const domain::SearchPreset &preset, QString *error = nullptr);
    bool updatePreset(const QString &originalName, const domain::SearchPreset &preset,
                      QString *error = nullptr);
    bool removePreset(const QString &name, QString *error = nullptr);

    void recordHistory(const QString &query);
    void clearHistory();

signals:
    void presetsChanged();
    void historyChanged();

private:
    bool persistPresets(const QList<domain::SearchPreset> &next, QString *error);
    bool persistHistory(const QStringList &next);
    static QStringList historyFromJson(const QJsonValue &value);

    services::SettingsStore *m_settings = nullptr;
    QList<domain::SearchPreset> m_presets;
    QStringList m_history;
};

} // namespace commands
} // namespace miaolan
