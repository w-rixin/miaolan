#include "commands/SearchPresetController.h"
#include "domain/SearchPreset.h"
#include "services/search/SearchFilter.h"
#include "services/settings/SettingsStore.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

using namespace miaolan;
using namespace miaolan::commands;
using namespace miaolan::domain;
using namespace miaolan::services;

namespace {

SearchPreset makePreset(const QString &name, const QString &query = QStringLiteral("report"))
{
    SearchPreset preset;
    preset.name = name;
    preset.query = query;
    preset.typeCategory = QStringLiteral("documents");
    preset.sizeCode = QStringLiteral("0,102400");
    preset.timeCode = QStringLiteral("7");
    preset.pathPrefix = QStringLiteral("/home/user/docs");
    return preset;
}

} // namespace

class TestSearchPreset : public QObject
{
    Q_OBJECT

private slots:
    void normalizeRules();
    void jsonRoundTrip();
    void controllerCrudAndPersistence();
    void historyBehaviour();
    void loadIgnoresDamagedEntries();
    void persistFailureRollsBack();
    void filterPathPrefixRoot();
};

void TestSearchPreset::normalizeRules()
{
    QString error;
    SearchPreset normalized;
    SearchPreset raw = makePreset(QStringLiteral("  最近文档 "));
    raw.query = QStringLiteral("  report  ");
    raw.pathPrefix = QStringLiteral("/home/user/docs///");
    QVERIFY2(normalizeSearchPreset(raw, &normalized, &error), qPrintable(error));
    QVERIFY(error.isEmpty());
    QCOMPARE(normalized.name, QStringLiteral("最近文档"));
    QCOMPARE(normalized.query, QStringLiteral("report"));
    QCOMPARE(normalized.pathPrefix, QStringLiteral("/home/user/docs"));
    QCOMPARE(normalized.typeCategory, QStringLiteral("documents"));
    QCOMPARE(normalized.sizeCode, QStringLiteral("0,102400"));
    QCOMPARE(normalized.timeCode, QStringLiteral("7"));

    raw = SearchPreset();
    raw.name = QStringLiteral("仅筛选");
    raw.pathPrefix = QStringLiteral("/");
    QVERIFY(normalizeSearchPreset(raw, &normalized, &error));
    QCOMPARE(normalized.query, QString());
    QCOMPARE(normalized.pathPrefix, QStringLiteral("/"));
    QVERIFY(normalized.typeCategory.isEmpty());
    QVERIFY(normalized.sizeCode.isEmpty());
    QVERIFY(normalized.timeCode.isEmpty());

    auto expectInvalid = [&](SearchPreset preset, const QString &message) {
        error.clear();
        SearchPreset ignored;
        const bool ok = normalizeSearchPreset(preset, &ignored, &error);
        if (ok) {
            qWarning("expected invalid: %s", qPrintable(message));
        }
        return !ok && !error.isEmpty();
    };

    SearchPreset bad = makePreset(QString());
    QVERIFY(expectInvalid(bad, QStringLiteral("empty name")));
    bad = makePreset(QString(65, QLatin1Char('x')));
    QVERIFY(expectInvalid(bad, QStringLiteral("long name")));
    bad = makePreset(QStringLiteral("bad\nname"));
    QVERIFY(expectInvalid(bad, QStringLiteral("control in name")));

    bad = makePreset(QStringLiteral("ok"));
    bad.query = QString(513, QLatin1Char('a'));
    QVERIFY(expectInvalid(bad, QStringLiteral("long query")));
    bad.query = QStringLiteral("bad\tquery");
    QVERIFY(expectInvalid(bad, QStringLiteral("control in query")));

    bad = makePreset(QStringLiteral("ok"));
    bad.typeCategory = QStringLiteral("bogus");
    QVERIFY(expectInvalid(bad, QStringLiteral("bad category")));

    const QStringList badSizes = {QStringLiteral("10"), QStringLiteral("a,b"),
                                  QStringLiteral("10,5"), QStringLiteral("1,2,3"),
                                  QStringLiteral(","), QStringLiteral("1000000000001,"),
                                  QStringLiteral("0,1000000000001")};
    for (const QString &code : badSizes) {
        bad = makePreset(QStringLiteral("ok"));
        bad.sizeCode = code;
        QVERIFY2(expectInvalid(bad, QStringLiteral("bad size %1").arg(code)),
                 qPrintable(code));
    }
    const QStringList goodSizes = {QStringLiteral("0,102400"), QStringLiteral("102400,"),
                                   QStringLiteral(",102400"), QStringLiteral("1024,2048")};
    for (const QString &code : goodSizes) {
        raw = makePreset(QStringLiteral("ok"));
        raw.sizeCode = code;
        QVERIFY2(normalizeSearchPreset(raw, &normalized, &error), qPrintable(error));
    }

    const QStringList badTimes = {QStringLiteral("0"), QStringLiteral("-1"),
                                  QStringLiteral("abc"), QStringLiteral("4000")};
    for (const QString &code : badTimes) {
        bad = makePreset(QStringLiteral("ok"));
        bad.timeCode = code;
        QVERIFY2(expectInvalid(bad, QStringLiteral("bad time %1").arg(code)), qPrintable(code));
    }
    const QStringList goodTimes = {QString(), QStringLiteral("today"), QStringLiteral("1"),
                                   QStringLiteral("3650")};
    for (const QString &code : goodTimes) {
        raw = makePreset(QStringLiteral("ok"));
        raw.timeCode = code;
        QVERIFY2(normalizeSearchPreset(raw, &normalized, &error), qPrintable(error));
    }

    bad = makePreset(QStringLiteral("ok"));
    bad.pathPrefix = QStringLiteral("relative/path");
    QVERIFY(expectInvalid(bad, QStringLiteral("relative prefix")));
    bad.pathPrefix = QString(5000, QLatin1Char('/'));
    QVERIFY(expectInvalid(bad, QStringLiteral("long prefix")));
    bad.pathPrefix = QStringLiteral("/home/bad\npath");
    QVERIFY(expectInvalid(bad, QStringLiteral("control prefix")));
}

