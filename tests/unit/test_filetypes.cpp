#include "commands/FileTypeController.h"
#include "domain/FileTypeRule.h"
#include "domain/FileTypes.h"
#include "services/settings/SettingsStore.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

using namespace miaolan;

namespace {

domain::FileEntry makeEntry(const QString &name, bool isDir = false)
{
    domain::FileEntry entry;
    entry.name = name;
    entry.isDir = isDir;
    return entry;
}

domain::FileTypeRule makeRule(const QString &suffix, domain::FileKind kind)
{
    domain::FileTypeRule rule;
    rule.suffix = suffix;
    rule.kind = kind;
    return rule;
}

} // namespace

class TestFileTypes : public QObject
{
    Q_OBJECT

private slots:
    void cleanup();
    void fieldNormalization();
    void ruleValidationAndJson();
    void activeRulesAffectClassification();
    void controllerCrudAndPersistence();
    void updateAndClear();
    void loadIgnoresDamagedEntries();
    void persistFailureRollsBack();
    void openCustomBehaviour();
};

void TestFileTypes::cleanup()
{
    domain::setActiveFileTypeRules(QList<domain::FileTypeRule>());
}

void TestFileTypes::fieldNormalization()
{
    QCOMPARE(domain::normalizeFileTypeSuffix(QStringLiteral("  .LOG ")), QStringLiteral("log"));
    QCOMPARE(domain::normalizeFileTypeSuffix(QStringLiteral("c++")), QStringLiteral("c++"));
    QCOMPARE(domain::normalizeFileTypeSuffix(QStringLiteral("h_1-x")), QStringLiteral("h_1-x"));
    QVERIFY(domain::normalizeFileTypeSuffix(QString()).isEmpty());
    QVERIFY(domain::normalizeFileTypeSuffix(QStringLiteral(".")).isEmpty());
    QVERIFY(domain::normalizeFileTypeSuffix(QStringLiteral("tar.gz")).isEmpty());
    QVERIFY(domain::normalizeFileTypeSuffix(QStringLiteral("bad/x")).isEmpty());
    QVERIFY(domain::normalizeFileTypeSuffix(QString(17, QLatin1Char('a'))).isEmpty());

    QCOMPARE(domain::normalizeFileTypeColor(QStringLiteral("#abc")), QStringLiteral("#AABBCC"));
    QCOMPARE(domain::normalizeFileTypeColor(QStringLiteral(" #12ab34 ")), QStringLiteral("#12AB34"));
    QVERIFY(domain::normalizeFileTypeColor(QStringLiteral("#12")).isEmpty());
    QVERIFY(domain::normalizeFileTypeColor(QStringLiteral("red")).isEmpty());
    QVERIFY(domain::normalizeFileTypeColor(QStringLiteral("#ggg")).isEmpty());
    QVERIFY(domain::isValidFileTypeColor(QString()));
    QVERIFY(domain::isValidFileTypeColor(QStringLiteral("  ")));
    QVERIFY(!domain::isValidFileTypeColor(QStringLiteral("#12345")));

    QVERIFY(domain::isValidFileTypeIconName(QString()));
    QVERIFY(domain::isValidFileTypeIconName(QStringLiteral("image-x-generic")));
    QVERIFY(domain::isValidFileTypeIconName(QStringLiteral("folder+tag_1.svg")));
    QVERIFY(!domain::isValidFileTypeIconName(QStringLiteral("has space")));
    QVERIFY(!domain::isValidFileTypeIconName(QStringLiteral("bad/slash")));
    QVERIFY(!domain::isValidFileTypeIconName(QString(129, QLatin1Char('a'))));

    QCOMPARE(domain::fileKindKey(domain::FileKind::Image), QStringLiteral("image"));
    QCOMPARE(domain::fileKindKey(domain::FileKind::Folder), QStringLiteral("folder"));
    domain::FileKind parsed = domain::FileKind::Folder;
    QVERIFY(domain::fileKindFromKey(QStringLiteral(" Archive "), &parsed));
    QCOMPARE(static_cast<int>(parsed), static_cast<int>(domain::FileKind::Archive));
    QVERIFY(domain::fileKindFromKey(QStringLiteral("other"), &parsed));
    QVERIFY(!domain::fileKindFromKey(QStringLiteral("folder"), &parsed));
    QVERIFY(!domain::fileKindFromKey(QStringLiteral("video2"), &parsed));
}

