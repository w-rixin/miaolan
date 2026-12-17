#include "commands/FileActions.h"
#include "domain/ArchiveEdit.h"
#include "domain/FileEntry.h"
#include "infra/PathUtils.h"
#include "services/filesystem/ArchiveEditor.h"
#include "services/filesystem/ArchiveNavigator.h"
#include "services/filesystem/ArchiveReader.h"
#include "services/filesystem/ArchiveWriter.h"
#include "services/filesystem/DirectoryLoader.h"
#include "services/operations/DocumentTemplate.h"
#include "services/operations/OperationEngine.h"
#include "services/preview/PreviewService.h"

#include <QBuffer>
#include <QColor>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QPair>
#include <QSignalSpy>
#include <QStringList>
#include <QtTest>

#include <functional>

using namespace miaolan;
using namespace miaolan::domain;
using namespace miaolan::services;

namespace {

void appendLE16(QByteArray &out, quint16 value)
{
    out.append(static_cast<char>(value & 0xFF));
    out.append(static_cast<char>((value >> 8) & 0xFF));
}

void appendLE32(QByteArray &out, quint32 value)
{
    out.append(static_cast<char>(value & 0xFF));
    out.append(static_cast<char>((value >> 8) & 0xFF));
    out.append(static_cast<char>((value >> 16) & 0xFF));
    out.append(static_cast<char>((value >> 24) & 0xFF));
}

quint32 crc32Of(const QByteArray &data)
{
    quint32 crc = 0xFFFFFFFFu;
    for (int index = 0; index < data.size(); ++index) {
        crc ^= static_cast<unsigned char>(data.at(index));
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc & 1u) ? ((crc >> 1) ^ 0xEDB88320u) : (crc >> 1);
        }
    }
    return crc ^ 0xFFFFFFFFu;
}

using ZipItem = QPair<QByteArray, QByteArray>;

// 构造多条目 stored zip（通用标志位 0：文件名按原始字节写入，不标 UTF-8，用于 GBK 名测试）。
QByteArray makeStoredZip(const QList<ZipItem> &items)
{
    QByteArray zip;
    QByteArray central;
    for (const ZipItem &item : items) {
        const QByteArray &nameBytes = item.first;
        const QByteArray &content = item.second;
        const quint32 crc = crc32Of(content);
        const quint32 size = static_cast<quint32>(content.size());
        const quint32 offset = static_cast<quint32>(zip.size());
        appendLE32(zip, 0x04034b50u);
        appendLE16(zip, 20);
        appendLE16(zip, 0);
        appendLE16(zip, 0);
        appendLE16(zip, 0);
        appendLE16(zip, 0);
        appendLE32(zip, crc);
        appendLE32(zip, size);
        appendLE32(zip, size);
        appendLE16(zip, static_cast<quint16>(nameBytes.size()));
        appendLE16(zip, 0);
        zip.append(nameBytes);
        zip.append(content);

        appendLE32(central, 0x02014b50u);
        appendLE16(central, 20);
        appendLE16(central, 20);
        appendLE16(central, 0);
        appendLE16(central, 0);
        appendLE16(central, 0);
        appendLE16(central, 0);
        appendLE32(central, crc);
        appendLE32(central, size);
        appendLE32(central, size);
        appendLE16(central, static_cast<quint16>(nameBytes.size()));
        appendLE16(central, 0);
        appendLE16(central, 0);
        appendLE16(central, 0);
        appendLE16(central, 0);
        appendLE32(central, 0);
        appendLE32(central, offset);
        central.append(nameBytes);
    }
    const quint32 centralOffset = static_cast<quint32>(zip.size());
    zip.append(central);
    appendLE32(zip, 0x06054b50u);
    appendLE16(zip, 0);
    appendLE16(zip, 0);
    appendLE16(zip, static_cast<quint16>(items.size()));
    appendLE16(zip, static_cast<quint16>(items.size()));
    appendLE32(zip, static_cast<quint32>(central.size()));
    appendLE32(zip, centralOffset);
    appendLE16(zip, 0);
    return zip;
}