void TestSearchPreset::jsonRoundTrip()
{
    const SearchPreset preset = makePreset(QStringLiteral("周报"));
    const QJsonObject object = searchPresetToJson(preset);
    QCOMPARE(object.value(QStringLiteral("name")).toString(), QStringLiteral("周报"));
    QCOMPARE(object.value(QStringLiteral("query")).toString(), QStringLiteral("report"));
    QCOMPARE(object.value(QStringLiteral("typeCategory")).toString(), QStringLiteral("documents"));
    QCOMPARE(object.value(QStringLiteral("sizeCode")).toString(), QStringLiteral("0,102400"));
    QCOMPARE(object.value(QStringLiteral("timeCode")).toString(), QStringLiteral("7"));
    QCOMPARE(object.value(QStringLiteral("pathPrefix")).toString(),
             QStringLiteral("/home/user/docs"));

    SearchPreset parsed;
    QString error;
    QVERIFY2(searchPresetFromJson(object, &parsed, &error), qPrintable(error));
    QCOMPARE(parsed.name, preset.name);
    QCOMPARE(parsed.query, preset.query);
    QCOMPARE(parsed.typeCategory, preset.typeCategory);
    QCOMPARE(parsed.sizeCode, preset.sizeCode);
    QCOMPARE(parsed.timeCode, preset.timeCode);
    QCOMPARE(parsed.pathPrefix, preset.pathPrefix);

    QJsonObject bad = object;
    bad.insert(QStringLiteral("name"), 5);
    QVERIFY(!searchPresetFromJson(bad, &parsed, &error));
    QVERIFY(!error.isEmpty());

    bad = object;
    bad.insert(QStringLiteral("name"), QString());
    QVERIFY(!searchPresetFromJson(bad, &parsed, &error));

    // 仅提供名称的旧数据可接受，其余字段按空值处理。
    QJsonObject minimal;
    minimal.insert(QStringLiteral("name"), QStringLiteral("旧数据"));
    QVERIFY2(searchPresetFromJson(minimal, &parsed, &error), qPrintable(error));
    QCOMPARE(parsed.name, QStringLiteral("旧数据"));
    QVERIFY(parsed.query.isEmpty());
}

