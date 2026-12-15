#include "services/operations/OperationEngine.h"

#include "infra/PathUtils.h"
#include "services/operations/FileOps.h"

#include <QFile>
#include <QList>
#include <QMutexLocker>
#include <QPair>
#include <QSet>
#include <QStringList>

#include <cerrno>
#include <cstring>
#include <unistd.h>

namespace miaolan {
namespace services {
namespace {

bool validEntryName(const QString &name)
{
    return !name.isEmpty() && name != QStringLiteral(".") && name != QStringLiteral("..")
           && !name.contains(QLatin1Char('/')) && !name.contains(QChar(QLatin1Char('\0')));
}

QString parentOf(const QString &rawPath)
{
    const QString cleaned = path::clean(rawPath);
    const int slash = cleaned.lastIndexOf(QLatin1Char('/'));
    if (slash <= 0) {
        return QStringLiteral("/");
    }
    return cleaned.left(slash);
}

bool waitIfPaused(EngineControl &control)
{
    if (control.pause.load()) {
        QMutexLocker locker(&control.mutex);
        while (control.pause.load() && !control.cancel.load()) {
            control.condition.wait(&control.mutex, 100);
        }
    }
    return control.cancel.load();
}

bool renameRaw(const QString &from, const QString &to, QString *error)
{
    const QByteArray encodedFrom = QFile::encodeName(from);
    const QByteArray encodedTo = QFile::encodeName(to);
    if (::rename(encodedFrom.constData(), encodedTo.constData()) != 0) {
        if (error) {
            *error = QStringLiteral("无法重命名 %1：%2")
                         .arg(from, QString::fromLocal8Bit(std::strerror(errno)));
        }
        return false;
    }
    return true;
}

QString tempNameFor(const QString &dir, int index)
{
    for (int attempt = 0; attempt < 1000; ++attempt) {
        const QString name = QStringLiteral(".miaolan-ren-%1-%2-%3")
                                 .arg(static_cast<qlonglong>(::getpid()))
                                 .arg(index)
                                 .arg(attempt);
        const QString full = path::child(dir, name);
        if (!fileops::pathExists(full)) {
            return full;
        }
    }
    return QString();
}

// 两阶段重命名：先把所有源改到同目录临时名，再改成最终名，避免循环/链式改名互相覆盖。
bool applyRenameMoves(const QList<QPair<QString, QString>> &rawMoves, EngineControl &control,
                      QString *error, bool *cancelled)
{
    if (cancelled) {
        *cancelled = false;
    }
    QList<QPair<QString, QString>> moves;
    QSet<QString> fromSet;
    QSet<QString> toSet;
    for (const QPair<QString, QString> &move : rawMoves) {
        if (move.first == move.second) {
            continue;
        }
        fromSet.insert(move.first);
        if (toSet.contains(move.second)) {
            *error = QStringLiteral("目标名称重复：%1").arg(move.second);
            return false;
        }
        toSet.insert(move.second);
        moves.append(move);
    }
    if (moves.isEmpty()) {
        return true;
    }
    for (const QPair<QString, QString> &move : moves) {
        if (!fileops::pathExists(move.first)) {
            *error = QStringLiteral("项目不存在：%1").arg(move.first);
            return false;
        }
        if (fileops::pathExists(move.second) && !fromSet.contains(move.second)) {
            *error = QStringLiteral("目标已存在：%1").arg(move.second);
            return false;
        }
    }
    if (waitIfPaused(control)) {
        if (cancelled) {
            *cancelled = true;
        }
        return false;
    }

    QList<QString> staged;
    staged.reserve(moves.size());
    for (int index = 0; index < moves.size(); ++index) {
        if (waitIfPaused(control)) {
            for (int rollback = index - 1; rollback >= 0; --rollback) {
                renameRaw(staged.at(rollback), moves.at(rollback).first, nullptr);
            }
            if (cancelled) {
                *cancelled = true;
            }
            return false;
        }
        const QString temp = tempNameFor(parentOf(moves.at(index).first), index);
        if (temp.isEmpty() || !renameRaw(moves.at(index).first, temp, error)) {
            for (int rollback = index - 1; rollback >= 0; --rollback) {
                renameRaw(staged.at(rollback), moves.at(rollback).first, nullptr);
            }
            if (temp.isEmpty()) {
                *error = QStringLiteral("无法生成临时名称");
            }
            return false;
        }
        staged.append(temp);
    }

    for (int index = 0; index < moves.size(); ++index) {
        if (waitIfPaused(control)) {
            for (int rollback = 0; rollback < index; ++rollback) {
                renameRaw(moves.at(rollback).second, moves.at(rollback).first, nullptr);
            }
            for (int rollback = index; rollback < moves.size(); ++rollback) {
                renameRaw(staged.at(rollback), moves.at(rollback).first, nullptr);
            }
            if (cancelled) {
                *cancelled = true;
            }
            return false;
        }
        if (!renameRaw(staged.at(index), moves.at(index).second, error)) {
            for (int rollback = 0; rollback < index; ++rollback) {
                renameRaw(moves.at(rollback).second, moves.at(rollback).first, nullptr);
            }
            renameRaw(staged.at(index), moves.at(index).first, nullptr);
            for (int rollback = index + 1; rollback < moves.size(); ++rollback) {
                renameRaw(staged.at(rollback), moves.at(rollback).first, nullptr);
            }
            return false;
        }
    }
    return true;
}

} // namespace

void OperationEngine::runBatchRename(const OperationTask &task, EngineControl &control,
                                     TaskOutcome &outcome)
{
    if (task.sources.isEmpty() || task.sources.size() != task.newNames.size()) {
        outcome.error = QStringLiteral("批量重命名参数不完整");
        return;
    }
    QList<QPair<QString, QString>> moves;
    QStringList changedFrom;
    QStringList changedTo;
    for (int index = 0; index < task.sources.size(); ++index) {
        const QString &source = task.sources.at(index);
        const QString &newName = task.newNames.at(index);
        if (!validEntryName(newName)) {
            outcome.error = QStringLiteral("名称无效：%1").arg(newName);
            return;
        }
        const QString target = path::child(parentOf(source), newName);
        moves.append(qMakePair(source, target));
        if (target != source) {
            changedFrom.append(source);
            changedTo.append(target);
        }
    }
    QString error;
    bool cancelled = false;
    if (!applyRenameMoves(moves, control, &error, &cancelled)) {
        if (cancelled) {
            outcome.cancelled = true;
            outcome.error = QStringLiteral("已取消");
        } else {
            outcome.error = error;
        }
        return;
    }
    if (!changedFrom.isEmpty()) {
        outcome.undo.kind = domain::OpKind::BatchRename;
        outcome.undo.from = changedFrom;
        outcome.undo.to = changedTo;
        outcome.undo.description = describeTask(task);
        outcome.hasUndo = true;
    }
    outcome.success = true;
}

void OperationEngine::undoBatchRename(const UndoRecord &record, EngineControl &control,
                                      TaskOutcome &outcome)
{
    if (record.from.size() != record.to.size() || record.from.isEmpty()) {
        outcome.error = QStringLiteral("撤销记录不完整");
        return;
    }
    QList<QPair<QString, QString>> moves;
    for (int index = 0; index < record.from.size(); ++index) {
        if (!fileops::pathExists(record.to.at(index))) {
            outcome.error = QStringLiteral("撤销失败：%1 已不存在").arg(record.to.at(index));
            return;
        }
        moves.append(qMakePair(record.to.at(index), record.from.at(index)));
    }
    QString error;
    bool cancelled = false;
    if (!applyRenameMoves(moves, control, &error, &cancelled)) {
        if (cancelled) {
            outcome.cancelled = true;
            outcome.error = QStringLiteral("已取消");
        } else {
            outcome.error = QStringLiteral("撤销失败：%1").arg(error);
        }
        return;
    }
    outcome.success = true;
}

} // namespace services
} // namespace miaolan