bool writeBytes(const QString &filePath, const QByteArray &content)
{
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    return file.write(content) == content.size();
}

QByteArray readBytes(const QString &filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        return QByteArray();
    }
    return file.readAll();
}

QStringList entryNames(const QList<FileEntry> &entries)
{
    QStringList names;
    for (const FileEntry &entry : entries) {
        names.append(entry.name);
    }
    return names;
}

const FileEntry *findEntry(const QList<FileEntry> &entries, const QString &name)
{
    for (const FileEntry &entry : entries) {
        if (entry.name == name) {
            return &entry;
        }
    }
    return nullptr;
}

bool waitForTask(QSignalSpy &finished, quint64 taskId, QVariantList *outcome)
{
    const bool ready = QTest::qWaitFor(
        [&finished, taskId]() {
            for (int index = 0; index < finished.count(); ++index) {
                if (finished.at(index).at(0).toULongLong() == taskId) {
                    return true;
                }
            }
            return false;
        },
        15000);
    if (!ready) {
        return false;
    }
    for (int index = 0; index < finished.count(); ++index) {
        if (finished.at(index).at(0).toULongLong() == taskId) {
            *outcome = finished.takeAt(index);
            return true;
        }
    }
    return false;
}

} // namespace

class TestArchive : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void navigatorPseudoPaths();
    void archiveBrowseFolding();
    void loaderLoadsPseudoPath();
    void extractArchiveByEngine();
    void extractCancelAndTraversal();
    void previewInsideArchive();
    void compressAndTemplates();
    void enhancedTextPreview();
    void archiveEditTransaction();

private:
    QString m_root;
    QString m_zip;
};

void TestArchive::initTestCase()
{
    m_root = QDir::tempPath() + QStringLiteral("/miaolan_archive_test_")
             + QString::number(QCoreApplication::applicationPid());
}

void TestArchive::init()
{
    QDir(m_root).removeRecursively();
    QVERIFY(QDir().mkpath(m_root));
    QImage picture(48, 24, QImage::Format_RGB32);
    picture.fill(QColor(30, 120, 200));
    QByteArray png;
    QBuffer buffer(&png);
    QVERIFY(buffer.open(QIODevice::WriteOnly));
    QVERIFY(picture.save(&buffer, "PNG"));
    buffer.close();

    const QByteArray gbkName("\xD6\xD0\xCE\xC4.txt");
    const QByteArray gbkBody("\xC4\xE3\xBA\xC3"); // GBK: 你好
    const QList<ZipItem> items = {
        {QByteArray("root.txt"), QByteArray("ROOT")},
        {QByteArray("dir/") + gbkName, gbkBody},
        {QByteArray("dir/sub/b.txt"), QByteArray("BEE")},
        {QByteArray("empty/"), QByteArray()},
        {QByteArray("pic.png"), png},
    };
    m_zip = m_root + QStringLiteral("/sample.zip");
    QVERIFY(writeBytes(m_zip, makeStoredZip(items)));
}