void TestSearchPreset::controllerCrudAndPersistence()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString configDir = temp.path() + QStringLiteral("/cfg");

    SettingsStore settings(configDir);
    QString error;
    QVERIFY2(settings.open(&error), qPrintable(error));
    SearchPresetController controller(&settings);
    QSignalSpy presetSpy(&controller, &SearchPresetController::presetsChanged);
    controller.load();
    QVERIFY(presetSpy.count() >= 1);
    QVERIFY(controller.presets().isEmpty());

    error.clear();
    QVERIFY2(controller.addPreset(makePreset(QStringLiteral(" 文档 ")), &error), qPrintable(error));
    QVERIFY(error.isEmpty());
    QCOMPARE(controller.presets().size(), 1);
    QCOMPARE(controller.presets().at(0).name, QStringLiteral("文档"));
    QVERIFY(controller.containsPreset(QStringLiteral("文档")));

    error.clear();
    QVERIFY(!controller.addPreset(makePreset(QStringLiteral("文档")), &error));
    QVERIFY(error.contains(QStringLiteral("同名")));

    SearchPreset bad = makePreset(QStringLiteral("坏"));
    bad.timeCode = QStringLiteral("abc");
    error.clear();
    QVERIFY(!controller.addPreset(bad, &error));
    QVERIFY(!error.isEmpty());
    QCOMPARE(controller.presets().size(), 1);

    QVERIFY(controller.addPreset(makePreset(QStringLiteral("图片")), &error));
    QCOMPARE(controller.presets().size(), 2);

    SearchPreset renamed = makePreset(QStringLiteral("图片归档"), QStringLiteral("png"));
    error.clear();
    QVERIFY2(controller.updatePreset(QStringLiteral("图片"), renamed, &error), qPrintable(error));
    QCOMPARE(controller.presets().size(), 2);
    QCOMPARE(controller.presets().at(1).name, QStringLiteral("图片归档"));
    QCOMPARE(controller.presets().at(1).query, QStringLiteral("png"));

    error.clear();
    QVERIFY(!controller.updatePreset(QStringLiteral("文档"), makePreset(QStringLiteral("图片归档")),
                                     &error));
    QVERIFY(error.contains(QStringLiteral("同名")));
    error.clear();
    QVERIFY(!controller.updatePreset(QStringLiteral("不存在"), renamed, &error));
    QVERIFY(error.contains(QStringLiteral("未找到")));

    // 跨重启保留。
    SettingsStore settings2(configDir);
    QVERIFY(settings2.open(&error));
    SearchPresetController controller2(&settings2);
    controller2.load();
    QCOMPARE(controller2.presets().size(), 2);
    QCOMPARE(controller2.presets().at(0).name, QStringLiteral("文档"));
    QCOMPARE(controller2.presets().at(1).name, QStringLiteral("图片归档"));

    QVERIFY(controller2.removePreset(QStringLiteral("文档"), &error));
    QCOMPARE(controller2.presets().size(), 1);
    QCOMPARE(controller2.presets().at(0).name, QStringLiteral("图片归档"));
    error.clear();
    QVERIFY(!controller2.removePreset(QStringLiteral("文档"), &error));
    QVERIFY(error.contains(QStringLiteral("未找到")));

    SearchPresetController noSettings(nullptr);
    error.clear();
    QVERIFY(!noSettings.addPreset(makePreset(QStringLiteral("X")), &error));
    QVERIFY(error.contains(QStringLiteral("配置不可用")));

    QSignalSpy spy2(&controller2, &SearchPresetController::presetsChanged);
    const int before = spy2.count();
    QVERIFY(controller2.removePreset(QStringLiteral("图片归档"), &error));
    QCOMPARE(spy2.count(), before + 1);
    QVERIFY(controller2.presets().isEmpty());
}