void TestFileTypes::ruleValidationAndJson()
{
    domain::FileTypeRule raw;
    raw.suffix = QStringLiteral(".XYZ");
    raw.kind = domain::FileKind::Image;
    raw.iconName = QStringLiteral(" image-x-generic ");
    raw.color = QStringLiteral("#f0a");
    raw.command = QStringLiteral(" /usr/bin/eog ");
    raw.arguments = QStringList{QStringLiteral("%f"), QStringLiteral("--flag")};
    domain::FileTypeRule normalized;
    QString error;
    QVERIFY(domain::normalizeFileTypeRule(raw, &normalized, &error));
    QVERIFY(error.isEmpty());
    QCOMPARE(normalized.suffix, QStringLiteral("xyz"));
    QCOMPARE(normalized.iconName, QStringLiteral("image-x-generic"));
    QCOMPARE(normalized.color, QStringLiteral("#FF00AA"));
    QCOMPARE(normalized.command, QStringLiteral("/usr/bin/eog"));
    QVERIFY(normalized.isValid());

    const domain::FileTypeRule roundTrip =
        domain::FileTypeRule::fromJson(normalized.toJson());
    QVERIFY(roundTrip.isValid());
    QVERIFY(roundTrip == normalized);

    // 最小规则：无图标、颜色、命令。
    const domain::FileTypeRule minimal =
        domain::FileTypeRule::fromJson(makeRule(QStringLiteral("LOG"), domain::FileKind::Document).toJson());
    QVERIFY(minimal.isValid());
    QCOMPARE(minimal.suffix, QStringLiteral("log"));
    QVERIFY(minimal.iconName.isEmpty());
    QVERIFY(minimal.color.isEmpty());
    QVERIFY(minimal.command.isEmpty());

    // JSON 字段类型错误或缺失 → 无效规则。
    QJsonObject bad = normalized.toJson();
    bad.insert(QStringLiteral("kind"), QStringLiteral("folder"));
    QVERIFY(!domain::FileTypeRule::fromJson(bad).isValid());
    bad = normalized.toJson();
    bad.remove(QStringLiteral("suffix"));
    QVERIFY(!domain::FileTypeRule::fromJson(bad).isValid());
    bad = normalized.toJson();
    bad.insert(QStringLiteral("iconName"), 7);
    QVERIFY(!domain::FileTypeRule::fromJson(bad).isValid());
    bad = normalized.toJson();
    bad.insert(QStringLiteral("color"), false);
    QVERIFY(!domain::FileTypeRule::fromJson(bad).isValid());
    bad = normalized.toJson();
    bad.insert(QStringLiteral("command"), QJsonArray());
    QVERIFY(!domain::FileTypeRule::fromJson(bad).isValid());
    bad = normalized.toJson();
    bad.insert(QStringLiteral("arguments"), QStringLiteral("%f"));
    QVERIFY(!domain::FileTypeRule::fromJson(bad).isValid());
    bad = normalized.toJson();
    bad.insert(QStringLiteral("arguments"), QJsonArray{1, 2});
    QVERIFY(!domain::FileTypeRule::fromJson(bad).isValid());
    bad = normalized.toJson();
    bad.insert(QStringLiteral("arguments"), QJsonArray{QString(4097, QLatin1Char('x'))});
    QVERIFY(!domain::FileTypeRule::fromJson(bad).isValid());

    // 各类非法规则与中文错误提示。
    error.clear();
    QVERIFY(!domain::normalizeFileTypeRule(makeRule(QString(), domain::FileKind::Document), nullptr, &error));
    QVERIFY(!error.isEmpty());

    error.clear();
    QVERIFY(!domain::normalizeFileTypeRule(makeRule(QStringLiteral("log"), domain::FileKind::Folder), nullptr, &error));
    QVERIFY(!error.isEmpty());

    domain::FileTypeRule badColor = makeRule(QStringLiteral("log"), domain::FileKind::Document);
    badColor.color = QStringLiteral("blue");
    error.clear();
    QVERIFY(!domain::normalizeFileTypeRule(badColor, nullptr, &error));
    QVERIFY(!error.isEmpty());

    domain::FileTypeRule argsWithoutCommand = makeRule(QStringLiteral("log"), domain::FileKind::Document);
    argsWithoutCommand.arguments = QStringList{QStringLiteral("%f")};
    error.clear();
    QVERIFY(!domain::normalizeFileTypeRule(argsWithoutCommand, nullptr, &error));
    QVERIFY(!error.isEmpty());

    domain::FileTypeRule relativeWithSlash = makeRule(QStringLiteral("log"), domain::FileKind::Document);
    relativeWithSlash.command = QStringLiteral("bin/viewer");
    error.clear();
    QVERIFY(!domain::normalizeFileTypeRule(relativeWithSlash, nullptr, &error));
    QVERIFY(!error.isEmpty());

    domain::FileTypeRule badArg = makeRule(QStringLiteral("log"), domain::FileKind::Document);
    badArg.command = QStringLiteral("viewer");
    badArg.arguments = QStringList{QString(1, QChar(0))};
    QVERIFY(!domain::normalizeFileTypeRule(badArg, nullptr, nullptr));

    domain::FileTypeRule tooManyArgs = makeRule(QStringLiteral("log"), domain::FileKind::Document);
    tooManyArgs.command = QStringLiteral("viewer");
    for (int i = 0; i < 33; ++i) {
        tooManyArgs.arguments.append(QStringLiteral("a"));
    }
    QVERIFY(!domain::normalizeFileTypeRule(tooManyArgs, nullptr, nullptr));

    // 非规范化字段（大写扩展名/小写颜色）不算有效规则。
    domain::FileTypeRule unnormalized = normalized;
    unnormalized.suffix = QStringLiteral("XYZ");
    QVERIFY(!unnormalized.isValid());
}