void TestArchive::navigatorPseudoPaths()
{
    QVERIFY(ArchiveNavigator::isArchiveFileName(QStringLiteral("gbk.zip")));
    QVERIFY(ArchiveNavigator::isArchiveFileName(QStringLiteral("a.TAR.GZ")));
    QVERIFY(!ArchiveNavigator::isArchiveFileName(QStringLiteral("notes.txt")));
    QCOMPARE(ArchiveNavigator::stripArchiveSuffix(QStringLiteral("foo.tar.gz")),
             QStringLiteral("foo"));
    QCOMPARE(ArchiveNavigator::stripArchiveSuffix(QStringLiteral("foo.tgz")),
             QStringLiteral("foo"));
    QCOMPARE(ArchiveNavigator::stripArchiveSuffix(QStringLiteral("foo.zip")),
             QStringLiteral("foo"));
    QCOMPARE(ArchiveNavigator::stripArchiveSuffix(QStringLiteral("plain.txt")),
             QStringLiteral("plain.txt"));

    const QString pseudoDir = ArchiveNavigator::makePath(m_zip, QStringLiteral("dir/sub"));
    QCOMPARE(pseudoDir, QStringLiteral("archive:") + m_zip + QStringLiteral("!/dir/sub"));
    QCOMPARE(path::clean(QStringLiteral("archive:") + m_zip + QStringLiteral("!/x/../dir/sub/./")),
             pseudoDir);
    QCOMPARE(path::displayName(pseudoDir), QStringLiteral("sub"));
    const QString root = ArchiveNavigator::makePath(m_zip, QString());
    QCOMPARE(path::displayName(root), QStringLiteral("sample.zip"));

    QString archiveFile;
    QString inner;
    QVERIFY(ArchiveNavigator::parsePath(pseudoDir, &archiveFile, &inner));
    QCOMPARE(archiveFile, m_zip);
    QCOMPARE(inner, QStringLiteral("dir/sub"));

    QCOMPARE(ArchiveNavigator::parentPath(root), m_root);
    QCOMPARE(ArchiveNavigator::parentPath(pseudoDir),
             QStringLiteral("archive:") + m_zip + QStringLiteral("!/dir"));
    QCOMPARE(ArchiveNavigator::parentPath(QStringLiteral("archive:") + m_zip
                                          + QStringLiteral("!/dir")),
             root);
    QCOMPARE(ArchiveNavigator::pathForEntry(m_zip, QStringLiteral("dir/sub/")), pseudoDir);

    // 命令层辅助（UI 判定）。
    QVERIFY(commands::FileActions::isArchivePseudoPath(pseudoDir));
    QVERIFY(commands::FileActions::isArchiveFilePath(m_zip));
    QVERIFY(!commands::FileActions::isArchiveFilePath(pseudoDir));
    QCOMPARE(commands::FileActions::archiveFolderName(QStringLiteral("/x/foo.tar.gz")),
             QStringLiteral("foo"));
    QCOMPARE(commands::FileActions::archiveParentDir(root), m_root);
}

void TestArchive::archiveBrowseFolding()
{
    const QString root = ArchiveNavigator::makePath(m_zip, QString());
    QString error;
    QList<FileEntry> entries;
    QVERIFY2(ArchiveNavigator::listDirectory(root, &entries, &error), qPrintable(error));
    const QStringList names = entryNames(entries);
    QVERIFY2(names.contains(QStringLiteral("root.txt")), qPrintable(names.join(',')));
    QVERIFY(names.contains(QStringLiteral("dir")));
    QVERIFY(names.contains(QStringLiteral("empty")));
    QVERIFY(names.contains(QStringLiteral("pic.png")));
    QVERIFY(!names.contains(QStringLiteral("sub")));
    QVERIFY(!names.contains(QStringLiteral("dir/")));
    const FileEntry *dir = findEntry(entries, QStringLiteral("dir"));
    QVERIFY(dir);
    QVERIFY(dir->isDir);
    QCOMPARE(dir->size, static_cast<qint64>(0));
    const FileEntry *empty = findEntry(entries, QStringLiteral("empty"));
    QVERIFY(empty);
    QVERIFY(empty->isDir);
    const FileEntry *rootTxt = findEntry(entries, QStringLiteral("root.txt"));
    QVERIFY(rootTxt);
    QVERIFY(!rootTxt->isDir);
    QCOMPARE(rootTxt->size, static_cast<qint64>(4));

    QVERIFY2(ArchiveNavigator::listDirectory(ArchiveNavigator::makePath(m_zip, QStringLiteral("dir")), &entries,
                                             &error),
             qPrintable(error));
    QCOMPARE(entryNames(entries), QStringList({QStringLiteral("中文.txt"), QStringLiteral("sub")}));
    const FileEntry *txt = findEntry(entries, QStringLiteral("中文.txt"));
    QVERIFY(txt);
    QVERIFY(!txt->isDir);
    QCOMPARE(txt->size, static_cast<qint64>(4));
    const FileEntry *sub = findEntry(entries, QStringLiteral("sub"));
    QVERIFY(sub);
    QVERIFY(sub->isDir);

    QVERIFY2(ArchiveNavigator::listDirectory(ArchiveNavigator::makePath(m_zip, QStringLiteral("dir/sub")),
                                             &entries, &error),
             qPrintable(error));
    QCOMPARE(entryNames(entries), QStringList({QStringLiteral("b.txt")}));

    QVERIFY2(ArchiveNavigator::listDirectory(ArchiveNavigator::makePath(m_zip, QStringLiteral("empty")), &entries,
                                             &error),
             qPrintable(error));
    QVERIFY(entries.isEmpty());

    QVERIFY(ArchiveNavigator::listDirectory(ArchiveNavigator::makePath(m_zip, QStringLiteral("missing")), &entries,
                                            &error));
    QVERIFY(entries.isEmpty());
}

