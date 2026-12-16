#include "services/preview/PreviewProviders.h"

#include "infra/PathUtils.h"
#include "infra/TextCodec.h"
#include "services/filesystem/ArchiveReader.h"
#include "services/preview/WordDocText.h"

#include <QFile>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QStringList>

namespace miaolan {
namespace services {
namespace preview {
namespace {

constexpr qint64 kTextReadLimit = 1024 * 1024;
constexpr int kPreviewCharLimit = 64 * 1024;

domain::PreviewData unsupported(const QString &title, const QString &message)
{
    domain::PreviewData data;
    data.kind = domain::PreviewKind::Unsupported;
    data.title = title;
    data.message = message;
    return data;
}

QString truncateText(QString text)
{
    if (text.size() > kPreviewCharLimit) {
        text.truncate(kPreviewCharLimit);
    }
    return text;
}

QString unescapeXml(QString text)
{
    text.replace(QStringLiteral("&lt;"), QStringLiteral("<"));
    text.replace(QStringLiteral("&gt;"), QStringLiteral(">"));
    text.replace(QStringLiteral("&quot;"), QStringLiteral("\""));
    text.replace(QStringLiteral("&apos;"), QStringLiteral("'"));
    text.replace(QStringLiteral("&amp;"), QStringLiteral("&"));
    return text;
}

QString xmlToText(const QByteArray &xml)
{
    QString text = QString::fromUtf8(xml);
    text.replace(QStringLiteral("</w:p>"), QStringLiteral("\n"));
    text.replace(QStringLiteral("</a:p>"), QStringLiteral("\n"));
    text.replace(QStringLiteral("</text:p>"), QStringLiteral("\n"));
    text.replace(QStringLiteral("</si>"), QStringLiteral("\n"));
    text.replace(QStringLiteral("</c>"), QStringLiteral("\t"));
    static const QRegularExpression tags(QStringLiteral("<[^>]*>"));
    text.remove(tags);
    return unescapeXml(text).trimmed();
}

bool runTool(const QString &program, const QStringList &arguments, QString *output,
             QString *error, int timeoutMs = 6000)
{
    QProcess process;
    process.start(program, arguments);
    if (!process.waitForStarted(1500)) {
        *error = QStringLiteral("无法启动 %1").arg(program);
        return false;
    }
    if (!process.waitForFinished(timeoutMs)) {
        process.kill();
        process.waitForFinished(500);
        *error = QStringLiteral("%1 处理超时").arg(program);
        return false;
    }
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        const QString stderrText = QString::fromLocal8Bit(process.readAllStandardError())
                                       .trimmed()
                                       .left(200);
        *error = stderrText.isEmpty() ? QStringLiteral("%1 处理失败").arg(program) : stderrText;
        return false;
    }
    *output = infra::decodeTextBytes(process.readAllStandardOutput());
    return true;
}

QString readArchiveText(const QString &archivePath, const QString &entryPath, qint64 limit,
                        QString *error)
{
    QByteArray data;
    if (!ArchiveReader::readEntry(archivePath, entryPath, limit, &data, error)) {
        return QString();
    }
    return xmlToText(data);
}

domain::PreviewData officePreview(const QString &path, const QString &suffix)
{
    const QString title = path::displayName(path);
    QString text;
    QString error;
    if (suffix == QStringLiteral("docx")) {
        text = readArchiveText(path, QStringLiteral("word/document.xml"), 16 * 1024 * 1024,
                               &error);
    } else if (suffix == QStringLiteral("xlsx")) {
        QList<ArchiveEntryInfo> list;
        if (ArchiveReader::list(path, &list, &error)) {
            bool hasSharedStrings = false;
            for (const ArchiveEntryInfo &info : list) {
                if (info.path == QStringLiteral("xl/sharedStrings.xml")) {
                    hasSharedStrings = true;
                    break;
                }
            }
            if (hasSharedStrings) {
                text = readArchiveText(path, QStringLiteral("xl/sharedStrings.xml"),
                                       8 * 1024 * 1024, &error);
            } else {
                text = readArchiveText(path, QStringLiteral("xl/worksheets/sheet1.xml"),
                                       8 * 1024 * 1024, &error);
            }
        }
    } else if (suffix == QStringLiteral("pptx")) {
        QList<ArchiveEntryInfo> list;
        if (ArchiveReader::list(path, &list, &error)) {
            QStringList slides;
            for (const ArchiveEntryInfo &info : list) {
                if (info.path.startsWith(QStringLiteral("ppt/slides/slide"))
                    && info.path.endsWith(QStringLiteral(".xml"))) {
                    slides.append(info.path);
                }
            }
            for (int index = 0; index < slides.size() && index < 20; ++index) {
                const QString part = readArchiveText(path, slides.at(index), 4 * 1024 * 1024,
                                                     &error);
                if (!part.isEmpty()) {
                    text += QStringLiteral("— 第 %1 页 —\n%2\n").arg(index + 1).arg(part);
                }
            }
        }
    } else if (suffix == QStringLiteral("odt") || suffix == QStringLiteral("ods")
               || suffix == QStringLiteral("odp")) {
        text = readArchiveText(path, QStringLiteral("content.xml"), 8 * 1024 * 1024, &error);
    }
    if (text.isEmpty() && !error.isEmpty()) {
        return unsupported(title, QStringLiteral("无法解析文档：%1").arg(error));
    }
    domain::PreviewData data;
    data.kind = domain::PreviewKind::Text;
    data.title = title;
    data.text = truncateText(text);
    if (data.text.isEmpty()) {
        data.message = QStringLiteral("未提取到文本内容");
    }
    return data;
}

bool readFileLimited(const QString &path, qint64 limit, QByteArray *data)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > limit) {
        return false;
    }
    *data = file.readAll();
    return true;
}

domain::PreviewData legacyOfficePreview(const QString &path, const QString &suffix)
{
    const QString title = path::displayName(path);
    // 旧版 Word（.doc）优先使用内置解析，无需安装 antiword。
    if (suffix == QStringLiteral("doc")) {
        QByteArray data;
        QString text;
        QString error;
        if (readFileLimited(path, 64 * 1024 * 1024, &data)
            && extractLegacyDocText(data, &text, &error)) {
            domain::PreviewData parsed;
            parsed.kind = domain::PreviewKind::Text;
            parsed.title = title;
            parsed.text = truncateText(text);
            return parsed;
        }
    }
    QString tool;
    if (suffix == QStringLiteral("doc")) {
        tool = QStringLiteral("antiword");
    } else if (suffix == QStringLiteral("xls")) {
        tool = QStringLiteral("catdoc");
    } else {
        tool = QStringLiteral("catppt");
    }
    QString program = QStandardPaths::findExecutable(tool);
    if (program.isEmpty() && suffix == QStringLiteral("doc")) {
        program = QStandardPaths::findExecutable(QStringLiteral("catdoc"));
    }
    if (program.isEmpty()) {
        if (suffix == QStringLiteral("doc")) {
            return unsupported(
                title, QStringLiteral("无法解析该旧版 Word 文档（安装 antiword 可增强兼容性）"));
        }
        return unsupported(title, QStringLiteral("预览旧版 Office 文件需安装 %1（可选组件）")
                                      .arg(tool));
    }
    QString output;
    QString error;
    if (!runTool(program, QStringList{path}, &output, &error)) {
        return unsupported(title, QStringLiteral("文档文本提取失败：%1").arg(error));
    }
    domain::PreviewData data;
    data.kind = domain::PreviewKind::Text;
    data.title = title;
    data.text = truncateText(output);
    return data;
}

} // namespace

