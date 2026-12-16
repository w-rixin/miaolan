#include "commands/FileActions.h"
#include "domain/ImageConversion.h"
#include "services/image/ImageConverter.h"

#include <QColor>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QImageReader>
#include <QTemporaryDir>
#include <QtTest>

using namespace miaolan;
using namespace miaolan::domain;
using namespace miaolan::services;

namespace {

bool saveImage(const QString &path, int width, int height, const QColor &color)
{
    QImage image(width, height, QImage::Format_RGB32);
    if (image.isNull()) {
        return false;
    }
    image.fill(color);
    return image.save(path);
}

QByteArray readAll(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return QByteArray();
    }
    return file.readAll();
}

bool writeText(const QString &path, const QByteArray &data)
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return false;
    }
    return file.write(data) == data.size();
}

} // namespace

class TestImageConvert : public QObject
{
    Q_OBJECT

private slots:
    void normalizeOptions();
    void formatHelpers();
    void outputNames();
    void converterConvertsAndResizes();
    void converterHandlesConflictsAndFailures();
    void fileActionsRejectsArchive();
};

void TestImageConvert::normalizeOptions()
{
    QString error;
    ImageConvertOptions normalized;
    ImageConvertOptions options;
    options.format = ImageFormat::Jpeg;
    options.quality = 0;
    QVERIFY(!normalizeImageConvertOptions(options, &normalized, &error));
    QVERIFY(error.contains(QStringLiteral("质量")));
    QVERIFY(!normalizeImageConvertOptions(options, nullptr, &error));

    options.quality = 101;
    error.clear();
    QVERIFY(!normalizeImageConvertOptions(options, &normalized, &error));
    QVERIFY(error.contains(QStringLiteral("质量")));

    options.quality = 1;
    error.clear();
    QVERIFY2(normalizeImageConvertOptions(options, &normalized, &error), qPrintable(error));
    QCOMPARE(normalized.quality, 1);
    options.quality = 100;
    QVERIFY(normalizeImageConvertOptions(options, &normalized, &error));
    QCOMPARE(normalized.quality, 100);

    options.maxDimension = 5;
    error.clear();
    QVERIFY(!normalizeImageConvertOptions(options, &normalized, &error));
    QVERIFY(error.contains(QStringLiteral("最长边")));
    options.maxDimension = 16385;
    error.clear();
    QVERIFY(!normalizeImageConvertOptions(options, &normalized, &error));
    options.maxDimension = 16;
    error.clear();
    QVERIFY2(normalizeImageConvertOptions(options, &normalized, &error), qPrintable(error));
    QCOMPARE(normalized.maxDimension, 16);
    options.maxDimension = 0;
    QVERIFY(normalizeImageConvertOptions(options, &normalized, &error));
    QCOMPARE(normalized.maxDimension, 0);

    options.outputDir = QStringLiteral("relative/pics");
    error.clear();
    QVERIFY(!normalizeImageConvertOptions(options, &normalized, &error));
    QVERIFY(error.contains(QStringLiteral("绝对路径")));

    options.outputDir = QStringLiteral("/tmp/pics///");
    error.clear();
    QVERIFY2(normalizeImageConvertOptions(options, &normalized, &error), qPrintable(error));
    QCOMPARE(normalized.outputDir, QStringLiteral("/tmp/pics"));

    options.outputDir = QStringLiteral("/");
    QVERIFY(normalizeImageConvertOptions(options, &normalized, &error));
    QCOMPARE(normalized.outputDir, QStringLiteral("/"));

    options.outputDir = QStringLiteral("/tmp/bad\x01");
    error.clear();
    QVERIFY(!normalizeImageConvertOptions(options, &normalized, &error));
    QVERIFY(error.contains(QStringLiteral("无效字符")));

    options.outputDir.clear();
    options.format = static_cast<ImageFormat>(9);
    error.clear();
    QVERIFY(!normalizeImageConvertOptions(options, &normalized, &error));
    QVERIFY(error.contains(QStringLiteral("格式")));
}