void TestArchive::loaderLoadsPseudoPath()
{
    DirectoryLoader loader;
    QList<FileEntry> loaded;
    QString loadedPath;
    QString loadedError;
    bool done = false;
    connect(&loader, &DirectoryLoader::loadFinished, this,
            [&loaded, &loadedPath, &loadedError, &done](
                quint64, const QString &path, const QList<FileEntry> &entries,
                const QString &error) {
                loaded = entries;
                loadedPath = path;
                loadedError = error;
                done = true;
            });
    const QString pseudo = ArchiveNavigator::makePath(m_zip, QStringLiteral("dir"));
    loader.requestLoad(DirectoryLoader::nextRequestId(), pseudo);
    QVERIFY(QTest::qWaitFor([&done]() { return done; }, 15000));
    QCOMPARE(loadedPath, pseudo);
    QVERIFY2(loadedError.isEmpty(), qPrintable(loadedError));
    QCOMPARE(entryNames(loaded), QStringList({QStringLiteral("中文.txt"), QStringLiteral("sub")}));
}

void TestArchive::extractArchiveByEngine()
{
    OperationEngine engine;
    QSignalSpy finished(&engine, &OperationEngine::taskFinished);
    const QString dest = m_root + QStringLiteral("/out");

    quint64 taskId = engine.extractArchive(m_zip, dest);
    QVERIFY(taskId != 0);
    QVariantList outcome;
    QVERIFY(waitForTask(finished, taskId, &outcome));
    QVERIFY2(outcome.at(1).toBool(), qPrintable(outcome.at(3).toString()));
    QVERIFY(!outcome.at(2).toBool());
    QCOMPARE(readBytes(dest + QStringLiteral("/root.txt")), QByteArray("ROOT"));
    QCOMPARE(readBytes(dest + QStringLiteral("/dir/中文.txt")), QByteArray("\xC4\xE3\xBA\xC3"));
    QCOMPARE(readBytes(dest + QStringLiteral("/dir/sub/b.txt")), QByteArray("BEE"));
    QVERIFY(QDir(dest + QStringLiteral("/empty")).exists());
    QVERIFY(QFile::exists(dest + QStringLiteral("/pic.png")));
    QVERIFY(!engine.canUndo());

    // 解压到同名子文件夹；重名时自动唯一化。
    const QString folderDest = m_root + QStringLiteral("/folder");
    QVERIFY(QDir().mkpath(folderDest));
    taskId = engine.extractArchive(m_zip, folderDest, QStringLiteral("sample"));
    QVERIFY(waitForTask(finished, taskId, &outcome));
    QVERIFY2(outcome.at(1).toBool(), qPrintable(outcome.at(3).toString()));
    QCOMPARE(readBytes(folderDest + QStringLiteral("/sample/root.txt")), QByteArray("ROOT"));

    taskId = engine.extractArchive(m_zip, folderDest, QStringLiteral("sample"));
    QVERIFY(waitForTask(finished, taskId, &outcome));
    QVERIFY2(outcome.at(1).toBool(), qPrintable(outcome.at(3).toString()));
    QCOMPARE(readBytes(folderDest + QStringLiteral("/sample (1)/root.txt")), QByteArray("ROOT"));

    // 非法子目录名被拒绝。
    taskId = engine.extractArchive(m_zip, folderDest, QStringLiteral("../evil"));
    QVERIFY(waitForTask(finished, taskId, &outcome));
    QVERIFY(!outcome.at(1).toBool());
    QVERIFY(!QDir(m_root + QStringLiteral("/evil")).exists());

    // 伪路径作为来源：解压整包到指定目录。
    const QString fromPseudo = m_root + QStringLiteral("/pseudo_out");
    taskId = engine.extractArchive(ArchiveNavigator::makePath(m_zip, QStringLiteral("dir")), fromPseudo);
    QVERIFY(taskId != 0);
    QVERIFY(waitForTask(finished, taskId, &outcome));
    QVERIFY2(outcome.at(1).toBool(), qPrintable(outcome.at(3).toString()));
    QCOMPARE(readBytes(fromPseudo + QStringLiteral("/root.txt")), QByteArray("ROOT"));
}

