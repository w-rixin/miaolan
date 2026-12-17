#include "commands/PreviewController.h"
#include "domain/PreviewData.h"
#include "infra/TextCodec.h"
#include "services/filesystem/ArchiveReader.h"
#include "services/preview/PreviewService.h"
#include "services/preview/ThumbnailCache.h"
#include "services/preview/WordDocText.h"

#include <QColor>
#include <functional>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QSignalSpy>
#include <QtTest>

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

// 构造单条目 stored zip（通用标志位 0，文件名按原始字节写入，不标 UTF-8）。
QByteArray makeStoredZip(const QByteArray &nameBytes, const QByteArray &content)
{
    QByteArray zip;
    const quint32 crc = crc32Of(content);
    const quint32 size = static_cast<quint32>(content.size());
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
    const quint32 centralOffset = static_cast<quint32>(zip.size());
    appendLE32(zip, 0x02014b50u);
    appendLE16(zip, 20);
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
    appendLE16(zip, 0);
    appendLE16(zip, 0);
    appendLE16(zip, 0);
    appendLE32(zip, 0);
    appendLE32(zip, 0);
    zip.append(nameBytes);
    const quint32 centralSize = static_cast<quint32>(zip.size()) - centralOffset;
    appendLE32(zip, 0x06054b50u);
    appendLE16(zip, 0);
    appendLE16(zip, 0);
    appendLE16(zip, 1);
    appendLE16(zip, 1);
    appendLE32(zip, centralSize);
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

void putLE16(QByteArray &out, int offset, quint16 value)
{
    out[offset] = static_cast<char>(value & 0xFF);
    out[offset + 1] = static_cast<char>((value >> 8) & 0xFF);
}

void putLE32(QByteArray &out, int offset, quint32 value)
{
    for (int index = 0; index < 4; ++index) {
        out[offset + index] = static_cast<char>((value >> (index * 8)) & 0xFF);
    }
}

void putDirEntry(QByteArray &dir, int index, const QString &name, int type, quint32 start,
                 quint32 size)
{
    const int base = index * 128;
    const int chars = name.size();
    for (int pos = 0; pos < chars; ++pos) {
        putLE16(dir, base + pos * 2, name.at(pos).unicode());
    }
    putLE16(dir, base + 0x40, static_cast<quint16>((chars + 1) * 2));
    dir[base + 0x42] = static_cast<char>(type);
    putLE32(dir, base + 0x74, start);
    putLE32(dir, base + 0x78, size);
}

// 构造最小 OLE2 复合文档（major 3、512 字节扇区、miniCutoff=0 全部走 FAT），
// WordDocument 流含两段正文：「中文\r」（UTF-16）与「Hi」（压缩 ASCII）。
QByteArray makeLegacyDocBytes()
{
    QByteArray word(0x320, '\0');
    putLE16(word, 0x00, 0xA5EC);
    putLE16(word, 0x02, 0x00C1);
    putLE16(word, 0x0A, 0x0200); // fWhichTblStm=1 → 1Table
    putLE32(word, 0x4C, 5);      // ccpText
    putLE16(word, 0x300, 0x4E2D);
    putLE16(word, 0x302, 0x6587);
    putLE16(word, 0x304, 0x000D);
    word[0x310] = 'H';
    word[0x311] = 'i';

    QByteArray table;
    table.append(static_cast<char>(0x02));
    appendLE32(table, 28);
    appendLE32(table, 0);
    appendLE32(table, 3);
    appendLE32(table, 5);
    appendLE16(table, 0);
    appendLE32(table, 0x300);
    appendLE16(table, 0);
    appendLE16(table, 0);
    appendLE32(table, 0x40000000u | (0x310u * 2));
    appendLE16(table, 0);
    putLE32(word, 0x1A2, 0);
    putLE32(word, 0x1A6, static_cast<quint32>(table.size()));

    QByteArray fat(512, static_cast<char>(0xFF));
    putLE32(fat, 0, 0xFFFFFFFDu);
    putLE32(fat, 4, 0xFFFFFFFEu);
    putLE32(fat, 8, 3);
    putLE32(fat, 12, 0xFFFFFFFEu);
    putLE32(fat, 16, 0xFFFFFFFEu);

    QByteArray dir(512, '\0');
    putDirEntry(dir, 0, QStringLiteral("Root Entry"), 5, 0xFFFFFFFEu, 0);
    putDirEntry(dir, 1, QStringLiteral("WordDocument"), 2, 2, static_cast<quint32>(word.size()));
    putDirEntry(dir, 2, QStringLiteral("1Table"), 2, 4, static_cast<quint32>(table.size()));

    QByteArray header(512, '\0');
    const unsigned char magic[8] = {0xD0, 0xCF, 0x11, 0xE0, 0xA1, 0xB1, 0x1A, 0xE1};
    for (int index = 0; index < 8; ++index) {
        header[index] = static_cast<char>(magic[index]);
    }
    putLE16(header, 0x18, 0x003E);
    putLE16(header, 0x1A, 3);
    putLE16(header, 0x1C, 0xFFFE);
    putLE16(header, 0x1E, 9);
    putLE16(header, 0x20, 6);
    putLE32(header, 0x2C, 1);
    putLE32(header, 0x30, 1);
    putLE32(header, 0x38, 0);
    putLE32(header, 0x3C, 0xFFFFFFFEu);
    putLE32(header, 0x44, 0xFFFFFFFEu);
    putLE32(header, 0x4C, 0);
    for (int index = 1; index < 109; ++index) {
        putLE32(header, 0x4C + index * 4, 0xFFFFFFFFu);
    }

    QByteArray file = header + fat + dir;
    QByteArray wordPadded = word.left(512) + word.mid(512).left(512).leftJustified(512, '\0');
    QByteArray tablePadded = table.leftJustified(512, '\0');
    file += wordPadded + tablePadded;
    return file;
}

} // namespace