void TestImageConvert::formatHelpers()
{
    QCOMPARE(imageFormatKey(ImageFormat::Png), QStringLiteral("png"));
    QCOMPARE(imageFormatKey(ImageFormat::Jpeg), QStringLiteral("jpeg"));
    QCOMPARE(imageFormatKey(ImageFormat::Bmp), QStringLiteral("bmp"));
    QCOMPARE(imageFormatExtension(ImageFormat::Jpeg), QStringLiteral("jpg"));
    QCOMPARE(imageFormatTitle(ImageFormat::Jpeg), QStringLiteral("JPEG"));

    ImageFormat format = ImageFormat::Png;
    QVERIFY(imageFormatFromKey(QStringLiteral(" JPG "), &format));
    QCOMPARE(static_cast<int>(format), static_cast<int>(ImageFormat::Jpeg));
    QVERIFY(imageFormatFromKey(QStringLiteral("png"), &format));
    QCOMPARE(static_cast<int>(format), static_cast<int>(ImageFormat::Png));
    QVERIFY(!imageFormatFromKey(QStringLiteral("gif"), &format));
    QVERIFY(!imageFormatFromKey(QStringLiteral("png"), nullptr));
    QVERIFY(isValidImageFormat(ImageFormat::Bmp));
    QVERIFY(!isValidImageFormat(static_cast<ImageFormat>(7)));
}

void TestImageConvert::outputNames()
{
    QCOMPARE(imageOutputName(QStringLiteral("photo.PNG"), ImageFormat::Jpeg),
             QStringLiteral("photo.jpg"));
    QCOMPARE(imageOutputName(QStringLiteral("archive.tar.gz"), ImageFormat::Bmp),
             QStringLiteral("archive.tar.bmp"));
    QCOMPARE(imageOutputName(QStringLiteral("readme"), ImageFormat::Png),
             QStringLiteral("readme.png"));
    QCOMPARE(imageOutputName(QStringLiteral(".hidden.png"), ImageFormat::Jpeg),
             QStringLiteral(".hidden.jpg"));

    QVERIFY(isConvertibleImageName(QStringLiteral("a.PNG")));
    QVERIFY(isConvertibleImageName(QStringLiteral("scan.tiff")));
    QVERIFY(!isConvertibleImageName(QStringLiteral("notes.txt")));
    QVERIFY(!isConvertibleImageName(QStringLiteral("png")));
    QVERIFY(!isConvertibleImageName(QStringLiteral("photo.")));
    QVERIFY(!isConvertibleImageName(QStringLiteral("clip.heic")));
}