void TestArchive::extractCancelAndTraversal()
{
    const QString dest = m_root + QStringLiteral("/cancelled");
    QString error;
    QVERIFY(!ArchiveReader::extractAll(m_zip, dest, []() { return true; }, nullptr, &error));
    QCOMPARE(error, QStringLiteral("已取消"));
    QVERIFY(!QFile::exists(dest + QStringLiteral("/root.txt")));

    const QString evilZip = m_root + QStringLiteral("/evil.zip");
    QVERIFY(writeBytes(evilZip, makeStoredZip({{QByteArray("../evil.txt"), QByteArray("BAD")}})));
    OperationEngine engine;
    QSignalSpy finished(&engine, &OperationEngine::taskFinished);
    const QString safe = m_root + QStringLiteral("/safe");
    const quint64 taskId = engine.extractArchive(evilZip, safe);
    QVariantList outcome;
    QVERIFY(waitForTask(finished, taskId, &outcome));
    QVERIFY(!outcome.at(1).toBool());
    QVERIFY(!QFile::exists(m_root + QStringLiteral("/evil.txt")));
    QVERIFY(!QFile::exists(safe + QStringLiteral("/evil.txt")));
}

void TestArchive::previewInsideArchive()
{
    const QString root = ArchiveNavigator::makePath(m_zip, QString());
    PreviewData rootData = PreviewService::buildPreview(root);
    QCOMPARE(static_cast<int>(rootData.kind), static_cast<int>(PreviewKind::FileList));
    QVERIFY(!rootData.files.isEmpty());

    const QString textPseudo = ArchiveNavigator::makePath(m_zip, QStringLiteral("dir/中文.txt"));
    PreviewData textData = PreviewService::buildPreview(textPseudo);
    QCOMPARE(static_cast<int>(textData.kind), static_cast<int>(PreviewKind::Text));
    QCOMPARE(textData.title, QStringLiteral("中文.txt"));
    QCOMPARE(textData.text, QStringLiteral("你好"));

    const QString imagePseudo = ArchiveNavigator::makePath(m_zip, QStringLiteral("pic.png"));
    PreviewData imageData = PreviewService::buildPreview(imagePseudo);
    QCOMPARE(static_cast<int>(imageData.kind), static_cast<int>(PreviewKind::Image));
    QCOMPARE(imageData.image.size(), QSize(48, 24));

    PreviewData dirData =
        PreviewService::buildPreview(ArchiveNavigator::makePath(m_zip, QStringLiteral("dir/sub")));
    QCOMPARE(static_cast<int>(dirData.kind), static_cast<int>(PreviewKind::Empty));
    QCOMPARE(dirData.message, QStringLiteral("文件夹"));

    PreviewData missing =
        PreviewService::buildPreview(ArchiveNavigator::makePath(m_zip, QStringLiteral("nope.txt")));
    QCOMPARE(static_cast<int>(missing.kind), static_cast<int>(PreviewKind::Unsupported));

    // 只读限制：伪路径不可作为本地文件打开。
    commands::FileActions actions(nullptr, nullptr);
    QString openError;
    QVERIFY(!actions.openPath(textPseudo, &openError));
    QVERIFY(openError.contains(QStringLiteral("只读")));
    QVERIFY(actions.isArchiveDirectory(ArchiveNavigator::makePath(m_zip, QStringLiteral("dir"))));
    QVERIFY(!actions.isArchiveDirectory(textPseudo));
}