void TestFileTypes::activeRulesAffectClassification()
{
    domain::FileTypeRule logRule = makeRule(QStringLiteral("log"), domain::FileKind::Document);
    logRule.iconName = QStringLiteral("text-x-generic");
    logRule.color = QStringLiteral("#112233");
    domain::FileTypeRule txtRule = makeRule(QStringLiteral("txt"), domain::FileKind::Image);

    domain::setActiveFileTypeRules(QList<domain::FileTypeRule>{logRule, txtRule,
                                                               makeRule(QString(), domain::FileKind::Audio)});
    QCOMPARE(domain::activeFileTypeRules().size(), 2);

    QCOMPARE(static_cast<int>(domain::kindOf(makeEntry(QStringLiteral("app.LOG")))),
             static_cast<int>(domain::FileKind::Document));
    QCOMPARE(domain::typeDescription(makeEntry(QStringLiteral("app.LOG"))),
             QStringLiteral("LOG 文档"));
    // 自定义规则覆盖内置分类。
    QCOMPARE(static_cast<int>(domain::kindOf(makeEntry(QStringLiteral("notes.txt")))),
             static_cast<int>(domain::FileKind::Image));
    QCOMPARE(domain::typeDescription(makeEntry(QStringLiteral("notes.txt"))),
             QStringLiteral("TXT 图片"));
    // 未命中的扩展名保持内置分类；目录始终是文件夹。
    QCOMPARE(static_cast<int>(domain::kindOf(makeEntry(QStringLiteral("photo.png")))),
             static_cast<int>(domain::FileKind::Image));
    QCOMPARE(static_cast<int>(domain::kindOf(makeEntry(QStringLiteral("x.log"), true))),
             static_cast<int>(domain::FileKind::Folder));
    QCOMPARE(domain::typeDescription(makeEntry(QStringLiteral("x.log"), true)),
             QStringLiteral("文件夹"));

    domain::FileTypeRule found;
    QVERIFY(domain::activeFileTypeRuleForName(QStringLiteral("dir/app.log"), &found));
    QCOMPARE(found.color, QStringLiteral("#112233"));
    QVERIFY(!domain::activeFileTypeRuleForName(QStringLiteral("app.other"), &found));
    QVERIFY(!domain::activeFileTypeRuleForName(QStringLiteral("README"), &found));

    // 类别为「其他」的自定义规则沿用「XYZ 文件」描述。
    domain::setActiveFileTypeRules(QList<domain::FileTypeRule>{
        makeRule(QStringLiteral("xyz"), domain::FileKind::Other)});
    QCOMPARE(domain::typeDescription(makeEntry(QStringLiteral("a.xyz"))),
             QStringLiteral("XYZ 文件"));

    domain::setActiveFileTypeRules(QList<domain::FileTypeRule>());
    QCOMPARE(static_cast<int>(domain::kindOf(makeEntry(QStringLiteral("app.LOG")))),
             static_cast<int>(domain::FileKind::Other));
}

