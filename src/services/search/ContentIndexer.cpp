#include "services/search/ContentIndexer.h"

#include "services/search/IndexStore.h"

#include <QFile>
#include <QFileInfo>
#include <QSet>
#include <QStringList>
#include <QTextCodec>

namespace miaolan {
namespace services {
namespace {

const QSet<QString> &textExtensions()
{
    static const QSet<QString> extensions = {
        QStringLiteral("txt"),        QStringLiteral("text"),    QStringLiteral("md"),
        QStringLiteral("markdown"),   QStringLiteral("rst"),     QStringLiteral("log"),
        QStringLiteral("csv"),        QStringLiteral("tsv"),     QStringLiteral("json"),
        QStringLiteral("xml"),        QStringLiteral("yaml"),    QStringLiteral("yml"),
        QStringLiteral("ini"),        QStringLiteral("conf"),    QStringLiteral("cfg"),
        QStringLiteral("cnf"),        QStringLiteral("toml"),    QStringLiteral("properties"),
        QStringLiteral("sh"),         QStringLiteral("bash"),    QStringLiteral("zsh"),
        QStringLiteral("py"),         QStringLiteral("js"),      QStringLiteral("ts"),
        QStringLiteral("tsx"),        QStringLiteral("jsx"),     QStringLiteral("c"),
        QStringLiteral("cc"),         QStringLiteral("cpp"),     QStringLiteral("cxx"),
        QStringLiteral("h"),          QStringLiteral("hpp"),     QStringLiteral("hh"),
        QStringLiteral("java"),       QStringLiteral("kt"),      QStringLiteral("go"),
        QStringLiteral("rs"),         QStringLiteral("css"),     QStringLiteral("scss"),
        QStringLiteral("html"),       QStringLiteral("htm"),     QStringLiteral("sql"),
        QStringLiteral("patch"),      QStringLiteral("diff"),    QStringLiteral("desktop"),
        QStringLiteral("service"),    QStringLiteral("tex"),     QStringLiteral("bat"),
        QStringLiteral("ps1"),        QStringLiteral("vue"),
    };
    return extensions;
}

bool hasBinaryMarker(const QByteArray &data)
{
    const int check = qMin(data.size(), 8192);
    for (int i = 0; i < check; ++i) {
        if (data.at(i) == '\0') {
            return true;
        }
    }
    return false;
}

} // namespace

bool ContentIndexer::isTextFile(const QString &fileNameOrPath)
{
    const QString name = QFileInfo(fileNameOrPath).fileName().toLower();
    if (name.isEmpty()) {
        return false;
    }
    const int dot = name.lastIndexOf(QLatin1Char('.'));
    if (dot > 0) {
        return textExtensions().contains(name.mid(dot + 1));
    }
    static const QSet<QString> specialNames = {
        QStringLiteral("makefile"),   QStringLiteral("cmakelists"),
        QStringLiteral("readme"),     QStringLiteral("license"),
        QStringLiteral("changelog"),  QStringLiteral("authors"),
        QStringLiteral("dockerfile"), QStringLiteral("copying"),
    };
    return specialNames.contains(name);
}

QString ContentIndexer::decodeText(const QByteArray &data)
{
    if (data.isEmpty() || hasBinaryMarker(data)) {
        return QString();
    }
    if (QTextCodec *bomCodec = QTextCodec::codecForUtfText(data, nullptr)) {
        return bomCodec->toUnicode(data);
    }
    QTextCodec *utf8 = QTextCodec::codecForName("UTF-8");
    if (utf8) {
        QTextCodec::ConverterState state;
        const QString text = utf8->toUnicode(data.constData(), data.size(), &state);
        if (state.invalidChars == 0) {
            return text;
        }
    }
    QTextCodec *gb = QTextCodec::codecForName("GB18030");
    if (gb) {
        QTextCodec::ConverterState state;
        return gb->toUnicode(data.constData(), data.size(), &state);
    }
    return QString::fromUtf8(data);
}

ContentIndexReport ContentIndexer::indexPending(IndexStore *store, const std::atomic_bool *cancel,
                                                int limitPerRun)
{
    ContentIndexReport report;
    if (!store || !store->isOpen()) {
        return report;
    }
    QVector<domain::ContentCandidate> candidates;
    if (!store->loadContentCandidates(kMaxFileBytes, &candidates, limitPerRun)) {
        return report;
    }
    for (const domain::ContentCandidate &candidate : candidates) {
        if (cancel && cancel->load()) {
            report.cancelled = true;
            break;
        }
        if (!isTextFile(candidate.absPath)) {
            // 非文本类型同样写入空占位，避免每次扫描重复判断。
            if (store->upsertContent(candidate.sourceId, candidate.mtime, candidate.absPath,
                                     QString())) {
                ++report.skipped;
            } else {
                ++report.failed;
            }
            continue;
        }
        QFile file(candidate.absPath);
        if (!file.open(QIODevice::ReadOnly)) {
            ++report.failed;
            continue;
        }
        const QByteArray data = file.read(kMaxFileBytes);
        file.close();
        const QString text = decodeText(data);
        if (!store->upsertContent(candidate.sourceId, candidate.mtime, candidate.absPath, text)) {
            ++report.failed;
            continue;
        }
        if (text.isEmpty()) {
            ++report.skipped;
        } else {
            ++report.indexed;
        }
    }
    return report;
}

} // namespace services
} // namespace miaolan