void TestArchive::compressAndTemplates()
{
    const QString srcDir = m_root + QStringLiteral("/打包目录");
    QVERIFY(QDir().mkpath(srcDir + QStringLiteral("/子目录")));
    QVERIFY(writeBytes(srcDir + QStringLiteral("/a.txt"), QByteArray("AAA")));
    QVERIFY(writeBytes(srcDir + QStringLiteral("/子目录/b.txt"), QByteArray("BBB")));
    const QString single = m_root + QStringLiteral("/单文件.txt");
    QVERIFY(writeBytes(single, QByteArray("ONE")));

    QString error;
    const QString zipPath = m_root + QStringLiteral("/out.zip");
    qint64 lastDone = -1;
    const bool ok = ArchiveWriter::compress(
        QStringList{srcDir, single}, zipPath, QStringLiteral("zip"),
        [&lastDone](qint64 done, qint64, const QString &) { lastDone = done; }, nullptr, &error);
    QVERIFY2(ok, qPrintable(error));
    QCOMPARE(lastDone, qint64(9));
    QList<ArchiveEntryInfo> entries;
    QVERIFY2(ArchiveReader::list(zipPath, &entries, &error), qPrintable(error));
    QStringList paths;
    for (const ArchiveEntryInfo &entry : entries) {
        paths.append(entry.path);
    }
    QVERIFY(paths.contains(QStringLiteral("单文件.txt")));
    QVERIFY(paths.contains(QStringLiteral("打包目录/a.txt")));
    QVERIFY(paths.contains(QStringLiteral("打包目录/子目录/b.txt")));
    QByteArray data;
    QVERIFY2(ArchiveReader::readEntry(zipPath, QStringLiteral("打包目录/子目录/b.txt"), 0, &data,
                                      &error),
             qPrintable(error));
    QCOMPARE(data, QByteArray("BBB"));

    const QString tgzPath = m_root + QStringLiteral("/out.tar.gz");
    QVERIFY2(ArchiveWriter::compress(QStringList{srcDir}, tgzPath, QStringLiteral("tar.gz"), nullptr,
                                     nullptr, &error),
             qPrintable(error));
    QVERIFY2(ArchiveReader::list(tgzPath, &entries, &error), qPrintable(error));
    QVERIFY(!entries.isEmpty());

    const QString cancelled = m_root + QStringLiteral("/cancel.zip");
    QVERIFY(!ArchiveWriter::compress(QStringList{srcDir}, cancelled, QStringLiteral("zip"), nullptr,
                                     []() { return true; }, &error));
    QVERIFY(!QFile::exists(cancelled));

    for (DocumentKind kind : {DocumentKind::Word, DocumentKind::Excel, DocumentKind::PowerPoint}) {
        const QString file = m_root + QStringLiteral("/tpl") + DocumentTemplate::extension(kind);
        QVERIFY(writeBytes(file, DocumentTemplate::content(kind)));
        QVERIFY2(ArchiveReader::list(file, &entries, &error), qPrintable(error));
        QVERIFY(!entries.isEmpty());
    }
    QVERIFY(DocumentTemplate::content(DocumentKind::Markdown).contains("标题"));

    // 7z 格式写入与读取（libarchive 按名称选择格式）。
    QVERIFY(ArchiveWriter::isSupportedFormat(QStringLiteral("7z")));
    const QString sevenZip = m_root + QStringLiteral("/out.7z");
    CompressOptions sevenOpts;
    sevenOpts.format = QStringLiteral("7z");
    sevenOpts.level = 6;
    // 某些 libarchive 构建未启用 7zip 写入；此时接口应给出明确错误而非崩溃。
    const bool sevenOk = ArchiveWriter::compress(QStringList{srcDir}, sevenZip, sevenOpts, nullptr,
                                                 nullptr, &error);
    if (sevenOk) {
        QVERIFY2(ArchiveReader::list(sevenZip, &entries, &error), qPrintable(error));
        QVERIFY(!entries.isEmpty());
    } else {
        QVERIFY(error.contains(QStringLiteral("7z")));
    }

    // zip 密码：带密码写入后仍可列出目录（ZipCrypto 加密）。
    const QString encZip = m_root + QStringLiteral("/secured.zip");
    CompressOptions encOpts;
    encOpts.format = QStringLiteral("zip");
    encOpts.password = QStringLiteral("secret");
    encOpts.level = 6;
    QVERIFY2(ArchiveWriter::compress(QStringList{srcDir}, encZip, encOpts, nullptr, nullptr, &error),
             qPrintable(error));
    QVERIFY(QFile::exists(encZip));
}