void TestImageConvert::converterConvertsAndResizes()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString wide = temp.path() + QStringLiteral("/wide.png");
    const QString tall = temp.path() + QStringLiteral("/tall.png");
    QVERIFY(saveImage(wide, 320, 200, Qt::red));
    QVERIFY(saveImage(tall, 120, 240, Qt::blue));

    int succeeded = 0;
    int failed = 0;
    QString firstError;
    QString error;
    ImageConvertOptions options;
    options.format = ImageFormat::Jpeg;
    options.quality = 85;
    error = QStringLiteral("stale");
    QVERIFY2(ImageConverter::convert(QStringList{wide, tall}, options, &succeeded, &failed,
                                     &firstError, &error),
             qPrintable(error));
    QVERIFY(error.isEmpty());
    QCOMPARE(succeeded, 2);
    QCOMPARE(failed, 0);
    QVERIFY(firstError.isEmpty());

    const QString wideJpg = temp.path() + QStringLiteral("/wide.jpg");
    const QString tallJpg = temp.path() + QStringLiteral("/tall.jpg");
    QVERIFY(QFile::exists(wideJpg));
    QVERIFY(QFile::exists(tallJpg));
    QImageReader wideReader(wideJpg);
    QCOMPARE(wideReader.format().toLower(), QByteArray("jpeg"));
    QCOMPARE(wideReader.size(), QSize(320, 200));
    QImageReader tallReader(tallJpg);
    QCOMPARE(tallReader.size(), QSize(120, 240));
    QVERIFY(QFile::exists(wide)); // 源文件保留

    // 缩放到最长边不超过 100，输出到不存在的嵌套目录（自动创建）。
    const QString nested = temp.path() + QStringLiteral("/out/nested");
    options.format = ImageFormat::Jpeg;
    options.maxDimension = 100;
    options.outputDir = nested;
    options.overwrite = true;
    succeeded = -1;
    failed = -1;
    error.clear();
    QVERIFY2(ImageConverter::convert(QStringList{wide, tall}, options, &succeeded, &failed,
                                     &firstError, &error),
             qPrintable(error));
    QCOMPARE(succeeded, 2);
    QCOMPARE(failed, 0);
    const QString smallWide = nested + QStringLiteral("/wide.jpg");
    const QString smallTall = nested + QStringLiteral("/tall.jpg");
    QVERIFY(QFile::exists(smallWide));
    QVERIFY(QFile::exists(smallTall));
    QImageReader smallWideReader(smallWide);
    QCOMPARE(smallWideReader.size().width(), 100);
    QVERIFY(smallWideReader.size().height() >= 60 && smallWideReader.size().height() <= 65);
    QImageReader smallTallReader(smallTall);
    QCOMPARE(smallTallReader.size().height(), 100);
    QCOMPARE(smallTallReader.size().width(), 50);

    // BMP 输出。
    options.format = ImageFormat::Bmp;
    options.maxDimension = 0;
    options.outputDir = nested;
    options.overwrite = true;
    error.clear();
    QVERIFY2(ImageConverter::convert(QStringList{wide}, options, &succeeded, &failed, &firstError,
                                     &error),
             qPrintable(error));
    QCOMPARE(succeeded, 1);
    QCOMPARE(failed, 0);
    QImageReader bmpReader(nested + QStringLiteral("/wide.bmp"));
    QCOMPARE(bmpReader.format().toLower(), QByteArray("bmp"));
    QCOMPARE(bmpReader.size(), QSize(320, 200));
}