void TestFileTypes::controllerCrudAndPersistence()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString configDir = temp.path() + QStringLiteral("/cfg");
    services::SettingsStore store(configDir);
    QString error;
    QVERIFY(store.open(&error));

    commands::FileTypeController controller(&store);
    QSignalSpy spy(&controller, &commands::FileTypeController::rulesChanged);
    controller.load();
    QVERIFY(controller.rules().isEmpty());

    domain::FileTypeRule rule = makeRule(QStringLiteral(".LOG"), domain::FileKind::Document);
    rule.color = QStringLiteral("#0f0");
    error.clear();
    QVERIFY(controller.addRule(rule, &error));
    QCOMPARE(controller.rules().size(), 1);
    QCOMPARE(controller.rules().first().suffix, QStringLiteral("log"));
    QCOMPARE(controller.rules().first().color, QStringLiteral("#00FF00"));
    QVERIFY(controller.containsSuffix(QStringLiteral("LOG")));
    QCOMPARE(controller.ruleForName(QStringLiteral("app.log")).suffix, QStringLiteral("log"));
    QVERIFY(spy.count() >= 1);
    QVERIFY(store.value(QStringLiteral("fileTypes")).isArray());
    QCOMPARE(store.value(QStringLiteral("fileTypes")).toArray().size(), 1);
    // 生效表同步更新。
    QCOMPARE(static_cast<int>(domain::kindOf(makeEntry(QStringLiteral("app.log")))),
             static_cast<int>(domain::FileKind::Document));

    // 重复扩展名拒绝且不改变已有规则。
    domain::FileTypeRule duplicate = makeRule(QStringLiteral("log"), domain::FileKind::Image);
    error.clear();
    QVERIFY(!controller.addRule(duplicate, &error));
    QVERIFY(!error.isEmpty());
    QCOMPARE(controller.rules().size(), 1);
    QCOMPARE(static_cast<int>(controller.rules().first().kind),
             static_cast<int>(domain::FileKind::Document));

    // 非法规则拒绝并给出错误文本。
    domain::FileTypeRule invalid = makeRule(QStringLiteral("bad"), domain::FileKind::Folder);
    error.clear();
    QVERIFY(!controller.addRule(invalid, &error));
    QVERIFY(!error.isEmpty());

    // 重启后从配置恢复。
    services::SettingsStore reopened(configDir);
    QVERIFY(reopened.open(&error));
    commands::FileTypeController second(&reopened);
    second.load();
    QVERIFY(second.rules().size() == 1);
    QVERIFY(second.rules().first() == controller.rules().first());
    QCOMPARE(static_cast<int>(domain::kindOf(makeEntry(QStringLiteral("app.log")))),
             static_cast<int>(domain::FileKind::Document));

    // 删除不存在的扩展名失败。
    error.clear();
    QVERIFY(!controller.removeRule(QStringLiteral("nope"), &error));
    QVERIFY(!error.isEmpty());
}

void TestFileTypes::updateAndClear()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    services::SettingsStore store(temp.path() + QStringLiteral("/cfg"));
    QString error;
    QVERIFY(store.open(&error));
    commands::FileTypeController controller(&store);

    QVERIFY(controller.addRule(makeRule(QStringLiteral("log"), domain::FileKind::Document), &error));
    QVERIFY(controller.addRule(makeRule(QStringLiteral("xyz"), domain::FileKind::Image), &error));

    // 更新时可同时改扩展名。
    domain::FileTypeRule updated = makeRule(QStringLiteral("csv"), domain::FileKind::Archive);
    updated.command = QStringLiteral("/bin/true");
    updated.arguments = QStringList{QStringLiteral("%f")};
    error.clear();
    QVERIFY(controller.updateRule(QStringLiteral("log"), updated, &error));
    QVERIFY(!controller.containsSuffix(QStringLiteral("log")));
    QVERIFY(controller.containsSuffix(QStringLiteral("csv")));
    QVERIFY(!controller.ruleForSuffix(QStringLiteral("csv")).arguments.isEmpty());
    QCOMPARE(static_cast<int>(domain::kindOf(makeEntry(QStringLiteral("data.csv")))),
             static_cast<int>(domain::FileKind::Archive));
    QCOMPARE(static_cast<int>(domain::kindOf(makeEntry(QStringLiteral("app.log")))),
             static_cast<int>(domain::FileKind::Other));

    // 改成已被占用的扩展名失败，原规则保留。
    domain::FileTypeRule conflict = makeRule(QStringLiteral("xyz"), domain::FileKind::Document);
    error.clear();
    QVERIFY(!controller.updateRule(QStringLiteral("csv"), conflict, &error));
    QVERIFY(!error.isEmpty());
    QCOMPARE(controller.rules().size(), 2);
    QCOMPARE(static_cast<int>(controller.ruleForSuffix(QStringLiteral("csv")).kind),
             static_cast<int>(domain::FileKind::Archive));

    // 更新不存在的规则失败。
    error.clear();
    QVERIFY(!controller.updateRule(QStringLiteral("missing"), updated, &error));
    QVERIFY(!error.isEmpty());

    // 清空全部规则后恢复内置分类并写回空数组。
    error.clear();
    QVERIFY(controller.clearRules(&error));
    QVERIFY(controller.rules().isEmpty());
    QVERIFY(store.value(QStringLiteral("fileTypes")).toArray().isEmpty());
    QCOMPARE(static_cast<int>(domain::kindOf(makeEntry(QStringLiteral("data.csv")))),
             static_cast<int>(domain::FileKind::Document));
}

