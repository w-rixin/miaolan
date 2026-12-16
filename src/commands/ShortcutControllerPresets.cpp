#include "commands/ShortcutController.h"

#include "commands/CommandRegistry.h"
#include "commands/ShortcutPresets.h"
#include "services/settings/SettingsStore.h"

#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QSaveFile>
#include <QSet>

namespace miaolan {
namespace commands {
namespace {

const QString kShortcutsKey = QStringLiteral("shortcuts");
const QString kSchemeKey = QStringLiteral("shortcutScheme");
const QString kSchemesKey = QStringLiteral("shortcutSchemes");

bool isValidSequence(const QKeySequence &sequence)
{
    for (int i = 0; i < sequence.count(); ++i) {
        if (sequence[i] == Qt::Key_unknown) {
            return false;
        }
    }
    return true;
}

// 校验覆盖表与命令默认值合成的最终键位是否冲突、是否可解析。
bool validateOverrides(const CommandRegistry &registry, const QJsonObject &overrides,
                       QString *error)
{
    const QStringList ids = registry.commandIds();
    QHash<QString, QKeySequence> effective;
    for (const QString &id : ids) {
        effective.insert(id, registry.defaultShortcut(id));
    }
    for (auto it = overrides.constBegin(); it != overrides.constEnd(); ++it) {
        if (!effective.contains(it.key()) || !it.value().isString()) {
            continue; // 未注册命令与非字符串值忽略，与 applyShortcutOverrides 一致
        }
        const QString text = it.value().toString();
        QKeySequence sequence;
        if (!text.isEmpty()) {
            sequence = QKeySequence::fromString(text, QKeySequence::PortableText);
            if (!isValidSequence(sequence)) {
                if (error) {
                    *error = QStringLiteral("快捷键配置包含无法解析的按键：%1（%2）")
                                 .arg(text, registry.title(it.key()));
                }
                return false;
            }
        }
        effective.insert(it.key(), sequence);
    }

    QHash<QString, QString> owners; // PortableText -> 命令 ID
    for (const QString &id : ids) {
        const QKeySequence sequence = effective.value(id);
        if (sequence.isEmpty()) {
            continue;
        }
        const QString text = sequence.toString(QKeySequence::PortableText);
        const auto owner = owners.constFind(text);
        if (owner != owners.constEnd() && owner.value() != id) {
            if (error) {
                *error = QStringLiteral("快捷键 %1 被「%2」与「%3」同时占用")
                             .arg(sequence.toString(QKeySequence::NativeText),
                                  registry.title(owner.value()), registry.title(id));
            }
            return false;
        }
        owners.insert(text, id);
    }
    return true;
}

} // namespace

QVector<ShortcutPreset> ShortcutController::presets() const
{
    QVector<ShortcutPreset> all = builtinShortcutPresets();
    QSet<QString> ids;
    for (const ShortcutPreset &preset : all) {
        ids.insert(preset.id);
    }
    if (!m_settings) {
        return all;
    }
    const QJsonArray array = m_settings->value(kSchemesKey).toArray();
    for (const QJsonValue &value : array) {
        const QJsonObject object = value.toObject();
        const QString id = object.value(QStringLiteral("id")).toString();
        const QString name = object.value(QStringLiteral("name")).toString().trimmed();
        if (id.isEmpty() || name.isEmpty() || ids.contains(id)) {
            continue;
        }
        ShortcutPreset preset;
        preset.id = id;
        preset.name = name;
        preset.description = object.value(QStringLiteral("description")).toString();
        preset.builtin = false;
        preset.overrides = object.value(QStringLiteral("overrides")).toObject();
        ids.insert(id);
        all.append(preset);
    }
    return all;
}

QString ShortcutController::activePresetId() const
{
    if (!m_settings) {
        return QString();
    }
    const QString id = m_settings->value(kSchemeKey).toString();
    if (id.isEmpty()) {
        return QString();
    }
    const QVector<ShortcutPreset> all = presets();
    for (const ShortcutPreset &preset : all) {
        if (preset.id == id) {
            return id;
        }
    }
    return QString();
}

bool ShortcutController::applyOverrides(const QJsonObject &overrides, const QString &schemeId,
                                        QString *error)
{
    if (!m_registry || !m_settings) {
        if (error) {
            *error = tr("配置不可用");
        }
        return false;
    }
    if (!validateOverrides(*m_registry, overrides, error)) {
        return false;
    }
    const QJsonObject previousOverrides = m_registry->shortcutOverrides();
    const QJsonValue previousScheme = m_settings->value(kSchemeKey);

    m_registry->clearAllShortcutOverrides();
    m_registry->applyShortcutOverrides(overrides);
    m_settings->setValue(kShortcutsKey, m_registry->shortcutOverrides());
    m_settings->setValue(kSchemeKey, schemeId);
    if (!m_settings->save(error)) {
        m_registry->clearAllShortcutOverrides();
        m_registry->applyShortcutOverrides(previousOverrides);
        m_settings->setValue(kShortcutsKey, previousOverrides);
        m_settings->setValue(kSchemeKey, previousScheme);
        return false;
    }
    return true;
}

bool ShortcutController::applyPreset(const QString &id, QString *error)
{
    const QVector<ShortcutPreset> all = presets();
    for (const ShortcutPreset &preset : all) {
        if (preset.id == id) {
            return applyOverrides(preset.overrides, preset.id, error);
        }
    }
    if (error) {
        *error = tr("未知快捷键方案：%1").arg(id);
    }
    return false;
}

bool ShortcutController::savePreset(const QString &name, QString *presetId, QString *error)
{
    if (!m_registry || !m_settings) {
        if (error) {
            *error = tr("配置不可用");
        }
        return false;
    }
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) {
        if (error) {
            *error = tr("方案名称不能为空");
        }
        return false;
    }
    const QVector<ShortcutPreset> all = presets();
    QSet<QString> used;
    for (const ShortcutPreset &preset : all) {
        if (preset.name.compare(trimmed, Qt::CaseInsensitive) == 0) {
            if (error) {
                *error = tr("已存在同名方案：%1").arg(trimmed);
            }
            return false;
        }
        used.insert(preset.id);
    }
    int next = 1;
    while (used.contains(QStringLiteral("user:%1").arg(next))) {
        ++next;
    }
    const QString id = QStringLiteral("user:%1").arg(next);