void TestSearchPreset::historyBehaviour()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString configDir = temp.path() + QStringLiteral("/cfg");
    SettingsStore settings(configDir);
    QString error;
    QVERIFY(settings.open(&error));
    SearchPresetController controller(&settings);
    controller.load();

    controller.recordHistory(QStringLiteral("  "));
    controller.recordHistory(QString());
    QVERIFY(controller.history().isEmpty());

    controller.recordHistory(QStringLiteral(" 报告 "));
    controller.recordHistory(QStringLiteral("photo"));
    controller.recordHistory(QStringLiteral("报告"));
    QCOMPARE(controller.history().size(), 2);
    QCOMPARE(controller.history().at(0), QStringLiteral("报告"));
    QCOMPARE(controller.history().at(1), QStringLiteral("photo"));

    for (int i = 0; i < 25; ++i) {
        controller.recordHistory(QStringLiteral("q%1").arg(i));
    }
    QCOMPARE(controller.history().size(), SearchPresetController::kMaxHistory);
    QCOMPARE(controller.history().at(0), QStringLiteral("q24"));
    QCOMPARE(controller.history().at(19), QStringLiteral("q5"));

    controller.recordHistory(QString(513, QLatin1Char('a')));
    controller.recordHistory(QStringLiteral("bad\nquery"));
    QCOMPARE(controller.history().size(), SearchPresetController::kMaxHistory);
    QCOMPARE(controller.history().at(0), QStringLiteral("q24"));

    SettingsStore settings2(configDir);
    QVERIFY(settings2.open(&error));
    SearchPresetController controller2(&settings2);
    controller2.load();
    QCOMPARE(controller2.history(), controller.history());

    QSignalSpy spy(&controller2, &SearchPresetController::historyChanged);
    controller2.clearHistory();
    QVERIFY(controller2.history().isEmpty());
    QCOMPARE(spy.count(), 1);
    controller2.clearHistory();
    QCOMPARE(spy.count(), 1);
}

void TestSearchPreset::loadIgnoresDamagedEntries()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    SettingsStore settings(temp.path() + QStringLiteral("/cfg"));
    QString error;
    QVERIFY(settings.open(&error));

    QJsonArray saved;
    QJsonObject valid;
    valid.insert(QStringLiteral("name"), QStringLiteral("有效"));
    valid.insert(QStringLiteral("query"), QStringLiteral("abc"));
    valid.insert(QStringLiteral("typeCategory"), QStringLiteral("images"));
    valid.insert(QStringLiteral("sizeCode"), QString());
    valid.insert(QStringLiteral("timeCode"), QStringLiteral("today"));
    valid.insert(QStringLiteral("pathPrefix"), QString());
    saved.append(valid);
    saved.append(QStringLiteral("not-an-object"));
    QJsonObject duplicate = valid;
    saved.append(duplicate);
    QJsonObject invalid = valid;
    invalid.insert(QStringLiteral("name"), QStringLiteral("坏"));
    invalid.insert(QStringLiteral("typeCategory"), QStringLiteral("bogus"));
    saved.append(invalid);
    QJsonObject notString = valid;
    notString.insert(QStringLiteral("name"), 7);
    saved.append(notString);
    settings.setValue(QStringLiteral("search/saved"), saved);

    QJsonArray history;
    history.append(QStringLiteral(" one "));
    history.append(5);
    history.append(QString());
    history.append(QStringLiteral("two"));
    history.append(QStringLiteral("one"));
    settings.setValue(QStringLiteral("search/history"), history);
    QVERIFY(settings.save(&error));

    SearchPresetController controller(&settings);
    controller.load();
    QCOMPARE(controller.presets().size(), 1);
    QCOMPARE(controller.presets().at(0).name, QStringLiteral("有效"));
    QCOMPARE(controller.presets().at(0).typeCategory, QStringLiteral("images"));
    QCOMPARE(controller.presets().at(0).timeCode, QStringLiteral("today"));
    QCOMPARE(controller.history(), QStringList({QStringLiteral("one"), QStringLiteral("two")}));

    // 非数组配置按空处理。
    SettingsStore settings2(temp.path() + QStringLiteral("/cfg2"));
    QVERIFY(settings2.open(&error));
    settings2.setValue(QStringLiteral("search/saved"), QStringLiteral("broken"));
    settings2.setValue(QStringLiteral("search/history"), 42);
    QVERIFY(settings2.save(&error));
    SearchPresetController controller2(&settings2);
    controller2.load();
    QVERIFY(controller2.presets().isEmpty());
    QVERIFY(controller2.history().isEmpty());
}

