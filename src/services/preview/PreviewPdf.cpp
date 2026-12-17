#include "services/preview/PreviewProviders.h"

#include "infra/PathUtils.h"
#include "infra/TextCodec.h"

#include <QDir>
#include <QImage>
#include <QList>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QStringList>
#include <QTemporaryDir>

#include <algorithm>

namespace miaolan {
namespace services {
namespace preview {
namespace {

constexpr int kPreviewCharLimit = 64 * 1024;
constexpr int kInitialPages = 6;  // 首次渲染页数：一次进程批量完成
constexpr int kMorePages = 8;     // 每次「加载更多」追加的页数
constexpr int kRenderDpi = 96;    // 预览分辨率（原 110），降低后渲染更快
constexpr int kRenderTimeoutMs = 30000;

domain::PreviewData unsupportedPdf(const QString &title, const QString &message)
{
    domain::PreviewData data;
    data.kind = domain::PreviewKind::Unsupported;
    data.title = title;
    data.message = message;
    return data;
}

bool runTool(const QString &program, const QStringList &arguments, QString *output, QString *error,
             int timeoutMs = 6000)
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

int pdfPageCount(const QString &path)
{
    const QString pdfinfo = QStandardPaths::findExecutable(QStringLiteral("pdfinfo"));
    if (pdfinfo.isEmpty()) {
        return 0;
    }
    QString output;
    QString error;
    if (!runTool(pdfinfo, QStringList{path}, &output, &error, 3000)) {
        return 0;
    }
    static const QRegularExpression pages(QStringLiteral("Pages:\\s*(\\d+)"));
    const QRegularExpressionMatch match = pages.match(output);
    return match.hasMatch() ? match.captured(1).toInt() : 0;
}

int trailingPageNumber(const QString &fileName)
{
    static const QRegularExpression re(QStringLiteral("(\\d+)\\.png$"));
    const QRegularExpressionMatch match = re.match(fileName);
    return match.hasMatch() ? match.captured(1).toInt() : 0;
}

// 按页序号载入某次批量渲染产生的 prefix-N.png 文件。
QList<QImage> loadRenderedPages(const QString &dirPath, const QString &prefix)
{
    QDir dir(dirPath);
    QStringList files =
        dir.entryList(QStringList{prefix + QStringLiteral("-*.png")}, QDir::Files, QDir::Name);
    std::sort(files.begin(), files.end(), [](const QString &left, const QString &right) {
        return trailingPageNumber(left) < trailingPageNumber(right);
    });
    QList<QImage> images;
    for (const QString &fileName : files) {
        QImage image;
        if (image.load(dir.filePath(fileName)) && !image.isNull()) {
            images.append(image);
        }
    }
    return images;
}

struct RenderAttempt {
    QString program;
    QStringList arguments;
    QString filePrefix;
};

domain::PreviewData renderRange(const QString &path, int firstPage, int lastPage, bool append)
{
    const QString title = path::displayName(path);
    const int documentPages = pdfPageCount(path);
    const int first = qMax(1, firstPage);
    const int last = documentPages > 0 ? qMin(lastPage, documentPages) : qMax(first, lastPage);

    // 一次进程渲染整批页面：三种后端均用 -f/-l 或页区间，输出 prefix-N.png。
    QTemporaryDir temp(QDir::tempPath() + QStringLiteral("/miaolan_pdf_XXXXXX"));
    if (temp.isValid()) {
        QList<RenderAttempt> attempts;
        const QString dpi = QString::number(kRenderDpi);
        const QString pdf = path;
        const QString range = QStringLiteral("%1-%2").arg(first).arg(last);
        if (const QString pdftoppm = QStandardPaths::findExecutable(QStringLiteral("pdftoppm"));
            !pdftoppm.isEmpty()) {
            RenderAttempt attempt;
            attempt.program = pdftoppm;
            attempt.arguments << QStringLiteral("-png") << QStringLiteral("-r") << dpi
                              << QStringLiteral("-f") << QString::number(first)
                              << QStringLiteral("-l") << QString::number(last) << pdf
                              << (temp.path() + QStringLiteral("/poppler"));
            attempt.filePrefix = QStringLiteral("poppler");
            attempts.append(attempt);
        }
        if (const QString mutool = QStandardPaths::findExecutable(QStringLiteral("mutool"));
            !mutool.isEmpty()) {
            RenderAttempt attempt;
            attempt.program = mutool;
            attempt.arguments << QStringLiteral("draw") << QStringLiteral("-r") << dpi
                              << QStringLiteral("-o")
                              << (temp.path() + QStringLiteral("/mutool-%d.png")) << pdf << range;
            attempt.filePrefix = QStringLiteral("mutool");
            attempts.append(attempt);
        }
        if (const QString gs = QStandardPaths::findExecutable(QStringLiteral("gs"));
            !gs.isEmpty()) {
            RenderAttempt attempt;
            attempt.program = gs;
            attempt.arguments << QStringLiteral("-q") << QStringLiteral("-dNOPAUSE")
                              << QStringLiteral("-dBATCH") << QStringLiteral("-dSAFER")
                              << QStringLiteral("-sDEVICE=png16m")
                              << (QStringLiteral("-r") + dpi)
                              << (QStringLiteral("-dFirstPage=") + QString::number(first))
                              << (QStringLiteral("-dLastPage=") + QString::number(last))
                              << (QStringLiteral("-sOutputFile=") + temp.path()
                                  + QStringLiteral("/gs-%d.png"))
                              << pdf;
            attempt.filePrefix = QStringLiteral("gs");
            attempts.append(attempt);
        }
        for (const RenderAttempt &attempt : attempts) {
            QString output;
            QString error;
            if (!runTool(attempt.program, attempt.arguments, &output, &error,
                         kRenderTimeoutMs)) {
                continue;
            }
            const QList<QImage> images = loadRenderedPages(temp.path(), attempt.filePrefix);
            if (images.isEmpty()) {
                continue;
            }
            domain::PreviewData data;
            data.kind = domain::PreviewKind::Image;
            data.title = title;
            data.image = images.first();
            data.pages = images;
            data.totalPages = documentPages > 0 ? documentPages : images.size();
            data.appendPages = append;
            const int loadedTo = first + images.size() - 1;
            if (loadedTo < data.totalPages) {
                data.message = append
                                   ? QStringLiteral("已加载第 %1–%2 页（共 %3 页）")
                                         .arg(first)
                                         .arg(loadedTo)
                                         .arg(data.totalPages)
                                   : QStringLiteral("共 %1 页，已加载前 %2 页，可点「加载更多」")
                                         .arg(data.totalPages)
                                         .arg(images.size());
            } else if (append) {
                data.message = QStringLiteral("已加载第 %1–%2 页（共 %3 页）")
                                   .arg(first)
                                   .arg(loadedTo)
                                   .arg(data.totalPages);
            }
            return data;
        }
    }

    // 无法渲染时退回文本提取：按同样的页区间取文本，支持分批追加。
    const QString pdftotext = QStandardPaths::findExecutable(QStringLiteral("pdftotext"));
    const QString mutool = QStandardPaths::findExecutable(QStringLiteral("mutool"));
    QString output;
    QString error;
    QString failure;
    bool toolAvailable = false;
    bool toolRan = false;
    if (!pdftotext.isEmpty()) {
        toolAvailable = true;
        QStringList args;
        args << QStringLiteral("-f") << QString::number(first) << QStringLiteral("-l")
             << QString::number(last) << QStringLiteral("-layout") << path << QStringLiteral("-");
        if (runTool(pdftotext, args, &output, &error, kRenderTimeoutMs)) {
            toolRan = true;
        } else {
            failure = error;
        }
    }
    if (!toolRan && !mutool.isEmpty()) {
        toolAvailable = true;
        QStringList args;
        args << QStringLiteral("draw") << QStringLiteral("-F") << QStringLiteral("txt")
             << QStringLiteral("-o") << QStringLiteral("-") << path
             << (QStringLiteral("%1-%2").arg(first).arg(last));
        if (runTool(mutool, args, &output, &error, kRenderTimeoutMs)) {
            toolRan = true;
        } else {
            failure = error;
        }
    }
    if (!toolRan) {
        if (!toolAvailable) {
            return unsupportedPdf(
                title,
                QStringLiteral("预览 PDF 需安装 poppler-utils（pdftoppm/pdftotext）、"
                               "mupdf-tools 或 ghostscript"));
        }
        return unsupportedPdf(title, QStringLiteral("PDF 文本提取失败：%1").arg(failure));
    }
    domain::PreviewData data;
    data.kind = domain::PreviewKind::Text;
    data.title = title;
    data.text = output.size() > kPreviewCharLimit ? output.left(kPreviewCharLimit) : output;
    data.totalPages = documentPages;
    data.appendPages = append;
    if (data.text.trimmed().isEmpty()) {
        data.message = QStringLiteral("未提取到文本（可能是扫描件）");
    } else if (append) {
        data.message = QStringLiteral("已加载第 %1–%2 页文本").arg(first).arg(last);
    }
    return data;
}

} // namespace

domain::PreviewData makePdfPreview(const QString &path)
{
    return renderRange(path, 1, kInitialPages, false);
}

domain::PreviewData makePdfPreviewRange(const QString &path, int firstPage, int lastPage)
{
    const int last = qMax(firstPage, qMin(lastPage, firstPage + kMorePages - 1));
    return renderRange(path, firstPage, last, true);
}

} // namespace preview
} // namespace services
} // namespace miaolan