    QJsonObject entry;
    entry.insert(QStringLiteral("id"), id);
    entry.insert(QStringLiteral("name"), trimmed);
    entry.insert(QStringLiteral("overrides"), m_registry->shortcutOverrides());

    const QJsonValue previous = m_settings->value(kSchemesKey);
    QJsonArray array = previous.toArray();
    array.append(entry);
    m_settings->setValue(kSchemesKey, array);
    if (!m_settings->save(error)) {
        m_settings->setValue(kSchemesKey, previous);
        return false;
    }
    if (presetId) {
        *presetId = id;
    }
    return true;
}

bool ShortcutController::removePreset(const QString &id, QString *error)
{
    if (!m_registry || !m_settings) {
        if (error) {
            *error = tr("配置不可用");
        }
        return false;
    }
    if (findBuiltinShortcutPreset(id, nullptr)) {
        if (error) {
            *error = tr("内置方案不可删除");
        }
        return false;
    }
    const QJsonValue previousArray = m_settings->value(kSchemesKey);
    const QJsonArray array = previousArray.toArray();
    QJsonArray remaining;
    bool found = false;
    for (const QJsonValue &value : array) {
        if (value.toObject().value(QStringLiteral("id")).toString() == id) {
            found = true;
            continue;
        }
        remaining.append(value);
    }
    if (!found) {
        if (error) {
            *error = tr("未知快捷键方案：%1").arg(id);
        }
        return false;
    }
    const QJsonValue previousScheme = m_settings->value(kSchemeKey);
    m_settings->setValue(kSchemesKey, remaining);
    if (previousScheme.toString() == id) {
        m_settings->setValue(kSchemeKey, QString());
    }
    if (!m_settings->save(error)) {
        m_settings->setValue(kSchemesKey, previousArray);
        m_settings->setValue(kSchemeKey, previousScheme);
        return false;
    }
    return true;
}

bool ShortcutController::exportShortcuts(const QString &filePath, QString *error) const
{
    if (!m_registry) {
        if (error) {
            *error = tr("命令注册表不可用");
        }
        return false;
    }
    QJsonObject bundle;
    bundle.insert(QStringLiteral("format"), QStringLiteral("miaolan-shortcuts"));
    bundle.insert(QStringLiteral("version"), 1);
    bundle.insert(QStringLiteral("shortcuts"), m_registry->shortcutOverrides());

    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error) {
            *error = tr("无法写入文件：%1").arg(filePath);
        }
        return false;
    }
    file.write(QJsonDocument(bundle).toJson(QJsonDocument::Indented));
    if (!file.commit()) {
        if (error) {
            *error = tr("保存文件失败：%1").arg(filePath);
        }
        return false;
    }
    return true;
}

bool ShortcutController::importShortcuts(const QString &filePath, QString *error)
{
    if (!m_registry || !m_settings) {
        if (error) {
            *error = tr("配置不可用");
        }
        return false;
    }
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) {
            *error = tr("无法读取文件：%1").arg(filePath);
        }
        return false;
    }
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        if (error) {
            *error = tr("文件不是有效的 JSON 配置");
        }
        return false;
    }
    const QJsonObject bundle = document.object();
    if (bundle.value(QStringLiteral("format")).toString()
        != QLatin1String("miaolan-shortcuts")) {
        if (error) {
            *error = tr("不是秒览快捷键文件");
        }
        return false;
    }
    const int version = bundle.value(QStringLiteral("version")).toInt(0);
    if (version != 1) {
        if (error) {
            *error = tr("不支持的快捷键文件版本：%1").arg(version);
        }
        return false;
    }
    const QJsonValue shortcuts = bundle.value(QStringLiteral("shortcuts"));
    if (!shortcuts.isObject()) {
        if (error) {
            *error = tr("快捷键文件缺少 shortcuts 字段");
        }
        return false;
    }
    return applyOverrides(shortcuts.toObject(), QString(), error);
}

} // namespace commands
} // namespace miaolan
