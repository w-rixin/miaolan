#include "ui/preview/PreviewPanel.h"

#include <QColor>
#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QPen>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStringList>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextEdit>
#include <QVBoxLayout>

#include <algorithm>

namespace miaolan {
namespace ui {
namespace {

bool rangesOverlap(int start, int length, const QVector<QPair<int, int>> &others)
{
    for (const QPair<int, int> &other : others) {
        if (start < other.first + other.second && other.first < start + length) {
            return true;
        }
    }
    return false;
}

} // namespace

void PreviewPanel::buildTextMatchBar(QVBoxLayout *textLayout)
{
    m_matchBar = new QWidget(this);
    auto *bar = new QHBoxLayout(m_matchBar);
    bar->setContentsMargins(0, 0, 0, 0);
    bar->setSpacing(4);
    m_prevMatchButton = new QPushButton(QStringLiteral("◀"), m_matchBar);
    m_nextMatchButton = new QPushButton(QStringLiteral("▶"), m_matchBar);
    m_prevMatchButton->setFixedWidth(26);
    m_nextMatchButton->setFixedWidth(26);
    m_prevMatchButton->setToolTip(tr("上一个匹配"));
    m_nextMatchButton->setToolTip(tr("下一个匹配"));
    m_matchLabel = new QLabel(m_matchBar);
    m_matchLabel->setAlignment(Qt::AlignCenter);
    bar->addWidget(m_prevMatchButton);
    bar->addWidget(m_nextMatchButton);
    bar->addWidget(m_matchLabel, 1);
    textLayout->addWidget(m_matchBar);
    connect(m_prevMatchButton, &QPushButton::clicked, this, &PreviewPanel::prevMatch);
    connect(m_nextMatchButton, &QPushButton::clicked, this, &PreviewPanel::nextMatch);
    m_matchBar->setVisible(false);
}

void PreviewPanel::applyTextHighlights()
{
    m_matchRanges.clear();
    m_activeMatch = -1;
    if (!m_textEdit) {
        updateMatchNav();
        return;
    }
    const QString text = m_textEdit->toPlainText();
    for (const QString &term : m_preview.highlightTerms) {
        const QString needle = term.trimmed();
        if (needle.isEmpty()) {
            continue;
        }
        int from = 0;
        while (from < text.size()) {
            const int pos = text.indexOf(needle, from, Qt::CaseInsensitive);
            if (pos < 0) {
                break;
            }
            if (!rangesOverlap(pos, needle.size(), m_matchRanges)) {
                m_matchRanges.append(qMakePair(pos, needle.size()));
            }
            from = pos + qMax(1, needle.size());
        }
    }
    std::sort(m_matchRanges.begin(), m_matchRanges.end(),
              [](const QPair<int, int> &a, const QPair<int, int> &b) {
                  return a.first < b.first;
              });
    if (!m_matchRanges.isEmpty()) {
        m_activeMatch = 0;
    }
    updateMatchNav();
}

void PreviewPanel::updateMatchNav()
{
    const bool hasMatches = !m_matchRanges.isEmpty();
    if (m_matchBar) {
        m_matchBar->setVisible(hasMatches);
    }
    if (m_matchLabel) {
        m_matchLabel->setText(hasMatches ? tr("%1 / %2").arg(m_activeMatch + 1)
                                             .arg(m_matchRanges.size())
                                         : QString());
    }
    if (m_prevMatchButton) {
        m_prevMatchButton->setEnabled(hasMatches);
    }
    if (m_nextMatchButton) {
        m_nextMatchButton->setEnabled(hasMatches);
    }
    if (!m_textEdit) {
        return;
    }
    QList<QTextEdit::ExtraSelection> selections;
    for (int i = 0; i < m_matchRanges.size(); ++i) {
        const int start = m_matchRanges.at(i).first;
        const int length = m_matchRanges.at(i).second;
        QTextCursor cursor(m_textEdit->document());
        cursor.setPosition(start);
        cursor.setPosition(start + length, QTextCursor::KeepAnchor);
        QTextEdit::ExtraSelection selection;
        selection.cursor = cursor;
        selection.format.setBackground(QColor(hasMatches && i == m_activeMatch
                                                  ? QStringLiteral("#FFD54F")
                                                  : QStringLiteral("#FFF2A8")));
        if (hasMatches && i == m_activeMatch) {
            selection.format.setTextOutline(QPen(QColor(QStringLiteral("#C77800")), 1));
            selection.format.setFontWeight(QFont::Bold);
        }
        selections.append(selection);
    }
    m_textEdit->setExtraSelections(selections);
    if (m_activeMatch >= 0 && m_activeMatch < m_matchRanges.size()) {
        const int start = m_matchRanges.at(m_activeMatch).first;
        QTextCursor cursor = m_textEdit->textCursor();
        cursor.setPosition(start);
        m_textEdit->setTextCursor(cursor);
        m_textEdit->ensureCursorVisible();
    }
}

void PreviewPanel::prevMatch()
{
    if (m_matchRanges.isEmpty()) {
        return;
    }
    m_activeMatch = (m_activeMatch - 1 + m_matchRanges.size()) % m_matchRanges.size();
    updateMatchNav();
}

void PreviewPanel::nextMatch()
{
    if (m_matchRanges.isEmpty()) {
        return;
    }
    m_activeMatch = (m_activeMatch + 1) % m_matchRanges.size();
    updateMatchNav();
}

} // namespace ui
} // namespace miaolan