void TestFileTypes::loadIgnoresDamagedEntries()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    services::SettingsStore store(temp.path() + QStringLiteral("/cfg"));
    QString error;
    QVERIFY(store.open(&error));

    // 非数组值等价于无规则。
    store.setValue(QStringLiteral("fileTypes"), QStringLiteral("oops"));
    commands::FileTypeController empty(&store);
    empty.load();
    QVERIFY(empty.rules().isEmpty());

    domain::FileTypeRule first = makeRule(QStringLiteral(".LOG"), domain::FileKind::Document);
    first.color = QStringLiteral("#abc");
    QJsonObject validObject = first.toJson();
    validObject.insert(QStringLiteral("suffix"), QStringLiteral(".LOG"));

    QJsonObject duplicate = makeRule(QStringLiteral("log"), domain::FileKind::Image).toJson();
    QJsonObject invalidKind = makeRule(QStringLiteral("bad"), domain::FileKind::Image).toJson();
    invalidKind.insert(QStringLiteral("kind"), QStringLiteral("folder"));
    QJsonObject badType = makeRule(QStringLiteral("bad2"), domain::FileKind::Image).toJson();
    badType.insert(QStringLiteral("arguments"), QStringLiteral("not-array"));
    QJsonObject second = makeRule(QStringLiteral("txt"), domain::FileKind::Archive).toJson();

    store.setValue(QStringLiteral("fileTypes"),
                   QJsonArray{QStringLiteral("not-object"), 5, invalidKind, badType, validObject,
                              duplicate, second});
    commands::FileTypeController controller(&store);
    QSignalSpy spy(&controller, &commands::FileTypeController::rulesChanged);
    controller.load();
    QVERIFY(controller.rules().size() == 2);
    QCOMPARE(controller.rules().at(0).suffix, QStringLiteral("log"));
    QCOMPARE(static_cast<int>(controller.rules().at(0).kind),
             static_cast<int>(domain::FileKind::Document));
    QCOMPARE(controller.rules().at(0).color, QStringLiteral("#AABBCC"));
    QCOMPARE(controller.rules().at(1).suffix, QStringLiteral("txt"));
    QCOMPARE(static_cast<int>(controller.rules().at(1).kind),
             static_cast<int>(domain::FileKind::Archive));
    QCOMPARE(static_cast<int>(domain::kindOf(makeEntry(QStringLiteral("a.log")))),
             static_cast<int>(domain::FileKind::Document));
    QCOMPARE(static_cast<int>(domain::kindOf(makeEntry(QStringLiteral("a.txt")))),
             static_cast<int>(domain::FileKind::Archive));
    QVERIFY(spy.count() >= 1);

    // 配置异常时载入空表也要清除旧生效规则。
    store.setValue(QStringLiteral("fileTypes"), QJsonValue());
    controller.load();
    QVERIFY(controller.rules().isEmpty());
    QCOMPARE(static_cast<int>(domain::kindOf(makeEntry(QStringLiteral("a.log")))),
             static_cast<int>(domain::FileKind::Other));
}