void TestImageConvert::converterHandlesConflictsAndFailures()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString source = temp.path() + QStringLiteral("/a.png");
    QVERIFY(saveImage(source, 40, 30, Qt::green));
    const QString existing = temp.path() + QStringLiteral("/a.jpg");
    QVERIFY(writeText(existing, QByteArray("existing")));
    const QString notes = temp.path() + QStringLiteral("/notes.txt");
    QVERIFY(writeText(notes, QByteArray("plain text")));
    const QString broken = temp.path() + QStringLiteral("/broken.png");
    QVERIFY(writeText(broken, QByteArray("not an image")));

    int succeeded = 0;
    int failed = 0;
    QString firstError;
    QString error;
    ImageConvertOptions options;
    options.format = ImageFormat::Jpeg;

    // 目标已存在且不允许覆盖：失败且内容不变。
    QVERIFY(ImageConverter::convert(QStringList{source}, options, &succeeded, &failed, &firstError,
                                    &error));
    QCOMPARE(succeeded, 0);
    QCOMPARE(failed, 1);
    QVERIFY(firstError.contains(QStringLiteral("已存在")));
    QCOMPARE(readAll(existing), QByteArray("existing"));

    // 允许覆盖：成功替换为真实 JPEG。
    options.overwrite = true;
    firstError.clear();
    QVERIFY(ImageConverter::convert(QStringList{source}, options, &succeeded, &failed, &firstError,
                                    &error));
    QCOMPARE(succeeded, 1);
    QCOMPARE(failed, 0);
    QImageReader overwritten(existing);
    QCOMPARE(overwritten.format().toLower(), QByteArray("jpeg"));
    QCOMPARE(overwritten.size(), QSize(40, 30));

    // 非图片与损坏图片计入失败，不中断其他项。
    firstError.clear();
    QVERIFY(ImageConverter::convert(QStringList{notes, broken, source}, options, &succeeded, &failed,
                                    &firstError, &error));
    QCOMPARE(succeeded, 1);
    QCOMPARE(failed, 2);
    QVERIFY(firstError.contains(QStringLiteral("notes.txt")));
    QVERIFY(firstError.contains(QStringLiteral("不是支持的图片")));

    firstError.clear();
    QVERIFY(ImageConverter::convert(QStringList{broken}, options, &succeeded, &failed, &firstError,
                                    &error));
    QCOMPARE(succeeded, 0);
    QCOMPARE(failed, 1);
    QVERIFY(firstError.contains(QStringLiteral("broken.png")));

    // 目标格式在源目录下与源同名并且允许覆盖：原地重新编码（PNG -> PNG 缩放）。
    options.format = ImageFormat::Png;
    options.maxDimension = 20;
    options.overwrite = true;
    firstError.clear();
    QVERIFY(ImageConverter::convert(QStringList{source}, options, &succeeded, &failed, &firstError,
                                    &error));
    QCOMPARE(succeeded, 1);
    QCOMPARE(failed, 0);
    QImageReader inPlace(source);
    QCOMPARE(inPlace.size(), QSize(20, 15));

    // 参数/环境错误。
    QVERIFY(!ImageConverter::convert(QStringList(), options, &succeeded, &failed, &firstError,
                                     &error));
    QVERIFY(error.contains(QStringLiteral("未选择")));
    QCOMPARE(succeeded, 0);
    QCOMPARE(failed, 0);

    ImageConvertOptions bad = options;
    bad.quality = 0;
    error.clear();
    QVERIFY(!ImageConverter::convert(QStringList{source}, bad, &succeeded, &failed, &firstError,
                                     &error));
    QVERIFY(error.contains(QStringLiteral("质量")));
    QCOMPARE(succeeded, 0);

    // 源文件不存在：按单项解码失败处理。
    options.maxDimension = 0;
    firstError.clear();
    QVERIFY(ImageConverter::convert(QStringList{temp.path() + QStringLiteral("/missing.png")},
                                    options, &succeeded, &failed, &firstError, &error));
    QCOMPARE(succeeded, 0);
    QCOMPARE(failed, 1);
    QVERIFY(firstError.contains(QStringLiteral("missing.png")));
}

void TestImageConvert::fileActionsRejectsArchive()
{
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString image = temp.path() + QStringLiteral("/pic.png");
    QVERIFY(saveImage(image, 30, 20, Qt::yellow));

    int succeeded = 0;
    int failed = 0;
    QString firstError;
    QString error;
    ImageConvertOptions options;
    options.format = ImageFormat::Jpeg;

    QVERIFY(!commands::FileActions::convertImages(
        QStringList{QStringLiteral("archive:/tmp/demo.zip!/pic.png")}, options, &succeeded, &failed,
        &firstError, &error));
    QVERIFY(error.contains(QStringLiteral("压缩包")));

    error.clear();
    QVERIFY(!commands::FileActions::convertImages(QStringList(), options, &succeeded, &failed,
                                                  &firstError, &error));
    QVERIFY(error.contains(QStringLiteral("未选择")));

    QVERIFY(commands::FileActions::convertImages(QStringList{image}, options, &succeeded, &failed,
                                                 &firstError, &error));
    QCOMPARE(succeeded, 1);
    QCOMPARE(failed, 0);
    QVERIFY(QFile::exists(temp.path() + QStringLiteral("/pic.jpg")));
}

QTEST_GUILESS_MAIN(TestImageConvert)
#include "test_imageconvert.moc"