class TestPreview : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void textCodec();
    void archiveGbkNames();
    void archiveRejectsTraversal();
    void thumbnailCacheHitAndEvict();
    void previewBuilders();
    void legacyDocPreview();
    void previewControllerKeepsLatest();
    void previewControllerCarriesHighlightTerms();

private:
    QString m_root;
};

void TestPreview::initTestCase()
{
    m_root = QDir::tempPath() + QStringLiteral("/miaolan_preview_test_")
             + QString::number(QCoreApplication::applicationPid());
    QDir(m_root).removeRecursively();
    QVERIFY(QDir().mkpath(m_root));
    qputenv("XDG_CACHE_HOME", (m_root + QStringLiteral("/xdg-cache")).toLocal8Bit());
}

void TestPreview::init()
{
    const QString keep = m_root + QStringLiteral("/xdg-cache");
    QDir(m_root).removeRecursively();
    QVERIFY(QDir().mkpath(m_root));
    Q_UNUSED(keep);
}

void TestPreview::textCodec()
{
    QVERIFY(!infra::isValidUtf8(QByteArray("\xD6\xD0\xCE\xC4")));
    QVERIFY(infra::isValidUtf8(QStringLiteral("中文").toUtf8()));
    QCOMPARE(infra::decodeLegacyName(QByteArray("\xD6\xD0\xCE\xC4")), QStringLiteral("中文"));
    QCOMPARE(infra::decodeLegacyName(QStringLiteral("中文").toUtf8()), QStringLiteral("中文"));
    QCOMPARE(infra::decodeTextBytes(QByteArray("\xEF\xBB\xBF") + QByteArray("abc")),
             QStringLiteral("abc"));
    QByteArray utf16;
    utf16.append(static_cast<char>(0xFF));
    utf16.append(static_cast<char>(0xFE));
    utf16.append('A');
    utf16.append('\0');
    utf16.append('B');
    utf16.append('\0');
    QCOMPARE(infra::decodeTextBytes(utf16), QStringLiteral("AB"));
    QCOMPARE(infra::decodeTextBytes(QByteArray("\xD6\xD0\xCE\xC4")), QStringLiteral("中文"));
}