void TestFileTypes::persistFailureRollsBack()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    services::SettingsStore store(temp.path() + QStringLiteral("/cfg"));
    QString error;
    QVERIFY(store.open(&error));

    commands::FileTypeController controller(&store);
    domain::FileTypeRule first = makeRule(QStringLiteral("log"), domain::FileKind::Document);
    first.command = QStringLiteral("/bin/true");
    error.clear();
    QVERIFY(controller.addRule(first, &error));
    QVERIFY(error.isEmpty());

    const QList<domain::FileTypeRule> before = controller.rules();
    const QJsonValue beforeValue = store.value(QStringLiteral("fileTypes"));
    // 配置路径被目录占住 → 写入失败，内存、设置根对象与生效表均保持原样。
    QVERIFY(QFile::remove(store.filePath()));
    QVERIFY(QDir().mkpath(store.filePath()));

    domain::FileTypeRule second = makeRule(QStringLiteral("xyz"), domain::FileKind::Image);
    error.clear();
    QVERIFY(!controller.addRule(second, &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(controller.rules() == before);
    QVERIFY(store.value(QStringLiteral("fileTypes")) == beforeValue);
    QCOMPARE(static_cast<int>(domain::kindOf(makeEntry(QStringLiteral("a.xyz")))),
             static_cast<int>(domain::FileKind::Other));
    QCOMPARE(static_cast<int>(domain::kindOf(makeEntry(QStringLiteral("a.log")))),
             static_cast<int>(domain::FileKind::Document));

    error.clear();
    QVERIFY(!controller.removeRule(QStringLiteral("log"), &error));
    QVERIFY(controller.rules() == before);

    error.clear();
    QVERIFY(!controller.updateRule(QStringLiteral("log"),
                                   makeRule(QStringLiteral("log"), domain::FileKind::Audio), &error));
    QVERIFY(controller.rules() == before);

    error.clear();
    QVERIFY(!controller.clearRules(&error));
    QVERIFY(controller.rules() == before);

    commands::FileTypeController noSettings(nullptr);
    error.clear();
    QVERIFY(!noSettings.addRule(first, &error));
    QVERIFY(!error.isEmpty());
}

void TestFileTypes::openCustomBehaviour()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    services::SettingsStore store(temp.path() + QStringLiteral("/cfg"));
    QString error;
    QVERIFY(store.open(&error));
    commands::FileTypeController controller(&store);

    // 仅改分类、无打开命令 → 不拦截，走系统默认程序。
    QVERIFY(controller.addRule(makeRule(QStringLiteral("log"), domain::FileKind::Document), &error));
    bool handled = true;
    error.clear();
    QVERIFY(controller.openCustom(temp.path() + QStringLiteral("/app.log"), &handled, &error));
    QVERIFY(!handled);
    QVERIFY(error.isEmpty());

    // 命中绝对命令：成功启动 /bin/true 并展开参数模板。
    domain::FileTypeRule dat = makeRule(QStringLiteral("dat"), domain::FileKind::Archive);
    dat.command = QStringLiteral("/bin/true");
    dat.arguments = QStringList{QStringLiteral("%f"), QStringLiteral("--dir=%d")};
    error.clear();
    QVERIFY(controller.addRule(dat, &error));
    handled = false;
    error.clear();
    QVERIFY(controller.openCustom(temp.path() + QStringLiteral("/data.dat"), &handled, &error));
    QVERIFY(handled);
    QVERIFY(error.isEmpty());

    // 命令路径不存在 → 明确中文错误。
    domain::FileTypeRule missing = makeRule(QStringLiteral("miss"), domain::FileKind::Document);
    missing.command = QStringLiteral("/nonexistent/miaolan-viewer");
    error.clear();
    QVERIFY(controller.addRule(missing, &error));
    handled = false;
    error.clear();
    QVERIFY(!controller.openCustom(temp.path() + QStringLiteral("/a.miss"), &handled, &error));
    QVERIFY(handled);
    QVERIFY(!error.isEmpty());

    // 未命中规则：handled=false 且不报错。
    handled = true;
    error.clear();
    QVERIFY(controller.openCustom(temp.path() + QStringLiteral("/plain.txt"), &handled, &error));
    QVERIFY(!handled);
    QVERIFY(error.isEmpty());
    // 无扩展名文件同理。
    handled = true;
    QVERIFY(controller.openCustom(temp.path() + QStringLiteral("/README"), &handled, &error));
    QVERIFY(!handled);
}

QTEST_GUILESS_MAIN(TestFileTypes)
#include "test_filetypes.moc"
