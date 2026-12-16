#include "platform/linux/DiscBurner.h"

#include <QFile>
#include <QProcess>
#include <QStandardPaths>
#include <QTextStream>

namespace miaolan {
namespace platform {
namespace {

QString sanitizeLabel(const QString &raw)
{
    QString label;
    for (const QChar &ch : raw) {
        if (ch.isLetterOrNumber() || ch == QLatin1Char('-') || ch == QLatin1Char('_')) {
            label.append(ch);
        } else if (ch.isSpace()) {
            label.append(QLatin1Char('_'));
        }
        if (label.size() >= 32) {
            break;
        }
    }
    return label.isEmpty() ? QStringLiteral("MIAOLAN") : label;
}

bool runTool(const QString &program, const QStringList &arguments, QString *output, QString *error)
{
    QProcess process;
    process.setProcessChannelMode(QProcess::MergedChannels);
    process.start(program, arguments);
    if (!process.waitForStarted(5000)) {
        if (error) {
            *error = QStringLiteral("无法启动 %1").arg(program);
        }
        return false;
    }
    process.waitForFinished(-1);
    const QString log = QString::fromLocal8Bit(process.readAllStandardOutput());
    if (output) {
        *output = log;
    }
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        if (error) {
            *error = QStringLiteral("%1 执行失败（退出码 %2）").arg(program).arg(process.exitCode());
            const QString tail = log.trimmed();
            if (!tail.isEmpty()) {
                error->append(QStringLiteral("：\n") + tail.right(800));
            }
        }
        return false;
    }
    return true;
}

QStringList mapArguments(const QStringList &paths)
{
    QStringList args;
    for (const QString &path : paths) {
        QString base = path;
        while (base.size() > 1 && base.endsWith(QLatin1Char('/'))) {
            base.chop(1);
        }
        const int slash = base.lastIndexOf(QLatin1Char('/'));
        const QString name = slash >= 0 ? base.mid(slash + 1) : base;
        if (name.isEmpty()) {
            continue;
        }
        args << QStringLiteral("-map") << path << (QStringLiteral("/") + name);
    }
    return args;
}

} // namespace

QList<OpticalDrive> DiscBurner::drives()
{
    QList<OpticalDrive> result;
    for (int index = 0; index < 8; ++index) {
        const QString device = QStringLiteral("/dev/sr%1").arg(index);
        if (!QFile::exists(device)) {
            continue;
        }
        OpticalDrive drive;
        drive.device = device;
        QFile modelFile(QStringLiteral("/sys/block/sr%1/device/model").arg(index));
        if (modelFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
            QTextStream stream(&modelFile);
            drive.model = stream.readLine().trimmed();
        }
        result.append(drive);
    }
    return result;
}

QString DiscBurner::isoBackend()
{
    for (const QString &tool : {QStringLiteral("xorriso"), QStringLiteral("genisoimage"),
                                QStringLiteral("mkisofs")}) {
        if (!QStandardPaths::findExecutable(tool).isEmpty()) {
            return tool;
        }
    }
    return QString();
}

QString DiscBurner::burnBackend()
{
    if (!QStandardPaths::findExecutable(QStringLiteral("xorriso")).isEmpty()) {
        return QStringLiteral("xorriso");
    }
    return QString();
}

bool DiscBurner::createIso(const QStringList &paths, const QString &isoPath, const QString &label,
                           QString *output, QString *error)
{
    if (paths.isEmpty()) {
        if (error) {
            *error = QStringLiteral("未选择要写入镜像的项目");
        }
        return false;
    }
    const QString tool = isoBackend();
    if (tool.isEmpty()) {
        if (error) {
            *error = QStringLiteral("未找到 ISO 制作工具，请先安装 xorriso 或 genisoimage。");
        }
        return false;
    }
    const QString volume = sanitizeLabel(label);
    QStringList args;
    if (tool == QStringLiteral("xorriso")) {
        args << QStringLiteral("-as") << QStringLiteral("mkisofs");
    }
    args << QStringLiteral("-J") << QStringLiteral("-R") << QStringLiteral("-V") << volume
         << QStringLiteral("-o") << isoPath;
    args << paths;
    return runTool(tool, args, output, error);
}

bool DiscBurner::burnToDisc(const QStringList &paths, const QString &device, const QString &label,
                            QString *output, QString *error)
{
    if (paths.isEmpty()) {
        if (error) {
            *error = QStringLiteral("未选择要刻录的项目");
        }
        return false;
    }
    if (device.isEmpty()) {
        if (error) {
            *error = QStringLiteral("请选择光驱设备");
        }
        return false;
    }
    if (burnBackend().isEmpty()) {
        if (error) {
            *error = QStringLiteral("未找到刻录工具，请先安装 xorriso（或 brasero / k3b）。");
        }
        return false;
    }
    const QString volume = sanitizeLabel(label);
    QStringList args;
    args << QStringLiteral("-outdev") << device << QStringLiteral("-blank") << QStringLiteral("as_needed")
         << QStringLiteral("-volid") << volume << QStringLiteral("-joliet") << QStringLiteral("on")
         << mapArguments(paths) << QStringLiteral("-commit");
    return runTool(QStringLiteral("xorriso"), args, output, error);
}

} // namespace platform
} // namespace miaolan