void TestPreview::archiveGbkNames()
{
    const QString zipPath = m_root + QStringLiteral("/gbk.zip");
    const QByteArray gbkName("\xD6\xD0\xCE\xC4.txt");
    QVERIFY(writeBytes(zipPath, makeStoredZip(gbkName, QByteArray("HELLO"))));
    QVERIFY(ArchiveReader::isArchiveFileName(QStringLiteral("gbk.zip")));
    QVERIFY(!ArchiveReader::isArchiveFileName(QStringLiteral("notarchive.txt")));

    QList<ArchiveEntryInfo> entries;
    QString error;
    QVERIFY2(ArchiveReader::list(zipPath, &entries, &error), qPrintable(error));
    QCOMPARE(entries.size(), 1);
    QCOMPARE(entries.at(0).path, QStringLiteral("中文.txt"));
    QCOMPARE(entries.at(0).size, static_cast<qint64>(5));

    QByteArray data;
    QVERIFY2(ArchiveReader::readEntry(zipPath, QStringLiteral("中文.txt"), 0, &data, &error),
             qPrintable(error));
    QCOMPARE(data, QByteArray("HELLO"));

    const QString dest = m_root + QStringLiteral("/extracted");
    QVERIFY2(ArchiveReader::extractAll(zipPath, dest, std::function<bool()>(), nullptr, &error),
             qPrintable(error));
    QFile extracted(dest + QStringLiteral("/中文.txt"));
    QVERIFY(extracted.open(QIODevice::ReadOnly));
    QCOMPARE(extracted.readAll(), QByteArray("HELLO"));
}

void TestPreview::archiveRejectsTraversal()
{
    const QString zipPath = m_root + QStringLiteral("/evil.zip");
    QVERIFY(writeBytes(zipPath, makeStoredZip(QByteArray("../evil.txt"), QByteArray("BAD"))));
    const QString dest = m_root + QStringLiteral("/safe");
    QString error;
    QVERIFY(!ArchiveReader::extractAll(zipPath, dest, std::function<bool()>(), nullptr, &error));
    QVERIFY(!QFile::exists(m_root + QStringLiteral("/evil.txt")));
    QVERIFY(!QFile::exists(m_root + QStringLiteral("/safe/../evil.txt")));
}

void TestPreview::thumbnailCacheHitAndEvict()
{
    const QString cacheRoot = m_root + QStringLiteral("/xdg-cache");
    QVERIFY(ThumbnailCache::cacheDir().startsWith(cacheRoot));
    const QString source = m_root + QStringLiteral("/source.png");
    QImage image(32, 32, QImage::Format_RGB32);
    image.fill(QColor(200, 10, 10));
    QVERIFY(image.save(source, "PNG"));
    QVERIFY(!ThumbnailCache::cacheKey(source).isEmpty());

    QImage loaded;
    QVERIFY(!ThumbnailCache::lookup(source, &loaded));
    QVERIFY(ThumbnailCache::store(source, image));
    QVERIFY(ThumbnailCache::lookup(source, &loaded));
    QCOMPARE(loaded.size(), image.size());
    QCOMPARE(loaded.pixelColor(1, 1), QColor(200, 10, 10));

    QTest::qWait(30);
    const QString second = m_root + QStringLiteral("/second.png");
    QImage image2(16, 16, QImage::Format_RGB32);
    image2.fill(QColor(10, 200, 10));
    QVERIFY(image2.save(second, "PNG"));
    QVERIFY(ThumbnailCache::store(second, image2));
    QTest::qWait(30);
    const QString third = m_root + QStringLiteral("/third.png");
    QImage image3(8, 8, QImage::Format_RGB32);
    image3.fill(QColor(10, 10, 200));
    QVERIFY(image3.save(third, "PNG"));
    QVERIFY(ThumbnailCache::store(third, image3));
    QVERIFY(ThumbnailCache::totalBytes(ThumbnailCache::cacheDir()) > 0);

    const int removed = ThumbnailCache::evict(ThumbnailCache::cacheDir(), 0);
    QCOMPARE(removed, 3);
    QCOMPARE(ThumbnailCache::totalBytes(ThumbnailCache::cacheDir()), static_cast<qint64>(0));
    QVERIFY(!ThumbnailCache::lookup(second, &loaded));
}

