#include "commands/TextEditController.h"

#include "infra/TextCodec.h"

#include <QByteArray>
#include <QFile>
#include <QFileInfo>
#include <QIODevice>
#include <QSaveFile>

namespace miaolan {
namespace commands {
namespace {

const QByteArray kUtf8Bom("\xEF\xBB\xBF");

bool hasBinaryBytes(const QByteArray &data)
{
    // NUL 字节是文本的可靠二进制信号；其余控制字节（除 \t \n \r \f \b）少量出现视为二进制。
    if (data.contains('\0')) {
        return true;
    }
    int control = 0;
    for (int i = 0; i < data.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(data.at(i));
        if (c < 0x20 && c != '\t' && c != '\n' && c != '\r' && c != 0x0C && c != 0x08) {
            if (++control > 4) {
                return true;
            }
        }
    }
    return false;
}

} // namespace

QStringList TextEditController::editableExtensions()
{
    static const QStringList exts = QStringList() << QStringLiteral(".txt")
        << QStringLiteral(".md") << QStringLiteral(".markdown") << QStringLiteral(".log")
        << QStringLiteral(".csv") << QStringLiteral(".json") << QStringLiteral(".xml")
        << QStringLiteral(".yaml") << QStringLiteral(".yml") << QStringLiteral(".ini")
        << QStringLiteral(".conf") << QStringLiteral(".cfg") << QStringLiteral(".properties")
        << QStringLiteral(".sh") << QStringLiteral(".bash") << QStringLiteral(".py")
        << QStringLiteral(".js") << QStringLiteral(".ts") << QStringLiteral(".java")
        << QStringLiteral(".cpp") << QStringLiteral(".h") << QStringLiteral(".hpp")
        << QStringLiteral(".c") << QStringLiteral(".cc") << QStringLiteral(".rs")
        << QStringLiteral(".go") << QStringLiteral(".sql") << QStringLiteral(".html")
        << QStringLiteral(".htm") << QStringLiteral(".css") << QStringLiteral(".toml")
        << QStringLiteral(".bat") << QStringLiteral(".ps1") << QStringLiteral(".text");
    return exts;
}

bool TextEditController::isEditableText(const QString &path)
{
    const QString name = QFileInfo(path).fileName().toLower();
    bool knownExt = false;
    for (const QString &ext : editableExtensions()) {
        if (name.endsWith(ext)) {
            knownExt = true;
            break;
        }
    }
    if (!knownExt) {
        return false;
    }
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }
    const QByteArray head = file.read(64 * 1024);
    return !hasBinaryBytes(head);
}

bool TextEditController::read(const QString &path, QString *text, bool *hadBom, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) {
            *error = QStringLiteral("无法读取文件：%1").arg(file.errorString());
        }
        return false;
    }
    const QByteArray raw = file.readAll();
    if (hasBinaryBytes(raw)) {
        if (error) {
            *error = QStringLiteral("该文件含二进制内容，不能用文本编辑器打开。");
        }
        return false;
    }
    if (hadBom) {
        *hadBom = raw.startsWith(kUtf8Bom);
    }
    if (text) {
        *text = infra::decodeTextBytes(raw);
    }
    return true;
}

bool TextEditController::write(const QString &path, const QString &text, bool keepBom,
                               QString *error)
{
    QByteArray out = text.toUtf8();
    if (keepBom && !out.startsWith(kUtf8Bom)) {
        out.prepend(kUtf8Bom);
    }
    QSaveFile file(path);
    file.setDirectWriteFallback(true);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (error) {
            *error = QStringLiteral("无法写入文件：%1").arg(file.errorString());
        }
        return false;
    }
    if (file.write(out) != out.size()) {
        if (error) {
            *error = QStringLiteral("写入文件失败：%1").arg(file.errorString());
        }
        file.cancelWriting();
        return false;
    }
    if (!file.commit()) {
        if (error) {
            *error = QStringLiteral("保存文件失败：%1").arg(file.errorString());
        }
        return false;
    }
    return true;
}

} // namespace commands
} // namespace miaolan