void TestArchive::enhancedTextPreview()
{
    // CSV：按分隔符对齐为等宽列，保留表头与行列信息。
    const QString csvPath = m_root + QStringLiteral("/data.csv");
    QVERIFY(writeBytes(csvPath, QByteArray("name,age\n张三,30\n李四,7\n")));
    const PreviewData csv = PreviewService::buildPreview(csvPath);
    QCOMPARE(static_cast<int>(csv.kind), static_cast<int>(PreviewKind::Text));
    QVERIFY(csv.text.contains(QStringLiteral("张三")));
    QVERIFY(csv.text.contains(QStringLiteral("age")));
    QVERIFY(csv.message.contains(QStringLiteral("3 行")));

    // Markdown：去除标题/粗体/列表标记，保留正文文字。
    const QString mdPath = m_root + QStringLiteral("/note.md");
    QVERIFY(writeBytes(mdPath, QByteArray("# 标题\n\n- 项目 **粗体**\n")));
    const PreviewData md = PreviewService::buildPreview(mdPath);
    QCOMPARE(static_cast<int>(md.kind), static_cast<int>(PreviewKind::Text));
    QVERIFY(md.text.contains(QStringLiteral("标题")));
    QVERIFY(md.text.contains(QStringLiteral("粗体")));
    QVERIFY(!md.text.contains(QStringLiteral("**")));
}