void TestPreview::previewBuilders()
{
    const QString textPath = m_root + QStringLiteral("/hello.txt");
    QVERIFY(writeBytes(textPath, QByteArray("你好，世界")));
    PreviewData textData = PreviewService::buildPreview(textPath);
    QCOMPARE(static_cast<int>(textData.kind), static_cast<int>(PreviewKind::Text));
    QCOMPARE(textData.text, QStringLiteral("你好，世界"));

    const QString imagePath = m_root + QStringLiteral("/pic.png");
    QImage image(48, 24, QImage::Format_RGB32);
    image.fill(QColor(1, 2, 3));
    QVERIFY(image.save(imagePath, "PNG"));
    PreviewData imageData = PreviewService::buildPreview(imagePath);
    QCOMPARE(static_cast<int>(imageData.kind), static_cast<int>(PreviewKind::Image));
    QCOMPARE(imageData.image.size(), QSize(48, 24));

    const QString zipPath = m_root + QStringLiteral("/list.zip");
    QVERIFY(writeBytes(zipPath, makeStoredZip(QByteArray("a.txt"), QByteArray("A"))));
    PreviewData archiveData = PreviewService::buildPreview(zipPath);
    QCOMPARE(static_cast<int>(archiveData.kind), static_cast<int>(PreviewKind::FileList));
    QCOMPARE(archiveData.files.size(), 1);
    QCOMPARE(archiveData.files.at(0).name, QStringLiteral("a.txt"));

    const QString binaryPath = m_root + QStringLiteral("/data.bin");
    QByteArray binary("AB");
    binary.append('\0');
    binary.append("CD");
    QVERIFY(writeBytes(binaryPath, binary));
    PreviewData binaryData = PreviewService::buildPreview(binaryPath);
    QCOMPARE(static_cast<int>(binaryData.kind), static_cast<int>(PreviewKind::Unsupported));
}

void TestPreview::legacyDocPreview()
{
    const QByteArray docBytes = makeLegacyDocBytes();
    QString text;
    QString error;
    QVERIFY2(extractLegacyDocText(docBytes, &text, &error), qPrintable(error));
    QCOMPARE(text, QStringLiteral("中文\nHi"));

    const QString docPath = m_root + QStringLiteral("/legacy.doc");
    QVERIFY(writeBytes(docPath, docBytes));
    const PreviewData data = PreviewService::buildPreview(docPath);
    QCOMPARE(static_cast<int>(data.kind), static_cast<int>(PreviewKind::Text));
    QCOMPARE(data.text, QStringLiteral("中文\nHi"));
}

void TestPreview::previewControllerKeepsLatest()
{
    PreviewService service;
    commands::PreviewController controller(&service);
    QSignalSpy spy(&controller, &commands::PreviewController::previewUpdated);
    const QString first = m_root + QStringLiteral("/first.txt");
    const QString second = m_root + QStringLiteral("/second.txt");
    QVERIFY(writeBytes(first, QByteArray("FIRST-CONTENT")));
    QVERIFY(writeBytes(second, QByteArray("SECOND-CONTENT")));

    controller.requestPreview(first);
    controller.requestPreview(second);
    const quint64 latest = controller.currentSequence();
    const bool ready = QTest::qWaitFor(
        [&spy, latest]() {
            for (int index = 0; index < spy.count(); ++index) {
                if (spy.at(index).at(0).toULongLong() == latest) {
                    return true;
                }
            }
            return false;
        },
        15000);
    QVERIFY(ready);
    for (int index = 0; index < spy.count(); ++index) {
        if (spy.at(index).at(0).toULongLong() == latest) {
            const PreviewData data = spy.at(index).at(1).value<PreviewData>();
            QCOMPARE(data.title, QStringLiteral("second.txt"));
            QCOMPARE(data.text, QStringLiteral("SECOND-CONTENT"));
            return;
        }
    }
    QFAIL("未收到最新预览结果");
}

void TestPreview::previewControllerCarriesHighlightTerms()
{
    PreviewService service;
    commands::PreviewController controller(&service);
    QSignalSpy spy(&controller, &commands::PreviewController::previewUpdated);
    const QString file = m_root + QStringLiteral("/terms.txt");
    QVERIFY(writeBytes(file, QByteArray("alpha beta gamma")));

    controller.requestPreview(file, QStringList{QStringLiteral("beta"), QStringLiteral("gamma")});
    const quint64 latest = controller.currentSequence();
    const bool ready = QTest::qWaitFor(
        [&spy, latest]() {
            for (int index = 0; index < spy.count(); ++index) {
                if (spy.at(index).at(0).toULongLong() == latest) {
                    return true;
                }
            }
            return false;
        },
        15000);
    QVERIFY(ready);
    for (int index = 0; index < spy.count(); ++index) {
        if (spy.at(index).at(0).toULongLong() == latest) {
            const PreviewData data = spy.at(index).at(1).value<PreviewData>();
            QCOMPARE(data.highlightTerms.size(), 2);
            QCOMPARE(data.highlightTerms.first(), QStringLiteral("beta"));
            return;
        }
    }
    QFAIL("未收到带匹配词的预览结果");
}

QTEST_GUILESS_MAIN(TestPreview)
#include "test_preview.moc"
