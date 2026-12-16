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

namespace miaolan {
namespace services {
namespace preview {
namespace {

constexpr int kPreviewCharLimit = 64 * 1024;

domain::PreviewData unsupportedPdf(const QString &title, const QString &message)
{
    domain::PreviewData data;
    data.kind = domain::PreviewKind::Unsupported;
    data.title = title;
    data.message = message;
    return data;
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

} // namespace

domain::PreviewData makePdfPreview(const QString &path)
{
    const QString title = path::displayName(path);
    // 优先渲染首页为图片预览：依次尝试 pdftoppm（poppler）、mutool（mupdf）、gs（ghostscript）。
    QTemporaryDir temp(QDir::tempPath() + QStringLiteral("/miaolan_pdf_XXXXXX"));
    if (temp.isValid()) {
        struct Attempt {
            QString program;
            QStringList arguments;
            QString outputPath;
        };
        QList<Attempt> attempts;
        const QString pdftoppm = QStandardPaths::findExecutable(QStringLiteral("pdftoppm"));
        const QString mutool = QStandardPaths::findExecutable(QStringLiteral("mutool"));
        const QString gs = QStandardPaths::findExecutable(QStringLiteral("gs"));
        if (!pdftoppm.isEmpty()) {
            attempts.append({pdftoppm,
                             {QStringLiteral("-png"), QStringLiteral("-f"), QStringLiteral("1"),
                              QStringLiteral("-l"), QStringLiteral("1"), QStringLiteral("-r"),
                              QStringLiteral("110"), QStringLiteral("-singlefile"), path,
                              temp.path() + QStringLiteral("/poppler")},
                             temp.path() + QStringLiteral("/poppler.png")});
        }
        if (!mutool.isEmpty()) {
            const QString out = temp.path() + QStringLiteral("/mutool.png");
            attempts.append({mutool,
                             {QStringLiteral("draw"), QStringLiteral("-r"), QStringLiteral("110"),
                              QStringLiteral("-o"), out, path, QStringLiteral("1")},
                             out});
        }
        if (!gs.isEmpty()) {
            const QString out = temp.path() + QStringLiteral("/gs.png");
            attempts.append({gs,
                             {QStringLiteral("-q"), QStringLiteral("-dNOPAUSE"),
                              QStringLiteral("-dBATCH"), QStringLiteral("-dSAFER"),
                              QStringLiteral("-sDEVICE=png16m"), QStringLiteral("-r110"),
                              QStringLiteral("-dFirstPage=1"), QStringLiteral("-dLastPage=1"),
                              QStringLiteral("-sOutputFile=%1").arg(out), path},
                             out});
        }
        for (const Attempt &attempt : attempts) {
            QString output;
            QString error;
            if (!runTool(attempt.program, attempt.arguments, &output, &error, 15000)) {
                continue;
            }
            QImage image;
            if (!image.load(attempt.outputPath) || image.isNull()) {
                continue;
            }
            domain::PreviewData data;
            data.kind = domain::PreviewKind::Image;
            data.title = title;
            data.image = image;
            const int pages = pdfPageCount(path);
            if (pages > 1) {
                data.message = QStringLiteral("仅预览第 1 页（共 %1 页）").arg(pages);
            }
            return data;
        }
    }

    // 无法渲染时退回文本提取预览。
    const QString pdftotext = QStandardPaths::findExecutable(QStringLiteral("pdftotext"));
    const QString mutool = QStandardPaths::findExecutable(QStringLiteral("mutool"));
    QString output;
    QString error;
    QString failure;
    bool toolAvailable = false;
    bool toolRan = false;
    if (!pdftotext.isEmpty()) {
        toolAvailable = true;
        if (runTool(pdftotext,
                    QStringList{QStringLiteral("-f"), QStringLiteral("1"), QStringLiteral("-l"),
                                QStringLiteral("5"), QStringLiteral("-layout"), path,
                                QStringLiteral("-")},
                    &output, &error)) {
            toolRan = true;
        } else {
            failure = error;
        }
    }
    if (!toolRan && !mutool.isEmpty()) {
        toolAvailable = true;
        if (runTool(mutool,
                    QStringList{QStringLiteral("draw"), QStringLiteral("-F"), QStringLiteral("txt"),
                                path},
                    &output, &error, 15000)) {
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
    if (data.text.trimmed().isEmpty()) {
        data.message = QStringLiteral("未提取到文本（可能是扫描件）");
    }
    return data;
}

} // namespace preview
} // namespace services
} // namespace miaolan
