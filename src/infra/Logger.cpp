#include "infra/Logger.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QMutex>
#include <QMutexLocker>
#include <QStandardPaths>
#include <cstdio>

namespace miaolan {
namespace logging {
namespace {

QMutex g_mutex;
QFile *g_file = nullptr;

const char *levelName(QtMsgType type)
{
    switch (type) {
    case QtDebugMsg:
        return "DEBUG";
    case QtInfoMsg:
        return "INFO";
    case QtWarningMsg:
        return "WARN";
    case QtCriticalMsg:
        return "CRIT";
    case QtFatalMsg:
        return "FATAL";
    }
    return "LOG";
}

void messageHandler(QtMsgType type, const QMessageLogContext &context, const QString &message)
{
    Q_UNUSED(context);
    const QString line =
        QStringLiteral("[%1] [%2] %3")
            .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz")),
                 QLatin1String(levelName(type)), message);

    QMutexLocker locker(&g_mutex);
    const QByteArray utf8 = line.toUtf8();
    std::fwrite(utf8.constData(), 1, static_cast<size_t>(utf8.size()), stderr);
    std::fputc('\n', stderr);
    std::fflush(stderr);
    if (g_file) {
        g_file->write(utf8);
        g_file->write("\n", 1);
        g_file->flush();
    }
}

} // namespace

void install()
{
    QMutexLocker locker(&g_mutex);
    if (!g_file) {
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation)
                            + QStringLiteral("/logs");
        QDir().mkpath(dir);
        auto *file = new QFile(dir + QStringLiteral("/miaolan.log"));
        if (file->open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
            g_file = file;
        } else {
            delete file;
        }
    }
    qInstallMessageHandler(messageHandler);
}

} // namespace logging
} // namespace miaolan
