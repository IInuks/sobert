#include "editor.h"
#include "mathengine.h"

#include <QKeyEvent>
#include <QPainter>
#include <QTextBlock>

Editor::Editor(QWidget *parent) : QPlainTextEdit(parent) {
    QFont f("monospace");
    f.setStyleHint(QFont::Monospace);
    f.setPointSize(13);
    setFont(f);
    setTabStopDistance(QFontMetricsF(f).horizontalAdvance(' ') * 4);
    setLineWrapMode(QPlainTextEdit::WidgetWidth);

    connect(this, &QPlainTextEdit::cursorPositionChanged, this, [this] {
        if (pendingBlock >= 0 && textCursor().blockNumber() != pendingBlock) {
            pendingBlock = -1;
            pendingLine.clear();
        }
        viewport()->update();
    });
    connect(this, &QPlainTextEdit::textChanged, this, [this] {
        dismissed = false;
        viewport()->update();
    });
}

QString Editor::liveSuggestion() const {
    QString line = textCursor().block().text();
    QString t = line;
    while (t.endsWith(' ')) t.chop(1);
    if (!t.endsWith('=')) return {};
    t.chop(1);
    // nur nach einem Strich rechnen, nicht über Umformungen hinweg
    int bar = t.lastIndexOf('|');
    if (bar >= 0) return {};
    int prev = t.lastIndexOf('=');
    QString expr = t.mid(prev + 1);
    auto st = math::detectStyle(expr);
    auto r = math::evaluate(expr, st);
    if (!r) return {};
    bool needSpace = st.spaced && !line.endsWith(' ');
    return (needSpace ? " " : "") + *r;
}

QString Editor::ghost() const {
    if (dismissed) return {};
    QTextCursor c = textCursor();
    if (c.hasSelection() || !c.atBlockEnd()) return {};
    QString line = c.block().text();
    if (pendingBlock == c.blockNumber() && pendingLine.startsWith(line) && pendingLine != line)
        return pendingLine.mid(line.size());
    return liveSuggestion();
}

QString Editor::findEquation(int blockNumber, const QString &lineBeforePipe) const {
    if (lineBeforePipe.contains('=')) return lineBeforePipe.trimmed();
    // sonst: letzte Gleichung weiter oben
    for (QTextBlock b = document()->findBlockByNumber(blockNumber - 1); b.isValid(); b = b.previous()) {
        QString t = b.text();
        int bar = t.indexOf('|');
        if (bar >= 0) t = t.left(bar);
        t = t.trimmed();
        while (t.endsWith('=')) { t.chop(1); t = t.trimmed(); }
        if (t.contains('=')) return t;
        if (!t.isEmpty()) break; // anderer Text dazwischen: nicht weitersuchen
    }
    return {};
}

bool Editor::handleEnter() {
    QTextCursor c = textCursor();
    if (c.hasSelection()) return false;
    QTextBlock block = c.block();
    QString line = block.text();

    // Umformung: "a+b=7 | -b" oder "| -b" unter einer Gleichung
    int bar = line.indexOf('|');
    if (bar >= 0) {
        QString eq = findEquation(block.blockNumber(), line.left(bar));
        QString op = line.mid(bar + 1);
        if (eq.isEmpty()) {
            emit hint("Keine Gleichung für die Umformung gefunden");
            return false;
        }
        QString err;
        auto res = math::transform(eq, op, &err);
        c.movePosition(QTextCursor::EndOfBlock);
        c.insertText("\n");
        setTextCursor(c);
        if (res) {
            pendingBlock = c.blockNumber();
            pendingLine = *res;
            emit hint("Tab: Umformung übernehmen");
        } else {
            emit hint(err);
        }
        viewport()->update();
        return true;
    }

    // Abschreiben: "7+b=c =" + Enter kopiert die Gleichung in die nächste Zeile
    QString t = line;
    while (t.endsWith(' ')) t.chop(1);
    if (t.endsWith('=') && liveSuggestion().isEmpty()) {
        t.chop(1);
        t = t.trimmed();
        if (t.contains('=')) {
            c.movePosition(QTextCursor::EndOfBlock);
            c.insertText("\n" + t);
            setTextCursor(c);
            return true;
        }
    }
    return false;
}

void Editor::keyPressEvent(QKeyEvent *e) {
    if (e->key() == Qt::Key_Tab && e->modifiers() == Qt::NoModifier) {
        QString g = ghost();
        if (!g.isEmpty()) {
            textCursor().insertText(g);
            pendingBlock = -1;
            pendingLine.clear();
            return;
        }
    }
    if (e->key() == Qt::Key_Escape && !ghost().isEmpty()) {
        dismissed = true;
        pendingBlock = -1;
        viewport()->update();
        return;
    }
    if ((e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) && e->modifiers() == Qt::NoModifier) {
        if (handleEnter()) return;
    }
    QPlainTextEdit::keyPressEvent(e);
}

void Editor::paintEvent(QPaintEvent *e) {
    QPlainTextEdit::paintEvent(e);
    QString g = ghost();
    if (g.isEmpty()) return;
    QRect r = cursorRect();
    QPainter p(viewport());
    p.setFont(font());
    QColor col = palette().color(QPalette::Text);
    col.setAlphaF(0.4);
    p.setPen(col);
    QFontMetrics fm(font());
    p.drawText(r.left() + 1, r.top() + fm.ascent(), g);
}