domain::PreviewData makeTextPreviewFromBytes(const QString &title, const QByteArray &sample,
                                             qint64 totalSize)
{
    const int checkLength = qMin(sample.size(), 4096);
    for (int index = 0; index < checkLength; ++index) {
        if (sample.at(index) == '\0') {
            return unsupported(title, QStringLiteral("二进制文件，无法以文本方式预览"));
        }
    }
    domain::PreviewData data;
    data.kind = domain::PreviewKind::Text;
    data.title = title;
    data.text = truncateText(infra::decodeTextBytes(sample));
    if (totalSize > kTextReadLimit) {
        data.message = QStringLiteral("文件较大，仅显示前 1 MB 内容");
    }
    return data;
}

domain::PreviewData makeTextPreview(const QString &path)
{
    const QString title = path::displayName(path);
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return unsupported(title, QStringLiteral("无法读取文件：%1").arg(file.errorString()));
    }
    const QByteArray sample = file.read(kTextReadLimit);
    const qint64 totalSize = file.size();
    file.close();
    return makeTextPreviewFromBytes(title, sample, totalSize);
}

domain::PreviewData makeDocumentPreview(const QString &path, const QString &suffix)
{
    const QString title = path::displayName(path);
    if (suffix == QStringLiteral("pdf")) {
        return makePdfPreview(path);
    }
    if (suffix == QStringLiteral("docx") || suffix == QStringLiteral("xlsx")
        || suffix == QStringLiteral("pptx") || suffix == QStringLiteral("odt")
        || suffix == QStringLiteral("ods") || suffix == QStringLiteral("odp")) {
        return officePreview(path, suffix);
    }
    if (suffix == QStringLiteral("doc") || suffix == QStringLiteral("xls")
        || suffix == QStringLiteral("ppt")) {
        return legacyOfficePreview(path, suffix);
    }
    return unsupported(title, QStringLiteral("不支持的文档类型"));
}

} // namespace preview
} // namespace services
} // namespace miaolan