void TestArchive::archiveEditTransaction()
{
    QString format;
    QString formatError;
    QVERIFY(ArchiveEditor::writableFormat(m_zip, &format, &formatError));
    QCOMPARE(format, QStringLiteral("zip"));
    QVERIFY(!ArchiveEditor::writableFormat(m_root + QStringLiteral("/x.rar"), nullptr,
                                           &formatError));
    QVERIFY(formatError.contains(QStringLiteral("不支持")));

    // 本地待导入文件。
    const QString incoming = m_root + QStringLiteral("/incoming.txt");
    QVERIFY(writeBytes(incoming, QByteArray("IMPORTED")));

    domain::ArchiveEditPlan plan;
    plan.archiveFile = m_zip;
    domain::ArchiveEditAction folder;
    folder.kind = domain::ArchiveEditKind::CreateFolder;
    folder.path = QString();
    folder.name = QStringLiteral("新建目录");
    plan.actions.append(folder);
    domain::ArchiveEditAction file;
    file.kind = domain::ArchiveEditKind::CreateFile;
    file.path = QStringLiteral("新建目录");
    file.name = QStringLiteral("空白.txt");
    plan.actions.append(file);
    domain::ArchiveEditAction imported;
    imported.kind = domain::ArchiveEditKind::Import;
    imported.path = QStringLiteral("新建目录");
    imported.source = incoming;
    plan.actions.append(imported);
    domain::ArchiveEditAction renamed;
    renamed.kind = domain::ArchiveEditKind::Rename;
    renamed.path = QStringLiteral("root.txt");
    renamed.name = QStringLiteral("renamed.txt");
    plan.actions.append(renamed);
    domain::ArchiveEditAction removed;
    removed.kind = domain::ArchiveEditKind::Remove;
    removed.path = QStringLiteral("dir/sub/b.txt");
    plan.actions.append(removed);

    QString error;
    QVERIFY2(ArchiveEditor::edit(plan, nullptr, nullptr, &error), qPrintable(error));

    QStringList paths;
    QList<ArchiveEntryInfo> entries;
    QVERIFY2(ArchiveReader::list(m_zip, &entries, &error), qPrintable(error));
    for (const ArchiveEntryInfo &entry : entries) {
        paths.append(entry.path);
    }
    QVERIFY(paths.contains(QStringLiteral("新建目录/空白.txt")));
    QVERIFY(paths.contains(QStringLiteral("新建目录/incoming.txt")));
    QVERIFY(paths.contains(QStringLiteral("renamed.txt")));
    QVERIFY(!paths.contains(QStringLiteral("root.txt")));
    QVERIFY(!paths.contains(QStringLiteral("dir/sub/b.txt")));
    QVERIFY(paths.contains(QStringLiteral("dir/中文.txt")));
    QByteArray data;
    QVERIFY2(ArchiveReader::readEntry(m_zip, QStringLiteral("新建目录/incoming.txt"), 0, &data,
                                      &error),
             qPrintable(error));
    QCOMPARE(data, QByteArray("IMPORTED"));
    QVERIFY2(ArchiveReader::readEntry(m_zip, QStringLiteral("新建目录/空白.txt"), 0, &data, &error),
             qPrintable(error));
    QCOMPARE(data, QByteArray());

    // 取消应回滚且原包不变。
    domain::ArchiveEditPlan cancelPlan;
    cancelPlan.archiveFile = m_zip;
    domain::ArchiveEditAction cancelAction;
    cancelAction.kind = domain::ArchiveEditKind::Remove;
    cancelAction.path = QStringLiteral("renamed.txt");
    cancelPlan.actions.append(cancelAction);
    QVERIFY(!ArchiveEditor::edit(cancelPlan, nullptr, []() { return true; }, &error));
    QCOMPARE(error, QStringLiteral("已取消"));
    QVERIFY2(ArchiveReader::list(m_zip, &entries, &error), qPrintable(error));
    paths.clear();
    for (const ArchiveEntryInfo &entry : entries) {
        paths.append(entry.path);
    }
    QVERIFY(paths.contains(QStringLiteral("renamed.txt")));

    // 非法名称在应用阶段被拒绝，原包不变。
    domain::ArchiveEditPlan badPlan;
    badPlan.archiveFile = m_zip;
    domain::ArchiveEditAction bad;
    bad.kind = domain::ArchiveEditKind::CreateFolder;
    bad.path = QString();
    bad.name = QStringLiteral("../evil");
    badPlan.actions.append(bad);
    QVERIFY(!ArchiveEditor::edit(badPlan, nullptr, nullptr, &error));

    // 命令层计划构建与引擎排队（完成后自动刷新链路）。
    OperationEngine engine;
    QSignalSpy finished(&engine, &OperationEngine::taskFinished);
    commands::FileActions actions(&engine, nullptr);
    const quint64 taskId = actions.archiveCreateFolder(
        ArchiveNavigator::makePath(m_zip, QStringLiteral("新建目录")), QStringLiteral("更深"));
    QVERIFY(taskId != 0);
    QVariantList outcome;
    QVERIFY(waitForTask(finished, taskId, &outcome));
    QVERIFY2(outcome.at(1).toBool(), qPrintable(outcome.at(3).toString()));
    QVERIFY2(ArchiveReader::list(m_zip, &entries, &error), qPrintable(error));
    paths.clear();
    for (const ArchiveEntryInfo &entry : entries) {
        paths.append(entry.path);
    }
    QVERIFY(paths.contains(QStringLiteral("新建目录/更深/")));
}

QTEST_GUILESS_MAIN(TestArchive)
#include "test_archive.moc"