void TestSearchPreset::persistFailureRollsBack()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    SettingsStore settings(temp.path() + QStringLiteral("/cfg"));
    QString error;
    QVERIFY(settings.open(&error));
    SearchPresetController controller(&settings);
    controller.load();
    QVERIFY(controller.addPreset(makePreset(QStringLiteral("保留")), &error));

    const int beforeCount = controller.presets().size();
    const QString beforeName = controller.presets().at(0).name;
    controller.recordHistory(QStringLiteral("old query"));
    const QStringList beforeHistory = controller.history();

    auto jsonText = [](const QJsonValue &value) {
        if (value.isArray()) {
            return QString::fromUtf8(QJsonDocument(value.toArray()).toJson(QJsonDocument::Compact));
        }
        return value.toString();
    };
    const QString beforeValue = jsonText(settings.value(QStringLiteral("search/saved")));
    const QString beforeHistoryValue = jsonText(settings.value(QStringLiteral("search/history")));

    // 配置路径被目录占住，写入失败：内存与设置根对象均需回滚。
    QVERIFY(QFile::remove(settings.filePath()));
    QVERIFY(QDir().mkpath(settings.filePath()));

    error.clear();
    QVERIFY(!controller.addPreset(makePreset(QStringLiteral("新")), &error));
    QVERIFY(!error.isEmpty());
    QCOMPARE(controller.presets().size(), beforeCount);
    QCOMPARE(controller.presets().at(0).name, beforeName);
    QCOMPARE(jsonText(settings.value(QStringLiteral("search/saved"))), beforeValue);

    error.clear();
    QVERIFY(!controller.updatePreset(QStringLiteral("保留"), makePreset(QStringLiteral("改名")),
                                     &error));
    QCOMPARE(controller.presets().at(0).name, beforeName);
    QVERIFY(!controller.removePreset(QStringLiteral("保留"), &error));
    QCOMPARE(controller.presets().size(), beforeCount);

    controller.recordHistory(QStringLiteral("new query"));
    QCOMPARE(controller.history(), beforeHistory);
    QCOMPARE(jsonText(settings.value(QStringLiteral("search/history"))), beforeHistoryValue);
    controller.clearHistory();
    QCOMPARE(controller.history(), beforeHistory);
}

void TestSearchPreset::filterPathPrefixRoot()
{
    FilterSpec filter;
    filter.pathPrefix = QStringLiteral("/");
    QVERIFY(matchesFilterValues(QStringLiteral("txt"), false, 10, 100,
                                QStringLiteral("/a/b.txt"), filter));
    QVERIFY(matchesFilterValues(QStringLiteral("txt"), false, 10, 100, QStringLiteral("/"), filter));
    QVERIFY(!matchesFilterValues(QStringLiteral("txt"), false, 10, 100,
                                 QStringLiteral("relative.txt"), filter));

    FilterSpec scoped;
    scoped.pathPrefix = QStringLiteral("/home/user/docs");
    QVERIFY(matchesFilterValues(QStringLiteral("txt"), false, 10, 100,
                                QStringLiteral("/home/user/docs/a.txt"), scoped));
    QVERIFY(matchesFilterValues(QStringLiteral("txt"), false, 10, 100,
                                QStringLiteral("/home/user/docs"), scoped));
    QVERIFY(!matchesFilterValues(QStringLiteral("txt"), false, 10, 100,
                                 QStringLiteral("/home/user/docs2/a.txt"), scoped));
    QVERIFY(!matchesFilterValues(QStringLiteral("txt"), false, 10, 100,
                                 QStringLiteral("/home/user/other/a.txt"), scoped));
}

QTEST_GUILESS_MAIN(TestSearchPreset)
#include "test_searchpreset.moc"
