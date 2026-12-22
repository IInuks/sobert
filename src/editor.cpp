#include "editor.h"
#include "decor.h"

#include <QClipboard>
#include <algorithm>
#include <QGuiApplication>
#include <QInputMethodEvent>
#include <set>
#include <QKeyEvent>
#include <QPainter>
#include <QRegularExpression>
#include <QWheelEvent>

// Kommentarzeile "// …": wird nicht gerechnet und trennt die Datei in Abschnitte –
// Variablen von oben gelten darunter nicht mehr
static bool isComment(const QString &line) {
    return line.trimmed().startsWith("//");
}

// Teil der Zeile, mit dem gerechnet wird: ohne "# Kommentar" und ohne die ".." der Unterstreichung
static QString calcPart(const QString &line) {
    QString c = layout::codePart(line);
    if (c.size() != line.size())
        while (!c.isEmpty() && c.back().isSpace()) c.chop(1);
    return layout::stripResultMark(c);
}

namespace {
QColor modeColor(Editor::Mode m, const Theme &t) {
    switch (m) {
    case Editor::Insert: return t.modeInsert;
    case Editor::Visual: case Editor::VisualLine: return t.modeVisual;
    case Editor::Command: case Editor::Search: return t.modeCmd;
    default: return t.modeNormal;
    }
}

QString modeName(Editor::Mode m) {
    switch (m) {
    case Editor::Insert: return "EINFÜGEN";
    case Editor::Visual: return "VISUELL";
    case Editor::VisualLine: return "V-ZEILE";
    case Editor::Command: return "BEFEHL";
    case Editor::Search: return "SUCHE";
    default: return "NORMAL";
    }
}

int charClass(QChar c) {
    if (c.isSpace()) return 0;
    if (c.isLetterOrNumber() || c == '_') return 1;
    return 2;
}

QString leadingWs(const QString &s) {
    int i = 0;
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
    return s.left(i);
}
} // namespace

Editor::Editor(QWidget *parent) : QWidget(parent) {
    fnt = QFont("DejaVu Sans");
    fnt.setPointSizeF(14);
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_InputMethodEnabled);
    setAttribute(Qt::WA_OpaquePaintEvent);
    setCursor(Qt::IBeamCursor);
}

// ================= Inhalt =================

void Editor::setText(const QString &t) {
    QString s = t;
    s.remove('\r');
    lines = s.split('\n');
    if (lines.size() > 1 && lines.last().isEmpty()) lines.removeLast();
    row = col = 0;
    topLine = 0;
    hOffset = 0;
    undoStack.clear();
    redoStack.clear();
    pendingRow = -1;
    liveReset = true;
    layoutCache.clear();
    setMode(Normal);
    setModified(false);
    update();
}

void Editor::setModified(bool m) {
    if (modified == m) return;
    modified = m;
    emit modifiedChanged(m);
    update();
}

void Editor::modify() {
    if (mode_ == Insert) {
        if (!insertDirty) {
            undoStack.push_back(insertStart);
            insertDirty = true;
        }
    } else {
        undoStack.push_back({lines, row, col});
    }
    if (undoStack.size() > 1000) undoStack.erase(undoStack.begin());
    redoStack.clear();
    dismissed = false;
    setModified(true);
}

void Editor::undo() {
    if (undoStack.empty()) { message("Nichts rückgängig zu machen"); return; }
    liveReset = true;
    redoStack.push_back({lines, row, col});
    Snapshot s = undoStack.back();
    undoStack.pop_back();
    lines = s.lines;
    row = s.row;
    col = s.col;
    setModified(true);
    clampCursor();
}

void Editor::redo() {
    if (redoStack.empty()) { message("Nichts wiederherzustellen"); return; }
    liveReset = true;
    undoStack.push_back({lines, row, col});
    Snapshot s = redoStack.back();
    redoStack.pop_back();
    lines = s.lines;
    row = s.row;
    col = s.col;
    setModified(true);
    clampCursor();
}

void Editor::setMode(Mode m) {
    if (mode_ == Insert && m != Insert) {
        insertDirty = false;
        pendingRow = -1;
    }
    if (m == Insert && mode_ != Insert) {
        insertStart = {lines, row, col};
        insertDirty = false;
    }
    if ((m == Visual || m == VisualLine) && mode_ != Visual && mode_ != VisualLine) {
        anchor = {row, col};
        selFromInsert = mode_ == Insert;
    }
    mode_ = m;
    pending.clear();
    count = 0;
    clampCursor();
    update();
}

void Editor::clampCursor() {
    if (lines.isEmpty()) lines << QString();
    row = std::clamp(row, 0, int(lines.size()) - 1);
    int len = lines[row].size();
    int maxc = (mode_ == Insert || mode_ == Command || mode_ == Search) ? len : std::max(0, len - 1);
    col = std::clamp(col, 0, maxc);
}

void Editor::insertText(const QString &t) {
    QStringList parts = t.split('\n');
    QString tail = lines[row].mid(col);
    lines[row] = lines[row].left(col) + parts[0];
    for (int k = 1; k < parts.size(); ++k) {
        lines.insert(row + 1, parts[k]);
        ++row;
    }
    col = lines[row].size();
    lines[row] += tail;
}

QString Editor::rangeText(Pos a, Pos b) const {
    if (a.r == b.r) return lines[a.r].mid(a.c, b.c - a.c);
    QString s = lines[a.r].mid(a.c);
    for (int r = a.r + 1; r < b.r; ++r) s += "\n" + lines[r];
    s += "\n" + lines[b.r].left(b.c);
    return s;
}

void Editor::removeRange(Pos a, Pos b) {
    lines[a.r] = lines[a.r].left(a.c) + lines[b.r].mid(b.c);
    for (int r = b.r; r > a.r; --r) lines.removeAt(r);
    row = a.r;
    col = a.c;
}

void Editor::yank(const QString &t, bool linewise) {
    reg = t;
    regLinewise = linewise;
    QGuiApplication::clipboard()->setText(linewise ? t + "\n" : t);
}

void Editor::paste(bool before) {
    // in einem anderen Programm kopiert? Dann das einfügen
    QString cb = QGuiApplication::clipboard()->text();
    cb.remove('\r');
    if (!cb.isEmpty() && cb != (regLinewise ? reg + "\n" : reg)) {
        regLinewise = cb.endsWith('\n');
        reg = regLinewise ? cb.chopped(1) : cb;
    }
    if (reg.isEmpty() && !regLinewise) { message("Zwischenablage ist leer"); return; }
    int n = std::max(1, count);
    modify();
    if (regLinewise) {
        QStringList ins;
        for (int k = 0; k < n; ++k) ins += reg.split('\n');
        int at = before ? row : row + 1;
        for (int k = 0; k < ins.size(); ++k) lines.insert(at + k, ins[k]);
        row = at;
        col = firstNonBlank(row);
    } else {
        QString t;
        for (int k = 0; k < n; ++k) t += reg;
        if (!before && !lines[row].isEmpty()) col = std::min(int(lines[row].size()), col + 1);
        insertText(t);
        col = std::max(0, col - 1);
    }
    clampCursor();
}

// ================= Markieren (Maus, Umschalt+Pfeile, Strg+A/C/X/V) =================

void Editor::selectionRange(Pos &a, Pos &b, bool *linewise) const {
    a = anchor;
    b = {row, col};
    if (b < a) std::swap(a, b);
    bool lw = mode_ == VisualLine;
    if (lw) {
        a.c = 0;
        b.c = lines[b.r].size();
    } else {
        b.c = std::min(int(lines[b.r].size()), b.c + 1);
    }
    if (linewise) *linewise = lw;
}

void Editor::startSelection() {
    if (mode_ != Visual && mode_ != VisualLine) setMode(Visual);
}

void Editor::endSelection() {
    if (mode_ != Visual && mode_ != VisualLine) return;
    setMode(selFromInsert ? Insert : Normal);
}

void Editor::pasteClipboard() {
    QString t = QGuiApplication::clipboard()->text();
    t.remove('\r');
    if (t.isEmpty()) { message("Zwischenablage ist leer"); return; }
    modify();
    insertText(t);
    if (mode_ != Insert) col = std::max(0, col - 1);
    clampCursor();
}

bool Editor::keySelection(QKeyEvent *e) {
    bool ctrl = e->modifiers() & Qt::ControlModifier;
    bool shift = e->modifiers() & Qt::ShiftModifier;
    bool vis = mode_ == Visual || mode_ == VisualLine;
    int k = e->key();
    int last = lines.size() - 1;

    if (ctrl && k == Qt::Key_A) {
        startSelection();
        mode_ = Visual;
        anchor = {0, 0};
        row = last;
        col = lines[last].size();
        clampCursor();
        message("Alles markiert – Strg+C kopiert, Strg+X schneidet aus");
        return true;
    }
    if (ctrl && (k == Qt::Key_C || k == Qt::Key_X)) {
        if (!vis) { message("Nichts markiert (mit der Maus ziehen oder Umschalt+Pfeile)"); return true; }
        Pos a, b;
        bool lw;
        selectionRange(a, b, &lw);
        if (k == Qt::Key_C) {
            yank(lw ? lines.mid(a.r, b.r - a.r + 1).join('\n') : rangeText(a, b), lw);
            // Einfügemodus: Cursor hinter die Auswahl (wie in normalen Editoren), sonst an den Anfang
            if (selFromInsert && !lw) { row = b.r; col = b.c; }
            else { row = a.r; col = a.c; }
            endSelection();
            message("Kopiert");
            return true;
        }
        modify();
        if (lw) {
            yank(lines.mid(a.r, b.r - a.r + 1).join('\n'), true);
            for (int r = b.r; r >= a.r; --r) lines.removeAt(r);
            if (lines.isEmpty()) lines << QString();
            row = std::min(a.r, int(lines.size()) - 1);
            col = 0;
        } else {
            yank(rangeText(a, b), false);
            removeRange(a, b);
        }
        endSelection();
        clampCursor();
        message("Ausgeschnitten");
        return true;
    }
    if (ctrl && k == Qt::Key_V) {
        if (vis) {
            Pos a, b;
            bool lw;
            selectionRange(a, b, &lw);
            modify();
            if (lw) {
                for (int r = b.r; r > a.r; --r) lines.removeAt(r);
                lines[a.r].clear();
                a.c = 0;
            }
            removeRange(a, a.r == b.r || lw ? Pos{a.r, lw ? 0 : b.c} : b);
            endSelection();
            row = a.r;
            col = a.c;
        }
        pasteClipboard();
        return true;
    }

    // Umschalt+Pfeile markieren
    bool arrow = k == Qt::Key_Left || k == Qt::Key_Right || k == Qt::Key_Up || k == Qt::Key_Down ||
                 k == Qt::Key_Home || k == Qt::Key_End;
    if (shift && !ctrl && arrow && (vis || mode_ == Insert || mode_ == Normal)) {
        if (!vis) {
            int c0 = col;
            bool back = k == Qt::Key_Left || k == Qt::Key_Home || k == Qt::Key_Up;
            setMode(Visual);
            int len = lines[row].size();
            col = back ? std::max(0, c0 - 1) : std::clamp(c0, 0, std::max(0, len - 1));
            anchor = {row, col};
            if (k == Qt::Key_Left || k == Qt::Key_Right) return true; // erstes Zeichen ist markiert
        }
        int len = lines[row].size();
        switch (k) {
        case Qt::Key_Left:
            if (col > 0) --col;
            else if (row > 0) { --row; col = lines[row].size(); }
            break;
        case Qt::Key_Right:
            if (col < len - 1) ++col;
            else if (row < last) { ++row; col = 0; }
            break;
        case Qt::Key_Up: if (row > 0) --row; break;
        case Qt::Key_Down: if (row < last) ++row; break;
        case Qt::Key_Home: col = 0; break;
        case Qt::Key_End: col = len; break;
        }
        clampCursor();
        return true;
    }

    // Auswahl aus dem Einfügemodus: Tippen ersetzt sie, Rücktaste/Entf löscht sie
    if (vis && selFromInsert && !ctrl && !(e->modifiers() & Qt::AltModifier)) {
        bool del = k == Qt::Key_Backspace || k == Qt::Key_Delete;
        QString t = e->text();
        bool typed = !t.isEmpty() && t[0].isPrint();
        if (!del && !typed) return false;
        Pos a, b;
        bool lw;
        selectionRange(a, b, &lw);
        modify();
        if (lw) {
            for (int r = b.r; r > a.r; --r) lines.removeAt(r);
            lines[a.r].clear();
            row = a.r; col = 0;
        } else {
            removeRange(a, b);
        }
        setMode(Insert);
        row = a.r;
        col = lw ? 0 : a.c;
        if (typed) keyInsert(e);
        return true;
    }
    return false;
}

void Editor::deleteLines(int r1, int r2, bool toReg) {
    QStringList cut = lines.mid(r1, r2 - r1 + 1);
    if (toReg) yank(cut.join('\n'), true);
    for (int r = r2; r >= r1; --r) lines.removeAt(r);
    if (lines.isEmpty()) lines << QString();
    row = std::min(r1, int(lines.size()) - 1);
    col = firstNonBlank(row);
}

void Editor::applyOperator(QChar op, const Motion &m) {
    if (!m.ok) return;
    Pos cur{row, col};
    if (m.linewise) {
        int r1 = std::min(cur.r, m.to.r), r2 = std::max(cur.r, m.to.r);
        if (op == 'y') {
            yank(lines.mid(r1, r2 - r1 + 1).join('\n'), true);
            row = r1;
            message(QString("%1 Zeile(n) kopiert").arg(r2 - r1 + 1));
        } else if (op == 'd') {
            modify();
            deleteLines(r1, r2, true);
        } else if (op == 'c') {
            modify();
            QString ind = leadingWs(lines[r1]);
            yank(lines.mid(r1, r2 - r1 + 1).join('\n'), true);
            for (int r = r2; r > r1; --r) lines.removeAt(r);
            lines[r1] = ind;
            row = r1;
            col = ind.size();
            setMode(Insert);
            insertDirty = true;
        }
        clampCursor();
        return;
    }
    Pos a = cur, b = m.to;
    if (b < a) std::swap(a, b);
    if (m.inclusive) b.c = std::min(int(lines[b.r].size()), b.c + 1);
    if (a == b && op != 'c') return;
    QString t = rangeText(a, b);
    if (op == 'y') {
        yank(t, false);
        row = a.r;
        col = a.c;
    } else {
        modify();
        yank(t, false);
        removeRange(a, b);
        if (op == 'c') {
            setMode(Insert);
            insertDirty = true;
            col = a.c;
        }
    }
    clampCursor();
}

void Editor::joinLines(int n) {
    for (int k = 0; k < std::max(1, n - 1); ++k) {
        if (row + 1 >= lines.size()) break;
        QString cur = lines[row];
        while (cur.endsWith(' ')) cur.chop(1);
        QString next = lines[row + 1].trimmed();
        col = cur.size();
        lines[row] = cur + ((cur.isEmpty() || next.isEmpty()) ? "" : " ") + next;
        lines.removeAt(row + 1);
    }
    clampCursor();
}

// ================= Bewegung =================

int Editor::firstNonBlank(int r) const {
    const QString &s = lines[r];
    int i = 0;
    while (i < s.size() && s[i].isSpace()) ++i;
    return std::min(i, std::max(0, int(s.size()) - 1));
}

Editor::Pos Editor::wordForward(Pos p, bool toEnd) const {
    auto cls = [&](Pos q) { return q.c >= lines[q.r].size() ? 0 : charClass(lines[q.r][q.c]); };
    auto adv = [&](Pos &q) {
        if (q.c < lines[q.r].size()) { ++q.c; return true; }
        if (q.r + 1 < lines.size()) { ++q.r; q.c = 0; return true; }
        return false;
    };
    Pos start = p;
    if (toEnd) {
        if (!adv(p)) return p;
        while (cls(p) == 0) if (!adv(p)) return start;
        int k = cls(p);
        for (;;) {
            Pos q = p;
            if (!adv(q) || cls(q) != k) break;
            p = q;
        }
        return p;
    }
    int k = cls(p);
    if (k != 0)
        while (cls(p) == k) if (!adv(p)) return p;
    while (cls(p) == 0) {
        if (lines[p.r].isEmpty() && p.r != start.r) break;
        if (!adv(p)) break;
    }
    return p;
}

Editor::Pos Editor::wordBackward(Pos p) const {
    auto cls = [&](Pos q) { return q.c >= lines[q.r].size() ? 0 : charClass(lines[q.r][q.c]); };
    auto ret = [&](Pos &q) {
        if (q.c > 0) { --q.c; return true; }
        if (q.r > 0) { --q.r; q.c = lines[q.r].size(); return true; }
        return false;
    };
    if (!ret(p)) return p;
    while (cls(p) == 0) {
        if (lines[p.r].isEmpty()) return p;
        if (!ret(p)) return p;
    }
    int k = cls(p);
    for (;;) {
        Pos q = p;
        if (!ret(q) || cls(q) != k) break;
        p = q;
    }
    return p;
}

bool Editor::innerWord(Pos &a, Pos &b) const {
    const QString &s = lines[row];
    if (s.isEmpty()) return false;
    int k = charClass(s[col]);
    int l = col, r = col;
    while (l > 0 && charClass(s[l - 1]) == k) --l;
    while (r < s.size() && charClass(s[r]) == k) ++r;
    a = {row, l};
    b = {row, r};
    return true;
}

Editor::Motion Editor::motion(const QString &k, int n) {
    Motion m;
    m.ok = true;
    Pos p{row, col};
    int last = lines.size() - 1;
    if (k == "h") p.c = std::max(0, col - n);
    else if (k == "l" || k == " ") p.c = std::min(int(lines[row].size()), col + n);
    else if (k == "j") { p.r = std::min(last, row + n); m.linewise = true; }
    else if (k == "k") { p.r = std::max(0, row - n); m.linewise = true; }
    else if (k == "w") { for (int i = 0; i < n; ++i) p = wordForward(p, false); }
    else if (k == "e") { for (int i = 0; i < n; ++i) p = wordForward(p, true); m.inclusive = true; }
    else if (k == "b") { for (int i = 0; i < n; ++i) p = wordBackward(p); }
    else if (k == "0") p.c = 0;
    else if (k == "^") p.c = firstNonBlank(row);
    else if (k == "$") {
        p.r = std::min(last, row + n - 1);
        p.c = std::max(0, int(lines[p.r].size()) - 1);
        m.inclusive = !lines[p.r].isEmpty();
    } else if (k == "G" || k == "gg") {
        p.r = count ? std::clamp(count - 1, 0, last) : (k == "G" ? last : 0);
        p.c = firstNonBlank(p.r);
        m.linewise = true;
    } else if (k == "}") {
        int r = row;
        for (int i = 0; i < n; ++i) {
            ++r;
            while (r < last && !lines[r].trimmed().isEmpty()) ++r;
        }
        p = {std::min(r, last), 0};
        if (p.r == last) p.c = lines[last].size();
    } else if (k == "{") {
        int r = row;
        for (int i = 0; i < n; ++i) {
            --r;
            while (r > 0 && !lines[r].trimmed().isEmpty()) --r;
        }
        p = {std::max(r, 0), 0};
    } else {
        m.ok = false;
    }
    m.to = p;
    return m;
}

void Editor::search(bool forward, bool skipCurrent) {
    if (lastSearch.isEmpty()) { message("Kein Suchbegriff (/ zum Suchen)"); return; }
    int n = lines.size();
    for (int step = 0; step <= n; ++step) {
        int r = forward ? (row + step) % n : ((row - step) % n + n) % n;
        int idx;
        if (forward) {
            int from = step == 0 ? col + (skipCurrent ? 1 : 0) : 0;
            idx = lines[r].indexOf(lastSearch, from, Qt::CaseInsensitive);
        } else {
            int from = step == 0 ? col - 1 : -1;
            idx = (step == 0 && from < 0) ? -1 : lines[r].lastIndexOf(lastSearch, from, Qt::CaseInsensitive);
        }
        if (idx >= 0) {
            if ((forward && (r < row || (r == row && idx <= col && step > 0))) ||
                (!forward && (r > row)))
                message("Suche am Ende, von vorn begonnen");
            row = r;
            col = idx;
            clampCursor();
            return;
        }
    }
    message("Nicht gefunden: " + lastSearch, true);
}

// ================= Tasten =================

void Editor::keyPressEvent(QKeyEvent *e) {
    liveBegin();
    struct LiveEnd {
        Editor *ed;
        ~LiveEnd() { ed->liveRecalc(); ed->liveBegin(); }
    } liveEnd{this};
    if (mode_ != Command && mode_ != Search && pending.isEmpty()) msg.clear();
    bool ctrl = e->modifiers() & Qt::ControlModifier;
    if (e->key() == Qt::Key_F1) { if (onHelp) onHelp(); return; }
    if (e->key() == Qt::Key_F2) { toggleRaw(); return; }
    if (ctrl && e->key() == Qt::Key_K) { if (onCharMenu) onCharMenu(); return; }
    if (ctrl && e->key() == Qt::Key_B) { insertFraction(); return; }
    if (ctrl && e->key() == Qt::Key_Comma) { if (onSettings) onSettings(); return; }
    if (ctrl && e->key() == Qt::Key_S) { if (onSave) onSave({}); update(); return; }
    bool altArrow = (e->modifiers() & Qt::AltModifier) && (e->key() == Qt::Key_Up || e->key() == Qt::Key_Down);
    if (altArrow && mode_ != Command && mode_ != Search) {
        pickResult(e->key() == Qt::Key_Down ? 1 : -1);
        ensureVisible();
        update();
        return;
    }
    bool ctrlArrow = ctrl && !(e->modifiers() & (Qt::AltModifier | Qt::ShiftModifier)) &&
                     (e->key() == Qt::Key_Up || e->key() == Qt::Key_Down);
    if (ctrlArrow && mode_ == Insert && pickRow < 0) {
        auto fx = fixes();
        if (!fx.empty()) {
            int n = int(fx.size());
            int i = (fixIndex() + (e->key() == Qt::Key_Down ? 1 : -1) + n) % n;
            fixIdx = i;
            fixRow = row;
            fixLine = lines[row];
            message(QString("Vorschlag %1/%2:  %3   · Tab übernimmt").arg(i + 1).arg(n).arg(fx[i]));
            update();
            return;
        }
    }
    if (ctrlArrow && mode_ != Command && mode_ != Search) {
        // Strg+↑↓: Ergebnis oder Wert (a=4) einer anderen Zeile grau vorschlagen, Tab fügt ein
        pickResult(e->key() == Qt::Key_Down ? 1 : -1, true);
        ensureVisible();
        update();
        return;
    }
    if (mode_ != Command && mode_ != Search && keySelection(e)) {
        pickRow = -1;
        dropEmptyMark();
        ensureVisible();
        update();
        return;
    }
    if (pickRow >= 0 && !altArrow && !ctrlArrow && e->key() != Qt::Key_Tab && e->key() != Qt::Key_Alt &&
        e->key() != Qt::Key_Control) {
        // Ergebnis-Vorschlag: Esc bricht nur ihn ab, jede andere Taste verwirft ihn und wirkt normal
        pickRow = -1;
        if (e->key() == Qt::Key_Escape) { message("Ergebnis-Vorschlag verworfen"); update(); return; }
    }

    switch (mode_) {
    case Normal: keyNormal(e); break;
    case Insert: keyInsert(e); break;
    case Visual: case VisualLine: keyVisual(e); break;
    case Command: case Search: keyCmdline(e); break;
    }
    dropEmptyMark();
    ensureVisible();
    update();
}

static QString keyName(QKeyEvent *e) {
    switch (e->key()) {
    case Qt::Key_Left: return "h";
    case Qt::Key_Right: return "l";
    case Qt::Key_Up: return "k";
    case Qt::Key_Down: return "j";
    case Qt::Key_Home: return "0";
    case Qt::Key_End: return "$";
    case Qt::Key_Backspace: return "h";
    case Qt::Key_Return: case Qt::Key_Enter: return "\n";
    default: return e->text();
    }
}

void Editor::keyNormal(QKeyEvent *e) {
    bool ctrl = e->modifiers() & Qt::ControlModifier;
    if (e->key() == Qt::Key_Escape) { pending.clear(); count = 0; return; }
    if (ctrl) {
        int half = std::max(1, int(textHeight() / (QFontMetricsF(fnt).height() * 1.4) / 2));
        switch (e->key()) {
        case Qt::Key_R: redo(); break;
        case Qt::Key_D: row = std::min(int(lines.size()) - 1, row + half); topLine += half; break;
        case Qt::Key_U: row = std::max(0, row - half); topLine = std::max(0, topLine - half); break;
        default: break;
        }
        clampCursor();
        topLine = std::clamp(topLine, 0, std::max(0, int(lines.size()) - 1));
        return;
    }
    QString k = keyName(e);
    if (k.isEmpty()) return;

    if (pending == "r") {
        pending.clear();
        if (k == "\n" || !k[0].isPrint() || lines[row].isEmpty()) return;
        int n = std::max(1, count);
        count = 0;
        if (col + n > lines[row].size()) return;
        modify();
        lines[row].replace(col, n, k.repeated(n));
        col += n - 1;
        return;
    }
    if (pending == "z") {
        pending.clear();
        if (k == "z") {
            // Zeile mittig
            double h = textHeight() / 2, acc = 0;
            int t = row;
            while (t > 0 && acc + lineHeight(t - 1) < h) acc += lineHeight(--t);
            topLine = t;
        }
        return;
    }
    if (k.size() == 1 && k[0].isDigit() && (k != "0" || count > 0)) {
        count = std::min(count * 10 + k[0].digitValue(), 99999);
        return;
    }
    int n = std::max(1, count);

    if (!pending.isEmpty() && QString("dcy").contains(pending[0])) {
        QChar op = pending[0];
        Motion m;
        if (pending.size() == 1 && k == QString(op)) {
            m.ok = true;
            m.linewise = true;
            m.to = {std::min(int(lines.size()) - 1, row + n - 1), 0};
        } else if (pending.size() == 1 && (k == "i" || k == "g")) {
            pending += k;
            return;
        } else if (pending.endsWith("i")) {
            Pos a, b;
            if (k == "w" && innerWord(a, b)) {
                row = a.r;
                col = a.c;
                m.ok = true;
                m.to = b;
            }
        } else if (pending.endsWith("g")) {
            if (k == "g") m = motion("gg", n);
        } else {
            QString mk = k;
            if (op == 'c' && mk == "w" && !lines[row].isEmpty() && charClass(lines[row][col]) != 0) mk = "e";
            m = motion(mk, n);
            if (mk == "w" && m.to.r > row) m.to = {row, int(lines[row].size())};
        }
        pending.clear();
        count = 0;
        applyOperator(op, m);
        return;
    }
    if (pending == "g") {
        pending.clear();
        if (k == "g") {
            Motion m = motion("gg", n);
            row = m.to.r;
            col = m.to.c;
        }
        count = 0;
        return;
    }

    // Bewegungen
    if ((k == "h" || k == "l") && !isRaw(row)) {
        for (int i = 0; i < n; ++i) col = stepVisible(col, k == "h" ? -1 : 1);
        count = 0;
        return;
    }
    if (k == "\n") { row = std::min(int(lines.size()) - 1, row + n); col = firstNonBlank(row); count = 0; return; }
    Motion m = motion(k, n);
    if (m.ok) {
        row = m.to.r;
        col = m.to.c;
        count = 0;
        clampCursor();
        return;
    }

    int len = lines[row].size();
    QChar c = k[0];
    if (k.size() != 1) { count = 0; return; }
    switch (c.unicode()) {
    case 'i': setMode(Insert); break;
    case 'a': col = std::min(len, col + (len ? 1 : 0)); setMode(Insert); col = std::min(len, col); break;
    case 'I': col = firstNonBlank(row); setMode(Insert); break;
    case 'A': setMode(Insert); col = len; break;
    case 'o': case 'O': {
        setMode(Insert);
        modify();
        QString ind = leadingWs(lines[row]);
        if (c == 'o') ++row;
        lines.insert(row, ind);
        col = ind.size();
        break;
    }
    case 'x': case 'X': {
        if (!len) break;
        if (c == 'x' && layout::hasResultMark(lines[row]) && col >= len - 2) col = len - 3;
        modify();
        int a = c == 'x' ? col : std::max(0, col - n);
        int b = c == 'x' ? std::min(len, col + n) : col;
        if (a == b) { undoStack.pop_back(); break; }
        yank(lines[row].mid(a, b - a), false);
        lines[row].remove(a, b - a);
        col = a;
        clampCursor();
        break;
    }
    case 'D': applyOperator('d', motion("$", n)); break;
    case 'C': applyOperator('c', motion("$", n)); break;
    case 's': applyOperator('c', motion("l", n)); break;
    case 'S': { Motion lm; lm.ok = lm.linewise = true; lm.to = {std::min(int(lines.size()) - 1, row + n - 1), 0}; applyOperator('c', lm); break; }
    case 'Y': { Motion lm; lm.ok = lm.linewise = true; lm.to = {std::min(int(lines.size()) - 1, row + n - 1), 0}; applyOperator('y', lm); break; }
    case 'd': case 'c': case 'y': case 'g': case 'r': case 'z':
        pending = c;
        return; // count behalten
    case 'p': paste(false); break;
    case 'P': paste(true); break;
    case 'u': undo(); break;
    case 'J': modify(); joinLines(std::max(2, n)); break;
    case '~': {
        if (!len) break;
        modify();
        for (int i = 0; i < n && col < len; ++i, ++col) {
            QChar ch = lines[row][col];
            lines[row][col] = ch.isUpper() ? ch.toLower() : ch.toUpper();
        }
        clampCursor();
        break;
    }
    case 'v': setMode(Visual); break;
    case 'V': setMode(VisualLine); break;
    case ':': setMode(Command); cmdline.clear(); cmdHistPos = -1; break;
    case '/': setMode(Search); cmdline.clear(); break;
    case 'n': for (int i = 0; i < n; ++i) search(true); break;
    case 'N': for (int i = 0; i < n; ++i) search(false); break;
    default: break;
    }
    count = 0;
}

void Editor::keyVisual(QKeyEvent *e) {
    QString k = keyName(e);
    if (e->key() == Qt::Key_Escape || (k == "v" && mode_ == Visual) || (k == "V" && mode_ == VisualLine)) {
        if (e->key() == Qt::Key_Escape) endSelection();
        else setMode(Normal);
        return;
    }
    if (k == "v") { mode_ = Visual; return; }
    if (k == "V") { mode_ = VisualLine; return; }
    if (k.size() == 1 && k[0].isDigit() && (k != "0" || count > 0)) {
        count = std::min(count * 10 + k[0].digitValue(), 99999);
        return;
    }
    int n = std::max(1, count);
    if (pending == "g") {
        pending.clear();
        if (k == "g") { Motion m = motion("gg", n); row = m.to.r; col = m.to.c; }
        count = 0;
        return;
    }
    if (k == "g") { pending = "g"; return; }
    if (k == "o") { std::swap(anchor.r, row); std::swap(anchor.c, col); return; }
    Motion m = motion(k, n);
    if (m.ok) {
        row = m.to.r;
        col = m.to.c;
        count = 0;
        clampCursor();
        return;
    }
    if (k == "d" || k == "x" || k == "y" || k == "c" || k == "s" || k == "J") {
        Pos a = anchor, b{row, col};
        if (b < a) std::swap(a, b);
        bool linewise = mode_ == VisualLine;
        setMode(Normal);
        if (k == "J") {
            row = a.r;
            modify();
            joinLines(std::max(2, b.r - a.r + 1));
            return;
        }
        row = a.r;
        col = linewise ? 0 : a.c;
        Motion vm;
        vm.ok = true;
        vm.linewise = linewise;
        vm.inclusive = !linewise;
        vm.to = b;
        if (!linewise && b.c >= lines[b.r].size()) { vm.inclusive = false; vm.to.c = lines[b.r].size(); }
        QChar op = (k == "x") ? 'd' : (k == "s") ? 'c' : k[0];
        applyOperator(op, vm);
        return;
    }
    count = 0;
}

void Editor::keyInsert(QKeyEvent *e) {
    bool ctrl = e->modifiers() & Qt::ControlModifier;
    int len = lines[row].size();
    if (e->key() == Qt::Key_Escape || (ctrl && e->key() == Qt::Key_BracketLeft)) {
        int c = col;
        setMode(Normal);
        col = std::max(0, c - 1);
        clampCursor();
        return;
    }
    if (ctrl) {
        if (e->key() == Qt::Key_W && col > 0) {
            modify();
            Pos p = wordBackward({row, col});
            int a = p.r == row ? p.c : 0;
            lines[row].remove(a, col - a);
            col = a;
        } else if (e->key() == Qt::Key_U && col > 0) {
            modify();
            lines[row].remove(0, col);
            col = 0;
        }
        return;
    }
    switch (e->key()) {
    case Qt::Key_Tab: {
        if (QString g2 = ghost2(); !g2.isEmpty()) {
            // ± geteilt: Rest der + Zeile und darunter die − Zeile (neue Zeile, nichts überschrieben)
            QString g = ghost();
            modify();
            insertText(g + "\n" + g2);
            pendingRow = -1;
            pendingLine2.clear();
            message("Beide Zeilen übernommen (+ und −)");
            return;
        }
        QString g = ghost();
        if (!g.isEmpty()) {
            bool picked = pickRow >= 0;
            modify();
            if (picked) {
                QString tail = lines[row].mid(col);
                lines[row] = lines[row].left(col) + g + tail;
                col += g.size();
                pickRow = -1;
                message("Ergebnis eingefügt");
                return;
            }
            insertText(g);
            pendingRow = -1;
        } else if (pmOfferHere()) {
            // "+-" -> "±"
            modify();
            lines[row].replace(col - 2, 2, QString(QChar(0x00B1)));
            col -= 1;
        } else if (auto tv = tokenValue()) {
            // @2 / Variable vor dem Cursor durch den Wert ersetzen
            modify();
            lines[row].replace(tv->first, col - tv->first, tv->second);
            col = tv->first + tv->second.size();
        } else if (QString fx = currentFix(); !fx.isEmpty()) {
            // falsche Gleichung durch die gezeigte richtige Variante ersetzen
            modify();
            lines[row] = fx;
            col = lines[row].size();
            fixRow = -1;
            message("Korrektur übernommen");
        } else if (fracOffer()) {
            acceptFrac();
        } else if (auto end = layout::structureEnd(lines[row], col, lopts())) {
            col = *end;
        } else {
            modify();
            insertText("    ");
        }
        return;
    }
    case Qt::Key_Backtab: return;
    case Qt::Key_Return: case Qt::Key_Enter: {
        // am Ende einer doppelt unterstrichenen Zeile: die versteckten ".." bleiben oben
        if (layout::hasResultMark(lines[row]) && col >= lines[row].size() - 2) col = lines[row].size();
        if (handleMathEnter()) return;
        modify();
        QString ind = leadingWs(lines[row]);
        insertText("\n" + ind);
        return;
    }
    case Qt::Key_Backspace:
        if (layout::hasResultMark(lines[row]) && col >= lines[row].size() - 1) {
            // Cursor hinter den versteckten "..": das Zeichen vor den Punkten löschen
            modify();
            lines[row].remove(lines[row].size() - 3, 1);
            col = lines[row].size();
            return;
        }
        if (col > 0) {
            modify();
            const QString &ln = lines[row];
            // leere Hochzahl ^() ganz löschen
            if (col >= 2 && ln.mid(col - 2, 3) == "^()") {
                lines[row].remove(col - 2, 3);
                col -= 2;
                return;
            }
            // leeres Klammerpaar () zusammen löschen
            bool pair = cfg.autoClose && col < ln.size() &&
                        ((ln[col - 1] == '(' && ln[col] == ')') || (ln[col - 1] == '[' && ln[col] == ']'));
            lines[row].remove(col - 1, pair ? 2 : 1);
            --col;
        } else if (row > 0) {
            modify();
            col = lines[row - 1].size();
            lines[row - 1] += lines[row];
            lines.removeAt(row);
            --row;
        }
        return;
    case Qt::Key_Delete:
        if (col < len) { modify(); lines[row].remove(col, 1); }
        else if (row + 1 < lines.size()) { modify(); lines[row] += lines[row + 1]; lines.removeAt(row + 1); }
        return;
    case Qt::Key_Left: col = isRaw(row) ? std::max(0, col - 1) : stepVisible(col, -1); return;
    case Qt::Key_Right: col = isRaw(row) ? std::min(len, col + 1) : stepVisible(col, 1); return;
    case Qt::Key_Up: case Qt::Key_Down: {
        bool down = e->key() == Qt::Key_Down;
        if (auto j = layout::fracJump(lines[row], col, down, lopts())) { col = *j; return; }
        if (!down && row > 0) { --row; clampCursor(); }
        if (down && row + 1 < lines.size()) { ++row; clampCursor(); }
        return;
    }
    case Qt::Key_Home: col = 0; return;
    case Qt::Key_End: col = len; return;
    default: break;
    }
    QString t = e->text();
    if (!t.isEmpty() && t[0].isPrint() && t != "." && layout::hasResultMark(lines[row]) && col >= lines[row].size() - 1)
        col = lines[row].size() - 2; // am Ende einer unterstrichenen Zeile vor die ".." schreiben
    const bool comment = cursorInComment();
    if (t == " " && cfg.spaceExit && !comment) {
        // Leertaste: aus Bruch / Hochzahl heraus
        if (auto end = layout::spaceExit(lines[row], col, lopts())) {
            QString &l = lines[row];
            // "2^1+24+" Leertaste -> 2^(1+24)+ : Rechenzeichen am Ende kommt mit heraus
            if (*end > col && col > 0 && QString("+-*·:/−×").contains(l[col - 1])) {
                modify();
                QChar op = l[col - 1];
                l.remove(col - 1, 1);
                l.insert(*end - 1, op);
                col = *end;
            } else {
                col = *end;
            }
            return;
        }
    }
    if (normalizeInput(t) == "^" && typeCaret()) return;
    if (!t.isEmpty() && t[0].isPrint() && !(e->modifiers() & Qt::AltModifier)) {
        const QString &ln = lines[row];
        QChar next = col < ln.size() ? ln[col] : QChar();
        if (cfg.autoClose && !comment && t.size() == 1 && (t == ")" || t == "]") && next == t[0]) {
            ++col; // schließende Klammer überspringen
            if (t == "]" && col < ln.size() && ln[col] == '(' && col >= 2) col += 1; // √[3] -> in die Wurzel
            return;
        }
        if (cfg.autoClose && !comment && t == "=" && (next == ')' || next == ']')) {
            // "=" gehört hinter die Klammern: √(30²+5² |) -> √(30²+5²) =
            QString &l = lines[row];
            int j = col;
            while (j < l.size() && (l[j] == ')' || l[j] == ']')) ++j;
            int sp = 0;
            while (col - sp > 0 && l[col - sp - 1] == ' ') ++sp;
            modify();
            QString closers = l.mid(col, j - col);
            l = l.left(col - sp) + closers + QString(sp ? " " : "") + "=" + l.mid(j);
            col = col - sp + closers.size() + (sp ? 1 : 0) + 1;
            return;
        }
        modify();
        insertText(normalizeInput(t));
        if (cfg.autoClose && !comment && (t == "(" || t == "[") && (next.isNull() || next.isSpace() || QString(")]=+-*/·:|").contains(next))) {
            insertText(t == "(" ? ")" : "]");
            --col;
        }
    }
}

void Editor::keyCmdline(QKeyEvent *e) {
    switch (e->key()) {
    case Qt::Key_Escape: setMode(Normal); return;
    case Qt::Key_Return: case Qt::Key_Enter: {
        QString c = cmdline;
        Mode was = mode_;
        setMode(Normal);
        if (was == Search) {
            if (!c.isEmpty()) lastSearch = c;
            search(true);
        } else {
            runCommand(c);
        }
        return;
    }
    case Qt::Key_Backspace:
        if (cmdline.isEmpty()) setMode(Normal);
        else cmdline.chop(1);
        return;
    case Qt::Key_Up: case Qt::Key_Down:
        if (mode_ == Command && !cmdHistory.isEmpty()) {
            if (cmdHistPos < 0) cmdHistPos = cmdHistory.size();
            cmdHistPos = std::clamp(cmdHistPos + (e->key() == Qt::Key_Up ? -1 : 1), 0, int(cmdHistory.size()));
            cmdline = cmdHistPos < cmdHistory.size() ? cmdHistory[cmdHistPos] : QString();
        }
        return;
    default: break;
    }
    QString t = e->text();
    if (!t.isEmpty() && t[0].isPrint()) cmdline += t;
}

// Wert v an die Stelle [from, to) von s setzen: Klammern dazu, wo sich sonst die Rechnung
// ändert: 6/a mit a=1/3 -> 6/((1)/(3)), a^2 mit a=-3 -> (-3)^2
static QString fitValue(const QString &s, int from, int to, const QString &v) {
    if (v.isEmpty()) return v;
    int k = from - 1, n = to;
    while (k >= 0 && s[k].isSpace()) --k;
    while (n < s.size() && s[n].isSpace()) ++n;
    const QChar before = k >= 0 ? s[k] : QChar(), after = n < s.size() ? s[n] : QChar();
    const bool neg = v.startsWith('-') || v.startsWith(QChar(0x2212));
    const bool product = v.contains('/') || v.contains('*') || v.contains('^');
    bool wrap = neg && k >= 0 && !QString("(=|").contains(before);
    if (product && k >= 0 && QString::fromUtf8("/:÷^√∛∜").contains(before)) wrap = true;
    if ((neg || product) && n < s.size() && QString::fromUtf8("^²³°").contains(after)) wrap = true;
    return wrap ? "(" + v + ")" : v;
}

void Editor::runCommand(const QString &raw) {
    QString c = raw.trimmed();
    if (c.isEmpty()) return;
    cmdHistory.removeAll(c);
    cmdHistory << c;
    bool isNum = false;
    int line = c.toInt(&isNum);
    if (isNum) {
        row = std::clamp(line - 1, 0, int(lines.size()) - 1);
        col = firstNonBlank(row);
        return;
    }
    if (c == "$") { row = lines.size() - 1; col = firstNonBlank(row); return; }
    if (c.startsWith('@')) {
        // :@3 / :@-1 / :@  -> Ergebnis dieser Zeile als Zahl hinter dem Cursor einfügen
        QString ref = c.mid(1).trimmed();
        bool okNum = ref.isEmpty();
        int num = ref.isEmpty() ? -1 : ref.toInt(&okNum);
        if (!okNum) { message("So geht's: :@3 (Zeile 3) oder :@-1 (Zeile darüber)", true); return; }
        int target = ref.isEmpty() || ref.startsWith('-') ? row + num : num - 1;
        if (ref.isEmpty()) target = row - 1;
        if (target < 0 || target >= lines.size()) { message(QString("Zeile %1 gibt es nicht").arg(target + 1), true); return; }
        auto v = target == row ? std::nullopt : lineValue(target);
        if (!v) { message(QString("Zeile %1 hat kein Ergebnis").arg(target + 1), true); return; }
        QString val = *v;
        // nicht exakte Werte (Ausdruck wie √2) als gerundete Zahl einfügen
        if (auto n = math::parse(val); n && !math::toPoly(n, defsBefore(target))) {
            if (auto d = math::toDouble(n, defsBefore(target))) val = math::formatApprox(*d, math::Style{});
        }
        if (!lines[row].isEmpty()) col = std::min(int(lines[row].size()), col + 1);
        setMode(Insert);
        modify();
        insertText(fitValue(lines[row], col, col, val));
        message(QString("Ergebnis von Zeile %1 eingefügt").arg(target + 1));
        return;
    }
    int sp = c.indexOf(' ');
    QString cmd = sp < 0 ? c : c.left(sp);
    QString arg = sp < 0 ? QString() : c.mid(sp + 1).trimmed();

    if (cmd == "w") { if (onSave) onSave(arg); }
    else if (cmd == "wq" || cmd == "x") {
        if (cmd == "x" && !modified) { if (onQuit) onQuit(false); }
        else if (onSave && onSave(arg) && onQuit) onQuit(false);
    }
    else if (cmd == "q") {
        if (modified) message("Ungespeicherte Änderungen – :w speichert, :q! verwirft", true);
        else if (onQuit) onQuit(false);
    }
    else if (cmd == "q!") { if (onQuit) onQuit(true); }
    else if (cmd == "e" || cmd == "e!") { if (onOpen) onOpen(arg, cmd == "e!"); }
    else if (cmd == "neu" || cmd == "enew" || cmd == "new" || cmd == "neu!" || cmd == "enew!") {
        if (onNew) onNew(cmd.endsWith('!'));
    }
    else if (cmd == "h" || cmd == "help" || cmd == "hilfe") { if (onHelp) onHelp(); }
    else if (cmd == "raw" || cmd == "roh") toggleRaw();
    else if (cmd == "einstellungen" || cmd == "set" || cmd == "settings") { if (onSettings) onSettings(); }
    else if (cmd == "stellen") {
        Settings s = cfg;
        bool ok = false;
        int n = arg.toInt(&ok);
        if (ok) {
            s.decimals = std::clamp(n, 0, 12);
            setSettings(s);
            emit settingsChanged();
        }
        message(QString("Nachkommastellen: %1   (:stellen 6 stellt um, 0–12)").arg(cfg.decimals));
    }
    else if (cmd == "start" || cmd == "startseite") { if (onStart) onStart(); }
    else if (cmd == "ordner" || cmd == "cd") { if (onWorkspace) onWorkspace(arg); }
    else if (cmd == "bruch") insertFraction();
    else if (cmd == "thema" || cmd == "theme") {
        Settings s = cfg;
        if (arg.isEmpty()) {
            s.theme = themes()[(themeIndex(cfg.theme) + 1) % themes().size()].name;
        } else {
            bool found = false;
            for (auto &t : themes())
                if (t.name.startsWith(arg, Qt::CaseInsensitive)) { s.theme = t.name; found = true; break; }
            if (!found) {
                QStringList names;
                for (auto &t : themes()) names << t.name;
                message("Themen: " + names.join(", "), true);
                return;
            }
        }
        setSettings(s);
        emit settingsChanged();
        message("Thema: " + s.theme + "   (:thema wechselt weiter)");
    }
    else if (cmd == "zeichen" || cmd == "z") { if (onCharMenu) onCharMenu(); }
    else if (cmd == "vars" || cmd == "variablen") {
        math::Defs d = defsBefore(lines.size());
        QStringList parts;
        for (auto &[k, v] : d)
            parts << QString(k) + "=" + math::formatValue(v, {});
        message(parts.isEmpty() ? "Keine Variablen definiert (z.B. a=10)" : parts.join("   "));
    }
    else message("Unbekannter Befehl: " + cmd + "   (F1 zeigt alle Befehle)", true);
}

void Editor::inputMethodEvent(QInputMethodEvent *e) {
    liveBegin();
    struct LiveEnd {
        Editor *ed;
        ~LiveEnd() { ed->liveRecalc(); ed->liveBegin(); }
    } liveEnd{this};
    QString t = e->commitString();
    if (!t.isEmpty()) {
        if (mode_ == Insert) {
            if (!(normalizeInput(t) == "^" && typeCaret())) { modify(); insertText(normalizeInput(t)); }
        }
        else if (mode_ == Command || mode_ == Search) cmdline += t;
        ensureVisible();
        update();
    }
    e->accept();
}

QVariant Editor::inputMethodQuery(Qt::InputMethodQuery q) const {
    if (q == Qt::ImEnabled) return mode_ == Insert || mode_ == Command || mode_ == Search;
    if (q == Qt::ImCursorRectangle) {
        QFontMetricsF fm(fnt);
        return QRect(int(gutterWidth() + 8 + xOfCol(row, col) - hOffset), 0, 2, int(fm.height()));
    }
    return QWidget::inputMethodQuery(q);
}

// Zeichen aus Tottasten vereinheitlichen
QString Editor::normalizeInput(QString t) {
    t.replace(QChar(0x02C6), '^'); // ˆ
    t.replace(QChar(0xFF3E), '^'); // ＾
    return t;
}

void Editor::insertSnippet(const QString &t, int back) {
    if (mode_ == Command || mode_ == Search) { cmdline += t; update(); return; }
    if (mode_ != Insert) setMode(Insert);
    modify();
    insertText(t);
    col = std::max(0, col - back);
    ensureVisible();
    update();
    setFocus();
}

void Editor::message(const QString &m, bool error) {
    msg = m;
    msgError = error;
    update();
}

void Editor::zoom(int delta) {
    fnt.setPointSizeF(std::clamp(fnt.pointSizeF() + delta, 8.0, 48.0));
    layoutCache.clear();
    ensureVisible();
    update();
}

void Editor::toggleRaw() {
    rawAll = !rawAll;
    message(rawAll ? "Rohtext-Ansicht (F2 schaltet zurück)" : "Mathe-Ansicht");
    update();
}

// ================= Mathe =================

// "//" setzt die Variablen zurück, außer den globalen (&a=5)
static void keepGlobals(math::Defs &d, const std::set<QString> &global) {
    for (auto it = d.begin(); it != d.end();) it = global.count(it->first) ? std::next(it) : d.erase(it);
}

// Seiten einer Definition, die nur der Name sind ("a=5", "∛(15/13)=a=1.0489=a"), sind
// keine Werte zum Vergleichen
static void dropName(QStringList &sides, const QString &name) {
    for (int k = int(sides.size()) - 1; k >= 0; --k)
        if (QString(sides[k]).remove('&').remove(' ') == name) sides.removeAt(k);
}

math::Defs Editor::defsBefore(int r, int depth) const {
    math::Defs d;
    std::set<QString> global;
    for (int i = 0; i < std::min(r, int(lines.size())); ++i) {
        if (isComment(lines[i])) { keepGlobals(d, global); continue; }
        const QString l = calcPart(lines[i]);
        QString line = (depth < 6 && l.contains('@')) ? expandRefs(l, i, depth + 1) : l;
        if (auto def = math::definition(line, d)) {
            d[def->first] = def->second;
            if (math::isGlobalDefinition(line)) global.insert(def->first);
        }
    }
    return d;
}

// Zeile i zu den Variablen dazunehmen (wie defsBefore, Schritt für Schritt)
void Editor::liveStep(math::Defs &d, std::set<QString> &global, int i) const {
    if (isComment(lines[i])) { keepGlobals(d, global); return; }
    const QString l = calcPart(lines[i]);
    QString line = l.contains('@') ? expandRefs(l, i, 1) : l;
    if (auto def = math::definition(line, d)) {
        d[def->first] = def->second;
        if (math::isGlobalDefinition(line)) global.insert(def->first);
    }
}

// ================= Live nachrechnen =================
// Wird eine Zeile geändert (a=2 -> a=4, "| +3" -> "| +4"), rechnen sich die Zeilen darunter neu,
// die vorher genau das ausgerechnete Ergebnis / die vorgeschlagene Umformung enthielten.
// Verglichen wird immer mit dem Stand, bevor die Cursor-Zeile bearbeitet wurde (liveBase):
// so geht beim Zwischenstand "a=" nichts verloren.

void Editor::liveBegin() {
    if (liveReset || liveBase.size() != lines.size() || row != liveRow) {
        liveBase = liveOut = lines;
        liveRow = row;
        liveReset = false;
    }
}

QString Editor::planFor(int p) const {
    if (p < 0 || p >= lines.size()) return {};
    QString code = layout::codePart(lines[p]);
    while (!code.isEmpty() && code.back().isSpace()) code.chop(1);
    if (!code.contains('|') && !code.endsWith('=')) return {};
    QString out;
    int prefix = 0;
    if (!enterPlan(p, &out, &prefix, nullptr, nullptr)) return {};
    out = out.trimmed();
    if (out.isEmpty() || out == "=") return {};
    return out;
}

namespace {
// Rechenteil einer Zeile: bis zu "|" oder "#" (Länge), ohne ".." und Leerzeichen am Ende
int liveSegEnd(const QString &t) {
    int end = layout::codePart(t).size();
    int bar = t.left(end).indexOf('|');
    if (bar >= 0) end = bar;
    while (end > 0 && t[end - 1].isSpace()) --end;
    if (end >= 2 && t.mid(end - 2, 2) == ".." && !(end >= 3 && t[end - 3] == '.')) {
        end -= 2;
        while (end > 0 && t[end - 1].isSpace()) --end;
    }
    return end;
}

// "1+a=3": Rechnung "1+a" und wo das Ergebnis "3" steht
bool liveResultSpan(const QString &t, QString *expr, int *from, int *to) {
    if (t.trimmed().startsWith("//")) return false;
    int end = liveSegEnd(t);
    QString seg = t.left(end);
    for (QChar c : {QChar('<'), QChar('>'), QChar(0x2264), QChar(0x2265), QChar(0x2260)})
        if (seg.contains(c)) return false;
    int last = seg.lastIndexOf('=');
    if (last <= 0) return false;
    int prev = seg.lastIndexOf('=', last - 1);
    QString e = seg.mid(prev + 1, last - prev - 1).trimmed();
    static const QRegularExpression bareName("^&?[A-Za-z][A-Za-z0-9]*&?$");
    if (e.isEmpty() || bareName.match(e).hasMatch()) return false; // "a=5" ist eine Definition
    int f = last + 1;
    while (f < end && seg[f].isSpace()) ++f;
    if (f >= end) return false;
    *expr = e;
    *from = f;
    *to = end;
    return true;
}

QString liveBare(QString x) { x.remove(' '); return x; }
} // namespace

void Editor::liveRecalc() {
    if (liveReset || !cfg.liveUpdate || liveBase.size() != lines.size() || row != liveRow ||
        lines == liveOut)
        return;
    int n = int(lines.size());
    int k = 0;
    while (k < n && lines[k] == liveOut[k]) ++k;
    k = std::min(k, row);
    // Variablen Zeile für Zeile mitführen: alter Stand (liveBase) und neuer (lines)
    math::Defs oldD, newD;
    std::set<QString> oldG, newG;
    bool changed = false;
    for (int j = 0; j < n; ++j) {
        // vom Benutzer selbst geänderte Zeilen (nicht unsere Ausgabe) bleiben, wie sie sind
        if (j > k && lines[j] == liveOut[j]) {
            const QString base = liveBase[j];
            QString nl = base;
            // 1) Umformung / "= Enter"-Vorschlag der Zeile darüber
            {
                int bar = layout::codePart(base).indexOf('|');
                int headEnd = bar >= 0 ? bar : layout::codePart(base).size();
                QString head = base.left(headEnd);
                std::swap(lines, liveBase);
                QString oldPlan = head.trimmed().isEmpty() ? QString() : planFor(j - 1);
                std::swap(lines, liveBase);
                if (!oldPlan.isNull() && liveBare(head) == liveBare(oldPlan)) {
                    QString newPlan = planFor(j - 1);
                    if (!newPlan.isNull()) {
                        QString h = head;
                        int tw = 0;
                        while (tw < h.size() && h[h.size() - 1 - tw].isSpace()) ++tw;
                        nl = leadingWs(base) + newPlan + h.right(tw) + base.mid(headEnd);
                    }
                }
            }
            // 2) Ergebnis in der Zeile: "1+a=3" -> "1+a=5"
            {
                QString e0, e1;
                int f0, t0, f1, t1;
                if (liveResultSpan(base, &e0, &f0, &t0) && liveResultSpan(nl, &e1, &f1, &t1)) {
                    auto calc = [&](int r, const QString &e, const math::Defs &d) -> std::optional<QString> {
                        if (math::looksLikeText(e, d)) return std::nullopt;
                        return math::evaluate(math::closeBrackets(expandRefs(e, r)), d, math::detectStyle(e));
                    };
                    std::swap(lines, liveBase);
                    auto oldV = calc(j, e0, oldD);
                    std::swap(lines, liveBase);
                    if (oldV && liveBare(*oldV) == liveBare(base.mid(f0, t0 - f0))) {
                        lines[j] = nl; // für @-Bezüge auf diese Zeile
                        auto newV = calc(j, e1, newD);
                        if (newV) nl = nl.left(f1) + *newV + nl.mid(t1);
                        else if (nl != base) nl = base; // halb getippt: alten Stand zeigen
                    }
                }
            }
            if (lines[j] != nl || liveOut[j] != nl) changed = true;
            lines[j] = nl;
            liveOut[j] = nl;
        }
        std::swap(lines, liveBase);
        liveStep(oldD, oldG, j);
        std::swap(lines, liveBase);
        liveStep(newD, newG, j);
    }
    if (changed) update();
}

// Falsche Gleichungen ("1=2") für die Zeilen 0..upTo-1: Beschreibung oder leer
std::vector<QString> Editor::lineErrors(int upTo) const {
    upTo = std::min(upTo, int(lines.size()));
    std::vector<QString> out(upTo);
    math::Defs d;
    std::set<QString> global;
    for (int i = 0; i < upTo; ++i) {
        if (isComment(lines[i])) { keepGlobals(d, global); continue; }
        const QString l = calcPart(lines[i]);
        QString line = l.contains('@') ? expandRefs(l, i, 1) : l;
        int bar = line.indexOf('|');
        QString eq = bar >= 0 ? line.left(bar) : line;
        // in der Zeile, in der gerade getippt wird, erst prüfen, wenn sie fertig ist
        bool typing = i == row && mode_ == Insert && col >= lines[i].size();
        if (eq.contains('=') && !typing) {
            QStringList sides = eq.split('=');
            // "a=5": Definition, die linke Seite ist kein Wert zum Vergleichen
            if (sides.size() >= 2)
                if (auto def = math::definition(eq, d)) dropName(sides, def->first);
            if (auto err = math::equationError(sides, d)) out[i] = *err;
        }
        if (auto def = math::definition(line, d)) {
            d[def->first] = def->second;
            if (math::isGlobalDefinition(line)) global.insert(def->first);
        }
    }
    return out;
}

// Ergebnis einer Zeile: die letzte Seite, die sich zu einer Zahl ausrechnen lässt.
// full: zum Weiterrechnen (@3), ohne jede Rundung; sonst so, wie man es hinschreiben würde.
std::optional<QString> Editor::lineValue(int r, int depth, bool full) const {
    if (r < 0 || r >= lines.size() || depth > 6 || isComment(lines[r])) return std::nullopt;
    QString line = calcPart(lines[r]);
    int bar = line.indexOf('|');
    if (bar >= 0) line = line.left(bar);
    QStringList parts = line.split('=');
    math::Defs defs = defsBefore(r, depth + 1);
    math::Style st;
    st.fracParens = true;
    for (int k = parts.size() - 1; k >= 0; --k) {
        QString part = parts[k].trimmed();
        if (part.isEmpty() || math::looksLikeText(part, defs)) continue;
        part = math::closeBrackets(expandRefs(part, r, depth + 1));
        math::NodeP n = math::parse(part);
        if (!n) continue;
        auto p = math::toPoly(n, defs);
        if (p && p->isConstant()) {
            // "√2 = 1.4142": ist die Zahl nur das gerundete Ergebnis der Seite davor,
            // die Seite davor nehmen (ungerundet)
            if (k > 0 && QRegularExpression("^-?[0-9]+([.,][0-9]+)?$").match(part).hasMatch()) {
                QString prev = math::closeBrackets(expandRefs(parts[k - 1].trimmed(), r, depth + 1));
                auto pn = math::parse(prev);
                auto pp = math::toPoly(pn, defs);
                // 10/3=3.3333: zum Weiterrechnen 10/3 nehmen
                const bool exactPrev = full && pp && pp->isConstant() && !(pp->constantValue() == p->constantValue());
                if (pn && (!pp || exactPrev)) {
                    auto pd = math::toDouble(pn, defs);
                    QString want = part;
                    want.replace(',', '.');
                    if (pd && math::formatApprox(*pd, math::Style{}) == want) continue;
                }
            }
            const math::Value v = math::exactValue(p->constantValue(), n, part, defs);
            if (!full) return math::formatValue(v, st);
            QString q = QString("(%1)/(%2)").arg(v.r.n).arg(v.r.d);
            if (v.r.isInteger()) q = QString::number(v.r.n);
            return v.decimal ? "1.0*" + q : q; // 1.0: mit Kommazahlen gerechnet, Ergebnis auch so zeigen
        }
        if (p) continue; // Variablen ohne Wert
        // nicht exakt (√2, sin 30 …): den Ausdruck selbst einsetzen, damit nichts gerundet wird
        if (auto d = math::toDouble(n, defs)) {
            QString noFuncs = part;
            for (const QString &f : math::functionNames()) noFuncs.remove(f, Qt::CaseInsensitive);
            bool hasVars = std::any_of(noFuncs.begin(), noFuncs.end(),
                                       [](QChar c) { return c.isLetter() && c != QChar(0x03C0); });
            if (!hasVars) return part;
            if (!full) return math::formatApprox(*d, st);
            // alle Stellen mitnehmen; exp(0) = 1 hält den Wert als gerundet gekennzeichnet
            const QStringList me = QString::number(*d, 'e', 16).split('e');
            return "exp(0)*" + me[0] + "*10^(" + QString::number(me[1].toInt()) + ")";
        }
    }
    return std::nullopt;
}

// @3 = Ergebnis von Zeile 3, @-1 = Zeile darüber, @ allein = Zeile darüber
QString Editor::expandRefs(const QString &text, int r, int depth, QString *err) const {
    if (!text.contains('@')) return text;
    QString out;
    for (int i = 0; i < text.size(); ++i) {
        if (text[i] != '@') { out += text[i]; continue; }
        int j = i + 1;
        bool rel = j < text.size() && (text[j] == '-' || text[j] == QChar(0x2212));
        if (rel) ++j;
        int k = j;
        while (k < text.size() && text[k].isDigit()) ++k;
        int target;
        if (k == j) {
            if (rel) { out += text.mid(i, j - i); i = j - 1; continue; }
            target = r - 1; // nur "@"
        } else {
            int num = text.mid(j, k - j).toInt();
            target = rel ? r - num : num - 1;
        }
        auto v = target == r ? std::nullopt : lineValue(target, depth + 1, true);
        if (v) {
            out += "(" + *v + ")";
        } else {
            if (err && err->isEmpty())
                *err = (target < 0 || target >= lines.size()) ? QString("Zeile %1 gibt es nicht").arg(target + 1)
                                                               : QString("Zeile %1 hat kein Ergebnis").arg(target + 1);
            out += text.mid(i, k - i);
        }
        i = k - 1;
    }
    return out;
}

QString Editor::liveSuggestion() const {
    if (!cfg.suggestions) return {};
    const QString &line = lines[row];
    QString expr = suggestionExpr(line);
    if (expr.isNull()) return {};
    auto st = math::detectStyle(expr);
    expr = expandRefs(expr, row);
    auto r = math::evaluate(expr, defsBefore(row), st);
    if (!r) return {};
    // Leerzeichen wie vor dem = auch danach
    QString t = line;
    while (!t.isEmpty() && t.back().isSpace()) t.chop(1);
    bool spaceBeforeEq = t.size() >= 2 && t[t.size() - 2].isSpace();
    bool needSpace = (st.spaced || spaceBeforeEq) && !(line.size() && line.back().isSpace());
    return (needSpace ? " " : "") + *r;
}

// Teil zwischen letztem und vorletztem "=", wenn die Zeile auf "=" endet (sonst null)
QString Editor::suggestionExpr(const QString &line) const {
    QString t = line;
    while (!t.isEmpty() && t.back().isSpace()) t.chop(1);
    if (!t.endsWith('=') || t.contains('|')) return QString();
    t.chop(1);
    QString expr = t.mid(t.lastIndexOf('=') + 1);
    if (expr.trimmed().isEmpty()) return QString();
    return expr;
}

// Warum kommt kein Vorschlag? (nur bei Lesefehlern, nicht bei Variablen ohne Wert)
QString Editor::suggestionProblem() const {
    if (mode_ != Insert || !cfg.suggestions) return {};
    const QString &line = lines[row];
    QString expr = suggestionExpr(line);
    if (expr.isNull() || !liveSuggestion().isEmpty()) return {};
    if (cfg.pmSplit && (line.contains(QChar(0x00B1)) || line.contains(QChar(0x2213)))) return {}; // Enter teilt
    if (math::looksLikeText(expr, defsBefore(row))) return {};
    QString err;
    QString refErr;
    expr = expandRefs(expr, row, 0, &refErr);
    if (!refErr.isEmpty()) return "Kein Vorschlag: " + refErr;
    if (!math::parse(math::closeBrackets(expr), &err)) {
        static const QRegularExpression opBeforeClose("[-+*·:/^−×]\\s*\\)");
        if (auto m = opBeforeClose.match(expr); m.hasMatch())
            return "Kein Vorschlag: Rechenzeichen vor der Klammer zu („" + m.captured(0) +
                   "“) – da fehlt eine Zahl";
        return "Kein Vorschlag: " + err;
    }
    // Zeichen, die als Variable gelesen werden, aber keine normalen Buchstaben sind
    for (QChar c : expr) {
        bool normal = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c.unicode() >= 0x0370 && c.unicode() <= 0x03FF);
        if (c.isLetter() && !normal)
            return QString("Kein Vorschlag: unbekanntes Zeichen '%1' (U+%2)").arg(c).arg(int(c.unicode()), 4, 16, QChar('0'));
    }
    if (col != line.size()) return "Kein Vorschlag: Cursor steht nicht am Zeilenende";
    return {};
}

// Cursor in einer //-Zeile oder hinter einem # : keine Mathe-Hilfen
bool Editor::cursorInComment() const {
    if (row < 0 || row >= lines.size()) return false;
    int c = layout::commentStart(lines[row]);
    return isComment(lines[row]) || (c >= 0 && col > c);
}

QString Editor::ghost() const {
    if (mode_ == Insert && pickRow >= 0) return pickText;
    if (mode_ != Insert || dismissed) return {};
    const QString &line = lines[row];
    if (cursorInComment()) return {};
    if (col != line.size()) return {};
    if (pendingRow == row && pendingLine.startsWith(line) && pendingLine != line)
        return pendingLine.mid(line.size());
    QString live = liveSuggestion();
    return live.isEmpty() ? inlineEnterSuggestion() : live;
}

// Falsche Gleichung, Cursor am Zeilenende: Varianten, die stimmen (erste = mit der
// Rechnung, die schon dasteht). Nur die letzte Seite zählt als Ergebnis.
std::vector<QString> Editor::fixes() const {
    if (mode_ != Insert || !cfg.fixSuggest || pickRow >= 0) return {};
    const QString &line = lines[row];
    if (col != line.size() || !line.contains('=') || line.contains('|') || line.contains('@') ||
        line.contains('#') || isComment(line) || layout::hasResultMark(line))
        return {};
    math::Defs d = defsBefore(row);
    QString key = QString::number(row) + '\n' + line;
    for (auto &[k, v] : d) key += '\n' + k + (v.exact ? QString("%1/%2").arg(v.r.n).arg(v.r.d) : QString::number(v.d, 'g', 17));
    if (key == fixKey) return fixList;
    fixKey = key;
    fixList.clear();
    QStringList sides = line.split('=');
    QStringList check = sides;
    if (auto def = math::definition(line, d)) dropName(check, def->first); // "a=5": nichts zu prüfen
    if (check.size() < 2 || !math::equationError(check, d)) return fixList;
    int n = int(sides.size());
    const QString left = sides[n - 2], right = sides[n - 1];
    if (!math::equationError({left, right}, d)) return fixList; // falsch ist etwas weiter vorne
    QString prefix = n > 2 ? QStringList(sides.mid(0, n - 2)).join('=') + "=" : QString();
    for (const QString &c : math::corrections(left, right, d)) fixList.push_back(prefix + c);
    return fixList;
}

int Editor::fixIndex() const {
    auto fx = fixes();
    if (fx.empty() || fixRow != row || fixLine != lines[row]) return 0;
    return std::clamp(fixIdx, 0, int(fx.size()) - 1);
}

QString Editor::currentFix() const {
    auto fx = fixes();
    return fx.empty() ? QString() : fx[fixIndex()];
}

// Gleichung oder Ungleichung (= < > ≤ ≥)?
static bool hasRelation(const QString &t) {
    for (QChar c : t)
        if (c == '=' || c == '<' || c == '>' || c == QChar(0x2264) || c == QChar(0x2265)) return true;
    return false;
}

QString Editor::findEquation(int r, const QString &beforePipe) const {
    // steht vor dem | etwas, ist das die (Un-)Gleichung – nie eine von weiter oben nehmen
    if (!beforePipe.trimmed().isEmpty()) return hasRelation(beforePipe) ? beforePipe.trimmed() : QString();
    for (int i = r - 1; i >= 0; --i) {
        if (isComment(lines[i])) break;
        QString t = calcPart(lines[i]);
        int bar = t.indexOf('|');
        if (bar >= 0) t = t.left(bar);
        t = t.trimmed();
        while (t.endsWith('=')) { t.chop(1); t = t.trimmed(); }
        if (hasRelation(t)) return t;
        if (!t.isEmpty()) break;
    }
    return {};
}

// Was "Enter" in der Zeile r vorschlagen würde (ohne etwas zu ändern).
// false = normale neue Zeile; errMsg gesetzt = Fehler (Umformung klappt nicht).
bool Editor::enterPlan(int r, QString *out, int *outPrefix, QString *outMsg, QString *errMsg) const {
    const QString line = layout::codePart(lines[r]);
    if (isComment(line)) return false;
    int bar = line.indexOf('|');
    QString suggestion, msg;
    int prefixLen = 0; // so viel vom Vorschlag wird sofort eingefügt ("= ")
    if (bar >= 0) {
        // Umformung
        QString eq = findEquation(r, line.left(bar));
        if (eq.isEmpty()) { if (errMsg) *errMsg = "Keine Gleichung für die Umformung gefunden"; return false; }
        QString op = line.mid(bar + 1).trimmed();
        op = layout::codePart(op).trimmed();
        QString err, note;
        auto res = math::transform(eq, op, &err, &note);
        if (!res) { if (errMsg) *errMsg = err; return false; }
        suggestion = *res;
        bool evenRoot = op.startsWith(QChar(0x221C)) ||
                        (op.startsWith(QChar(0x221A)) && (!op.contains('[') || op.mid(op.indexOf('[') + 1).toInt() % 2 == 0));
        QString ex = op.mid(1).trimmed();
        bool evenPow = op.startsWith(QChar(0x00B2)) || (op.startsWith('^') && ex.toInt() != 0 && ex.toInt() % 2 == 0);
        bool logOp = op.compare("log", Qt::CaseInsensitive) == 0 || op.compare("ln", Qt::CaseInsensitive) == 0 ||
                     op.compare("lg", Qt::CaseInsensitive) == 0;
        msg = evenRoot ? "Tab übernimmt · Achtung: gerade Wurzel – denk an ± (auch die negative Lösung)"
            : evenPow  ? "Tab übernimmt · Achtung: Quadrieren ist keine Äquivalenzumformung – am Ende die Probe machen"
            : logOp    ? "Tab übernimmt · Achtung: Logarithmieren geht nur, wenn beide Seiten positiv sind"
                       : "Tab übernimmt die Umformung";
        if (!note.isEmpty()) msg = "Tab übernimmt · Achtung: " + note;
    } else {
        // "= Enter": zusammenfassen. Gleichung -> nächste Zeile schlägt "11=11" vor,
        // Rechnung -> nächste Zeile beginnt mit "= " und schlägt das Ergebnis vor.
        QString t = line;
        while (!t.isEmpty() && t.back().isSpace()) t.chop(1);
        if (!t.endsWith('=')) return false;
        t.chop(1);
        QString body = t.trimmed();
        if (body.startsWith('=')) body = body.mid(1).trimmed();
        if (body.isEmpty()) return false;
        auto bare = [](QString x) { x.remove(' '); x.remove('('); x.remove(')'); return x; };
        if (hasRelation(body)) {
            body = expandRefs(body, r);
            // schon einmal zusammengefasst ("1+1=2 = 2=2"): nur den letzten Schritt nehmen,
            // sonst wird die ganze Kette bei jedem = noch einmal angehängt
            if (cfg.simplify) {
                for (int i = 0; i < body.size(); ++i) {
                    if (body[i] != '=') continue;
                    QString head = body.left(i).trimmed(), tail = body.mid(i + 1).trimmed();
                    if (head.isEmpty() || tail.isEmpty() || !hasRelation(head) || !hasRelation(tail)) continue;
                    auto hs = math::simplify(head);
                    if (hs && bare(*hs) == bare(tail)) { body = tail; break; }
                }
            }
            auto simp = cfg.simplify ? math::simplify(body) : std::nullopt;
            suggestion = simp ? *simp : body;
            msg = simp && bare(*simp) != bare(body) ? "Tab übernimmt die zusammengefasste Gleichung"
                                                  : "Tab übernimmt die Gleichung";
        } else {
            // kein Rechenausdruck (Text, Wörter): normale neue Zeile
            if (math::looksLikeText(body, defsBefore(r))) return false;
            body = math::closeBrackets(expandRefs(body, r));
            if (!math::parse(body)) return false;
            QString res;
            if (cfg.simplify) {
                auto simp = math::simplify(body);
                if (simp && bare(*simp) != bare(body)) res = *simp;
                if (res.isEmpty() && cfg.suggestions) {
                    // nichts zusammenzufassen, aber Variablen bekannt: Wert einsetzen
                    if (auto v = math::evaluate(body, defsBefore(r), math::detectStyle(body))) res = *v;
                }
            }
            suggestion = "= " + res;
            prefixLen = 2;
            if (!res.isEmpty()) msg = "Tab übernimmt das Ergebnis";
        }
    }
    *out = leadingWs(line) + suggestion;
    *outPrefix = leadingWs(line).size() + prefixLen;
    if (outMsg) *outMsg = msg;
    return true;
}

// ± (oder ∓) in einer Zeile, die auf "=" endet: zwei Vorschlagszeilen, eine mit + und eine
// mit − statt ±. Hinten dran das Ergebnis, wenn es eins gibt ("x=3±2=" -> "x=3+2=5", "x=3-2=1").
bool Editor::pmPlan(int r, QString *plus, QString *minus, int *prefix) const {
    if (!cfg.pmSplit) return false;
    const QString line = layout::codePart(lines[r]);
    if (isComment(line) || line.contains('|')) return false;
    const QChar PM(0x00B1), MP(0x2213);
    if (!line.contains(PM) && !line.contains(MP)) return false;
    QString t = line;
    while (!t.isEmpty() && t.back().isSpace()) t.chop(1);
    if (!t.endsWith('=')) return false;
    t.chop(1);
    QString body = t.trimmed();
    if (body.startsWith('=')) body = body.mid(1).trimmed();
    if (body.isEmpty() || (!body.contains(PM) && !body.contains(MP))) return false;
    bool rel = hasRelation(body);
    int lastRel = -1;
    for (int i = 0; i < body.size(); ++i) {
        QChar c = body[i];
        if (c == '=' || c == '<' || c == '>' || c == QChar(0x2264) || c == QChar(0x2265)) lastRel = i;
    }
    bool spaced = math::detectStyle(body).spaced || line.contains(" =");
    math::Defs defs = defsBefore(r);
    auto bare = [](QString x) { x.remove(' '); x.remove('('); x.remove(')'); return x; };
    auto variant = [&](QChar sign, QChar other) {
        QString v = body;
        v.replace(PM, sign);
        v.replace(MP, other);
        QString last = (rel ? v.mid(lastRel + 1) : v).trimmed();
        QString res;
        if (!last.contains(PM) && !last.contains(MP) && !math::looksLikeText(last, defs)) {
            QString e = math::closeBrackets(expandRefs(last, r));
            if (math::parse(e)) {
                if (cfg.suggestions)
                    if (auto val = math::evaluate(e, defs, math::detectStyle(e)); val && bare(*val) != bare(e)) res = *val;
                if (res.isEmpty() && cfg.simplify)
                    if (auto simp = math::simplify(e); simp && bare(*simp) != bare(e)) res = *simp;
            }
        }
        if (rel) {
            // links nur ein Name ("x=…"): x1 bei +, x2 bei −
            int first = 0;
            while (first < v.size() && !hasRelation(QString(v[first]))) ++first;
            static const QRegularExpression name("^\\s*([A-Za-z][A-Za-z]*)\\s*$");
            if (auto m = name.match(v.left(first)); m.hasMatch())
                v.insert(m.capturedEnd(1), sign == '+' ? "1" : "2");
        }
        QString out = rel ? v : "= " + v;
        if (!res.isEmpty()) out += (spaced ? " = " : "=") + res;
        return leadingWs(line) + out;
    };
    *plus = variant('+', '-');
    *minus = variant('-', '+');
    *prefix = leadingWs(line).size() + (rel ? 0 : 2);
    return true;
}

QString Editor::ghost2() const {
    if (mode_ != Insert || dismissed || pickRow >= 0 || pendingLine2.isEmpty() || pendingRow != row) return {};
    const QString &line = lines[row];
    if (col != line.size() || !pendingLine.startsWith(line)) return {};
    return pendingLine2;
}

double Editor::ghost2Height() const {
    if (ghost2().isEmpty()) return 0;
    QFontMetricsF fm(fnt);
    return fm.height() + fm.height() * 0.2;
}

bool Editor::pmOfferHere() const {
    if (mode_ != Insert || !cfg.pmOffer || col < 2 || cursorInComment()) return false;
    return lines[row].mid(col - 2, 2) == "+-";
}

bool Editor::handleMathEnter() {
    QString suggestion, msg, err;
    int prefixLen = 0;
    pendingLine2.clear();
    {
        QString plus, minus;
        if (pmPlan(row, &plus, &minus, &prefixLen)) {
            message("Tab übernimmt beide Zeilen (± → + und −)");
            modify();
            col = lines[row].size();
            insertText("\n" + plus.left(prefixLen));
            pendingRow = row;
            pendingLine = plus;
            pendingLine2 = minus;
            return true;
        }
    }
    if (!enterPlan(row, &suggestion, &prefixLen, &msg, &err)) {
        if (!err.isEmpty()) message(err, true);
        return false;
    }
    if (!msg.isEmpty()) message(msg);
    modify();
    col = lines[row].size();
    insertText("\n" + suggestion.left(prefixLen));
    pendingRow = row;
    pendingLine = suggestion;
    return true;
}

// Zeile endet auf "=" und es gibt kein Ergebnis zum Anhängen: in derselben Zeile
// vorschlagen, was Enter vorschlagen würde ("1+1=2 =" -> " 2=2", "3*4+2a+a =" -> " 12+3a").
QString Editor::inlineEnterSuggestion() const {
    if (!cfg.suggestions || !cfg.simplify) return {};
    const QString &line = lines[row];
    if (line.contains('|')) return {};
    QString t = line;
    while (!t.isEmpty() && t.back().isSpace()) t.chop(1);
    if (!t.endsWith('=') || math::looksLikeText(t, defsBefore(row))) return {};
    QString sug, msg;
    int prefix = 0;
    if (!enterPlan(row, &sug, &prefix, &msg, nullptr)) return {};
    sug = sug.trimmed();
    if (sug.startsWith('=')) sug = sug.mid(1).trimmed();     // Rechnung: "= 12+3a"
    else if (msg != "Tab übernimmt die zusammengefasste Gleichung") return {}; // nur abschreiben: nichts
    else {
        // Seiten, die nur ein Name sind ("g=5200a^3", "1.0489=a"), nicht noch einmal
        // hinschreiben: nur der Wert ("g=5200*a^(3)=" -> "5200a^3")
        static const QRegularExpression bareName("^&?[A-Za-z][A-Za-z0-9]*&?$");
        QStringList sides = sug.split('='), keep;
        for (const QString &x : sides)
            if (!bareName.match(x.trimmed()).hasMatch()) keep << x.trimmed();
        if (sides.size() >= 2 && keep.size() == 1) sug = keep.first();
    }
    if (sug.isEmpty()) return {};
    bool spaceBeforeEq = t.size() >= 2 && t[t.size() - 2].isSpace();
    bool needSpace = (math::detectStyle(t).spaced || spaceBeforeEq) && !line.back().isSpace();
    return (needSpace ? " " : "") + sug;
}

// ^ öffnet eine Hochzahl: 2^ -> 2^(|), Leertaste/Tab geht wieder heraus
bool Editor::typeCaret() {
    if (!cfg.expMode || col == 0 || cursorInComment()) return false;
    const QString &s = lines[row];
    int bar = s.indexOf('|');
    if (bar >= 0 && bar < col) return false; // Umformung "| ^2" bleibt wie getippt
    QChar b = s[col - 1];
    bool base = b.isLetterOrNumber() || b == ')' || b == ']' || b == QChar(0x00B2) || b == QChar(0x00B3) ||
                b == QChar(0x00B0);
    if (!base || (col < s.size() && s[col] == '(')) return false;
    modify();
    insertText("^()");
    --col;
    return true;
}

int Editor::resultCol(int r) const {
    if (isComment(lines[r])) return -1;
    QString l = calcPart(lines[r]);
    int bar = l.indexOf('|');
    if (bar >= 0) l = l.left(bar);
    int eq = l.lastIndexOf('=');
    if (eq < 0) return -1;
    int c = eq + 1;
    while (c < l.size() && l[c].isSpace()) ++c;
    return c < l.size() ? c : -1;
}

// Ergebnis vor ".." gelöscht ("x=12.." -> "x=..")? Dann die Punkte auch weg.
void Editor::dropEmptyMark() {
    for (int r : {row - 1, row, row + 1}) {
        if (r < 0 || r >= lines.size()) continue;
        QString &l = lines[r];
        if (!l.endsWith("..") || l.endsWith("...")) continue;
        QString body = l.left(l.size() - 2);
        if (!body.trimmed().endsWith('=')) continue;
        while (body.endsWith(' ')) body.chop(1);
        l = body;
        if (r == row) clampCursor();
    }
}

bool Editor::isResultRow(int r) const {
    int c = resultCol(r);
    if (c < 0) return false;
    if (layout::hasResultMark(lines[r])) return true;
    if (cfg.jumpMarked) return false;
    return hasConstResult(r);
}

bool Editor::hasConstResult(int r) const {
    if (resultCol(r) < 0) return false;
    QString rhs = resultText(r);
    if (rhs.isEmpty() || math::looksLikeText(rhs, defsBefore(r))) return false;
    math::NodeP n = math::parse(math::closeBrackets(expandRefs(rhs, r)));
    if (!n) return false;
    math::Defs d = defsBefore(r);
    auto p = math::toPoly(n, d);
    return (p && p->isConstant()) || (!p && math::toDouble(n, d));
}

// Text des Ergebnisses (alles nach dem letzten "=", ohne ".." und Umformung)
QString Editor::resultText(int r) const {
    int c = resultCol(r);
    if (c < 0) return {};
    QString l = layout::stripResultMark(lines[r]);
    int bar = l.indexOf('|');
    return l.mid(c, bar >= 0 ? bar - c : -1).trimmed();
}

// Alt+↑ / Alt+↓: Ergebnis einer anderen Zeile grau in der Cursor-Zeile vorschlagen, Tab fügt es ein
void Editor::pickResult(int dir, bool values) {
    std::vector<int> hits;
    for (int r = 0; r < lines.size(); ++r)
        if (r != row && (values ? (hasConstResult(r) || lineValue(r).has_value()) : isResultRow(r))) hits.push_back(r);
    if (hits.empty()) {
        message(values ? "Keine Ergebnisse oder Werte in anderen Zeilen"
                : cfg.jumpMarked ? "Keine doppelt unterstrichenen Ergebnisse (12.. hinter ein Ergebnis schreiben)"
                                 : "Keine Ergebnisse gefunden");
        return;
    }
    if (mode_ == Visual || mode_ == VisualLine) setMode(Normal);
    if (mode_ == Normal) {
        // wie "a": hinter dem Cursor einfügen
        int len = lines[row].size();
        col = std::min(len, col + (len ? 1 : 0));
        setMode(Insert);
        col = std::min(len, col);
    }
    int from = pickRow >= 0 ? pickRow : row;
    int idx = -1;
    if (dir < 0) {
        for (int k = int(hits.size()) - 1; k >= 0; --k) if (hits[k] < from) { idx = k; break; }
        if (idx < 0) idx = int(hits.size()) - 1;
    } else {
        for (size_t k = 0; k < hits.size(); ++k) if (hits[k] > from) { idx = int(k); break; }
        if (idx < 0) idx = 0;
    }
    pickRow = hits[idx];
    if (values && !hasConstResult(pickRow)) {
        pickText = *lineValue(pickRow);
        if (pickText.startsWith('(') && pickText.endsWith(')') && !pickText.contains(")/(")) {
            QString in = pickText.mid(1, pickText.size() - 2);
            if (!in.contains('(') && !in.contains(')')) pickText = in;
        }
    } else {
        pickText = resultText(pickRow);
    }
    pickText = fitValue(lines[row], col, col, pickText);
    message(QString("%1 aus Zeile %2  (%3 von %4)  ·  %5+↑↓ anderes  ·  Tab fügt ein  ·  Esc bricht ab")
                .arg(values ? "Wert" : "Ergebnis").arg(pickRow + 1).arg(idx + 1).arg(hits.size())
                .arg(values ? "Strg" : "Alt"));
}

// ================= Zeichnen =================

bool Editor::isRaw(int r) const {
    if (rawAll || lines[r].isEmpty() || isComment(lines[r])) return true;
    if (r == row && !cfg.liveCursor) return true;
    if (mode_ == Visual || mode_ == VisualLine) {
        int a = std::min(anchor.r, row), b = std::max(anchor.r, row);
        if (r >= a && r <= b) return true;
    }
    return !layout::isMathy(lines[r]);
}

layout::BoxP Editor::boxFor(int r) const {
    auto it = layoutCache.find(lines[r]);
    if (it != layoutCache.end()) return *it;
    if (layoutCache.size() > 4000) layoutCache.clear();
    auto b = layout::layoutLine(lines[r], fnt, lopts());
    layoutCache.insert(lines[r], b);
    return b;
}

void Editor::setSettings(const Settings &s) {
    cfg = s;
    thm = &themeByName(s.theme);
    math::setDegrees(s.degrees);
    math::setDecimals(s.decimals);
    layoutCache.clear();
    clampCursor();
    update();
}

std::vector<layout::Stop> Editor::stopsFor(int r) const { return layout::caretStops(boxFor(r)); }

std::optional<layout::Stop> Editor::caretAt(int r, int c) const {
    std::optional<layout::Stop> best;
    int bestDist = 1 << 30;
    for (auto &st : stopsFor(r)) {
        int d = std::abs(st.pos - c);
        if (!best || d < bestDist || (d == bestDist && st.prio > best->prio)) {
            best = st;
            bestDist = d;
        }
    }
    return best;
}

// nächste sichtbare Cursor-Stelle (versteckte Klammern werden übersprungen)
int Editor::stepVisible(int c, int dir) const {
    int len = lines[row].size();
    int maxc = (mode_ == Insert) ? len : std::max(0, len - 1);
    std::vector<bool> vis(len + 1, false);
    for (auto &st : stopsFor(row))
        if (st.pos >= 0 && st.pos <= len && (mode_ == Insert || st.charW > 0 || st.prio == 3)) vis[st.pos] = true;
    for (int p = c + dir; p >= 0 && p <= maxc; p += dir)
        if (vis[p]) return p;
    return c;
}

double Editor::cursorX() const {
    if (isRaw(row)) return xOfCol(row, col);
    auto st = caretAt(row, col);
    return st ? st->x : 0;
}

bool Editor::fracOffer() const {
    if (mode_ != Insert || !cfg.autoFrac || cfg.allSlashFrac || col < 2 || cursorInComment()) return false;
    const QString &s = lines[row];
    if (s[col - 1] != '/') return false;
    if (col < s.size() && s[col] == '(') return false;
    QChar b = s[col - 2];
    return b.isLetterOrNumber() || b == ')' || b == QChar(0x00B2) || b == QChar(0x00B3);
}

void Editor::acceptFrac() {
    QString &s = lines[row];
    int slash = col - 1;
    modify();
    if (s[slash - 1] == ')') {
        // (a+b)/  ->  (a+b)/()
        s.insert(col, "()");
        col += 1;
    } else {
        int q = slash;
        while (q > 0 && (s[q - 1].isLetterOrNumber() || s[q - 1] == '.' || s[q - 1] == ',' ||
                         s[q - 1] == QChar(0x00B2) || s[q - 1] == QChar(0x00B3)))
            --q;
        QString op = s.mid(q, slash - q);
        s = s.left(q) + "(" + op + ")/()" + s.mid(col);
        col = q + op.size() + 4;
    }
    message("Bruch: ↑ ↓ wechselt oben/unten, Tab springt hinter den Bruch");
}

static double linePad(const QFontMetricsF &fm) { return fm.height() * 0.2; }

double Editor::lineAscent(int r) const {
    QFontMetricsF fm(fnt);
    double a = fm.ascent();
    if (!isRaw(r)) a = std::max(a, boxFor(r)->asc);
    return a + linePad(fm);
}

double Editor::lineHeight(int r) const {
    QFontMetricsF fm(fnt);
    double d = fm.descent();
    if (!isRaw(r)) d = std::max(d, boxFor(r)->desc);
    return lineAscent(r) + d + linePad(fm) + (r == row ? ghost2Height() : 0);
}

double Editor::gutterWidth() const {
    QFontMetricsF fm(fnt);
    int digits = std::max(3, int(QString::number(lines.size()).size()));
    return fm.horizontalAdvance('0') * digits * 0.8 + 18 + fm.height() * 0.3; // + Platz für den Fehlerpunkt
}

double Editor::textHeight() const {
    QFontMetricsF fm(fnt);
    return height() - 2 * (fm.height() + 6);
}

double Editor::xOfCol(int r, int c) const {
    QFontMetricsF fm(fnt);
    return fm.horizontalAdvance(lines[r].left(c));
}

int Editor::colAtX(int r, double x) const {
    QFontMetricsF fm(fnt);
    const QString &s = lines[r];
    double acc = 0;
    for (int i = 0; i < s.size(); ++i) {
        double w = fm.horizontalAdvance(s[i]);
        if (x < acc + w / 2) return i;
        acc += w;
    }
    return s.size();
}

void Editor::ensureVisible() {
    clampCursor();
    double avail = textHeight();
    if (row < topLine) topLine = row;
    double sum = 0;
    for (int r = topLine; r <= row; ++r) sum += lineHeight(r);
    while (sum > avail && topLine < row) sum -= lineHeight(topLine++);
    double cx = cursorX();
    double w = width() - gutterWidth() - 30;
    if (cx - hOffset > w) hOffset = cx - w + 60;
    if (cx < hOffset) hOffset = std::max(0.0, cx - 60);
}

void Editor::drawGhost(QPainter &p, double x, double base) const {
    QColor gc = thm->fg;
    gc.setAlphaF(thm->light ? 0.42 : 0.38);
    p.setPen(gc);
    QString g = ghost();
    if (!g.isEmpty()) {
        p.setFont(fnt);
        if (pickRow >= 0) {
            // Ergebnis-Vorschlag mitten in der Zeile: Hintergrund, damit er lesbar bleibt
            QFontMetricsF fm(fnt);
            QRectF bg(x + 1, base - fm.ascent(), fm.horizontalAdvance(g) + 4, fm.height());
            QColor b = thm->curLine == thm->bg ? thm->statusBg : thm->curLine;
            p.fillRect(bg, b);
            QColor c = thm->accent;
            p.setPen(c);
            p.drawText(QPointF(x + 3, base), g);
            return;
        }
        p.drawText(QPointF(x + 1, base), g);
    } else if (pmOfferHere()) {
        QFont f = fnt;
        f.setPointSizeF(fnt.pointSizeF() * 0.8);
        p.setFont(f);
        p.drawText(QPointF(x + 5, base), "→ ±  (Tab)");
    } else if (auto tv = tokenValue()) {
        QFont f = fnt;
        f.setPointSizeF(fnt.pointSizeF() * 0.8);
        p.setFont(f);
        p.drawText(QPointF(x + 5, base), "→ " + tv->second + "  (Tab)");
    } else if (QString fx = currentFix(); !fx.isEmpty()) {
        // richtige Variante der falschen Gleichung, gesetzt wie Mathe
        QFont f = fnt;
        f.setPointSizeF(fnt.pointSizeF() * 0.85);
        p.setFont(f);
        QFontMetricsF fm(f);
        QString arrow = "   → ";
        p.drawText(QPointF(x, base), arrow);
        double cx = x + fm.horizontalAdvance(arrow);
        layout::BoxP b = layout::layoutLine(fx, f, lopts());
        p.setPen(gc);
        b->draw(p, cx, base);
        cx += b->w;
        QFont h = fnt;
        h.setPointSizeF(fnt.pointSizeF() * 0.7);
        p.setFont(h);
        p.setPen(gc);
        int n = int(fixes().size());
        QString hint = n > 1 ? QString("   Tab · Strg+↑↓ %1/%2").arg(fixIndex() + 1).arg(n) : QString("   Tab");
        p.drawText(QPointF(cx, base), hint);
    } else if (fracOffer()) {
        QFont f = fnt;
        f.setPointSizeF(fnt.pointSizeF() * 0.75);
        p.setFont(f);
        p.drawText(QPointF(x + 6, base), "Tab ⇒ Bruch");
    }
}

void Editor::startEditing(bool atEnd) {
    if (!cfg.startInsert) return;
    if (atEnd) {
        row = lines.size() - 1;
        if (!lines[row].isEmpty()) {   // in eine neue Zeile unter dem Rest
            lines << QString();
            ++row;
        }
        col = 0;
    }
    setMode(Insert);
    ensureVisible();
    update();
}

// Direkt vor dem Cursor steht @2 / @-1 / @ oder eine definierte Variable -> ihr Wert
std::optional<std::pair<int, QString>> Editor::tokenValue() const {
    if (mode_ != Insert || col == 0 || pickRow >= 0 || cursorInComment()) return std::nullopt;
    const QString &s = lines[row];
    if (col < s.size() && (s[col].isLetterOrNumber() || s[col] == '_')) return std::nullopt;
    auto number = [this](const QString &v, int r) -> QString {
        // nicht exakte Werte (√2) als gerundete Zahl
        if (auto n = math::parse(v); n && !math::toPoly(n, defsBefore(r)))
            if (auto d = math::toDouble(n, defsBefore(r))) return math::formatApprox(*d, math::Style{});
        return v;
    };
    // negative Zahl hinter einem Rechenzeichen in Klammern: 2·(-4)
    auto wrap = [&](int start, const QString &v) { return std::make_pair(start, fitValue(s, start, col, v)); };
    // @2 / @-1 / @
    int k = col;
    while (k > 0 && s[k - 1].isDigit()) --k;
    int digitsStart = k;
    if (k > 0 && (s[k - 1] == '-' || s[k - 1] == QChar(0x2212)) && k - 1 > 0 && s[k - 2] == '@' && digitsStart < col) --k;
    if (k > 0 && s[k - 1] == '@') {
        int at = k - 1;
        QString ref = s.mid(at, col - at);
        QString num = ref.mid(1);
        int target = num.isEmpty() ? row - 1 : (num.startsWith('-') || num.startsWith(QChar(0x2212))) ? row - num.mid(1).toInt() : num.toInt() - 1;
        if (target < 0 || target >= lines.size() || target == row) return std::nullopt;
        auto v = lineValue(target);
        if (!v) return std::nullopt;
        return wrap(at, number(*v, target));
    }
    if (s[col - 1] == ')') return bracketValue();
    // Variable (auch "xl", "rp1"): der letzte Name der Buchstabenfolge vor dem Cursor
    int w = col;
    while (w > 0 && s[w - 1].isLetterOrNumber() && s[w - 1] != QChar(0x03C0)) --w;
    while (w < col && s[w].isDigit()) ++w;   // "2xl": die 2 gehört nicht zum Namen
    if (w >= col || !s[col - 1].isLetterOrNumber()) return std::nullopt;
    QString word = s.mid(w, col - w);
    bool split = w > 0 && s[w - 1] == ':';   // ":xl" = x·l
    math::Defs d = defsBefore(row);
    QStringList parts = math::splitWord(word, split ? math::Defs{} : d);
    // nur wenn das ganze Wort aus definierten Namen besteht ("sina" ist ein Wort, kein s·i·n·a)
    for (const QString &t : parts)
        if (!t[0].isDigit() && !d.count(t)) return std::nullopt;
    QString last = parts.last();
    auto it = d.find(last);
    if (it == d.end()) return std::nullopt;
    int start = col - last.size();
    if (split && start == w) --start;       // ":x" + Tab -> Wert ohne den Doppelpunkt
    // nicht in der eigenen Definition "a=…" links vom =
    if (!s.left(start).contains('=') && s.mid(col).trimmed().startsWith('=')) return std::nullopt;
    math::Style st;
    st.fracParens = true;
    QString v = math::formatValue(it->second, st);
    auto res = wrap(start, v);
    // "2a" heißt 2·a: ohne Malzeichen würde aus 2a mit a=2 "22"
    if (start >= 1) {
        QChar b = s[start - 1];
        if (b.isLetterOrNumber() || b == ')' || b == '.' || b == ',' || b == QChar(0x00B2) || b == QChar(0x00B3)) {
            if (!res.second.startsWith('(') && res.second.startsWith('-')) res.second = "(" + res.second + ")";
            res.second = "*" + res.second;
        }
    }
    return res;
}

// Direkt vor dem Cursor endet eine Klammer: 1+1(2+2) -> Ergebnis der Klammer (Anfang, Ersatz).
// Normale Klammern werden samt Klammern ersetzt (1+1*4), Funktionen/Wurzeln als Ganzes
// (sin(30) -> 0.5), Klammern von Hochzahlen und Brüchen behalten ihre Klammern (^(3), (4)/(5)).
std::optional<std::pair<int, QString>> Editor::bracketValue() const {
    const QString &s = lines[row];
    if (cursorInComment()) return std::nullopt;
    int close = col - 1;
    int depth = 0, open = -1;
    for (int k = close; k >= 0; --k) {
        if (s[k] == ')') ++depth;
        else if (s[k] == '(' && --depth == 0) { open = k; break; }
    }
    if (open < 0) return std::nullopt;
    QString inner = s.mid(open + 1, close - open - 1);
    if (inner.trimmed().isEmpty() || inner.contains('=') || inner.contains('|')) return std::nullopt;

    // was steht vor der Klammer?
    int start = open;
    bool keepParens = false;
    QString expr = inner;
    if (open > 0 && s[open - 1] == '^') keepParens = true;                       // Hochzahl
    else if (col < s.size() && s.mid(col, 2) == "/(") keepParens = true;         // Zähler
    else if (open >= 2 && s.mid(open - 2, 2) == ")/") keepParens = true;          // Nenner
    else if (open > 0 && s[open - 1] == QChar(0x221A)) start = open - 1;         // √(…)
    else if (open > 0 && s[open - 1] == ']') {                                   // √[n](…)
        int lb = s.lastIndexOf('[', open - 1);
        if (lb > 0 && s[lb - 1] == QChar(0x221A)) start = lb - 1;
        else return std::nullopt;
    } else {
        int w = open;
        while (w > 0 && s[w - 1].isLetter()) --w;
        if (w < open && math::functionNames().contains(s.mid(w, open - w))) start = w; // sin(…)
    }
    if (start < open) expr = s.mid(start, col - start);

    math::Defs d = defsBefore(row);
    math::Style st = math::detectStyle(expr);
    st.fracParens = !keepParens;   // in Hochzahl/Bruch keine verschachtelten Brüche
    auto v = math::evaluate(expr, d, st);
    if (!v || v->contains(QChar(0x2220))) return std::nullopt; // keine Polarform anbieten
    QString val = *v;
    if (keepParens) return std::make_pair(open + 1, val + ")");

    // Ergebnis aus mehreren Teilen (3+4i, (1)/(2)) bleibt geklammert
    bool compound = val.indexOf('+', 1) > 0 || val.indexOf('-', 1) > 0 || val.contains('/') || val.contains('*');
    int k = start - 1;
    while (k >= 0 && s[k] == ' ') --k;
    QChar b = k >= 0 ? s[k] : QChar();
    bool afterOp = k >= 0 && b != '(' && b != '=' && b != '|';
    if (compound && afterOp) val = "(" + val + ")";
    else val = fitValue(s, start, col, val);
    // 1(2+2) heißt 1·4: ohne Malzeichen würde daraus 14
    if (k == start - 1 && k >= 0 && (b.isLetterOrNumber() || b == ')' || b == '.' || b == ',' || b == QChar(0x00B2) || b == QChar(0x00B3)))
        val = "*" + val;
    if (col < s.size() && s[col].isDigit()) val += "*"; // (1+2)3 -> 3*3, nicht 33
    return std::make_pair(start, val);
}

void Editor::paintEvent(QPaintEvent *) {
    const Theme &T = *thm;
    const QColor &BG = T.bg, &FG = T.fg, &GUTTER = T.gutter, &GUTTER_CUR = T.gutterCur, &CURLINE = T.curLine,
                 &SEL = T.sel, &CURSOR = T.cursor, &STATUS_BG = T.statusBg, &MATH_FG = T.mathFg, &ERR = T.err,
                 &HINT = T.hint;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::TextAntialiasing);
    p.fillRect(rect(), BG);
    QFontMetricsF fm(fnt);
    double gw = gutterWidth();
    double th = textHeight();
    // Karo-Raster (Thema "Karopapier")
    auto drawGrid = [&](const QRectF &area) {
        if (!T.grid.isValid()) return;
        double step = std::round(fm.height() * 0.62);
        p.save();
        p.setClipRect(area);
        p.setRenderHint(QPainter::Antialiasing, false);
        p.setPen(QPen(T.grid, 1));
        for (double gx = gw + 2; gx < width(); gx += step) p.drawLine(QPointF(gx, area.top()), QPointF(gx, area.bottom()));
        for (double gy = 0; gy < th; gy += step)
            if (gy >= area.top() - step && gy <= area.bottom()) p.drawLine(QPointF(gw + 2, gy), QPointF(width(), gy));
        p.restore();
    };
    drawGrid(QRectF(gw, 0, width() - gw, th));
    double x0 = gw + 8 - hOffset;
    QRectF scene(0, 0, width(), th);
    p.setFont(fnt);
    decor::paintBackdrop(p, T, scene);

    Pos selA = anchor, selB{row, col};
    if (selB < selA) std::swap(selA, selB);
    bool vis = mode_ == Visual || mode_ == VisualLine;

    // bis zur letzten sichtbaren Zeile (großzügig) prüfen
    std::vector<QString> errs = lineErrors(topLine + int(th / std::max(1.0, fm.height())) + 2);
    if (T.decor != Decor::None) {
        // Figur unten rechts; reicht Text bis zu ihr, wird sie blass
        decor::State ds;
        QRectF fig = decor::figureRect(T, scene);
        double ly = 0;
        for (int r = topLine; r < lines.size() && ly < th; ++r) {
            double h = lineHeight(r);
            double right = x0 + (isRaw(r) ? fm.horizontalAdvance(lines[r]) : boxFor(r)->w);
            if (ly + h > fig.top() && ly < fig.bottom() && right > fig.left() - 12) ds.crowded = true;
            if (ly + h > fig.top() - 3 * fm.height() && ly < fig.top() && right > fig.left() - 70) ds.quiet = true;
            if (r == row) {
                QColor cl = CURLINE;
                cl.setAlphaF(0.7);
                p.fillRect(QRectF(0, ly, width(), h), cl);
                ds.look = QPointF(x0 + cursorX(), ly + h / 2);
            }
            ly += h;
        }
        // beim Schreiben zählt auch die Zeile darüber: die eigene wird erst nach Enter geprüft
        auto bad = [&](int r) { return r >= 0 && r < int(errs.size()) && !errs[r].isEmpty(); };
        ds.error = bad(row) || (mode_ == Insert && bad(row - 1));
        ds.awake = mode_ != Normal;
        ds.step = col;
        decor::paintFigure(p, T, scene, ds);
    }
    double y = 0;
    for (int r = topLine; r < lines.size() && y < th; ++r) {
        double h = lineHeight(r);
        double base = y + lineAscent(r);
        if (r == pickRow) {
            // Zeile, deren Ergebnis gerade vorgeschlagen wird
            QColor pc = SEL;
            pc.setAlphaF(0.45);
            p.fillRect(QRectF(gw + 2, y, width() - gw - 2, h), pc);
        }
        if (r == row && CURLINE != BG && T.decor == Decor::None) {
            QColor cl = CURLINE;
            if (T.grid.isValid()) cl.setAlphaF(0.6);
            p.fillRect(QRectF(0, y, width(), h), cl);
            drawGrid(QRectF(gw, y, width() - gw, h));
        }

        // Zeilennummern: aktuelle absolut, andere relativ (für 5j, 3dd …)
        QFont gf = fnt;
        gf.setPointSizeF(fnt.pointSizeF() * 0.8);
        p.setFont(gf);
        bool bad = r < int(errs.size()) && !errs[r].isEmpty();
        p.setPen(bad ? ERR : r == row ? GUTTER_CUR : GUTTER);
        if (bad) {
            // Fehlerpunkt am linken Rand (wie in IDEs)
            double rad = fm.height() * 0.24;
            double cy = base - fm.ascent() * 0.36;
            double cx = rad + 4;
            p.save();
            p.setBrush(ERR);
            p.setPen(Qt::NoPen);
            p.drawEllipse(QPointF(cx, cy), rad, rad);
            p.setPen(QPen(BG, std::max(1.5, rad * 0.28), Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(cx, cy - rad * 0.5), QPointF(cx, cy + rad * 0.1));
            p.drawPoint(QPointF(cx, cy + rad * 0.48));
            p.restore();
        }
        QString num = QString::number((r == row || !cfg.relNumbers) ? r + 1 : std::abs(r - row));
        p.drawText(QRectF(0, base - QFontMetricsF(gf).ascent(), gw - 8, QFontMetricsF(gf).height()),
                   Qt::AlignRight, num);

        p.save();
        p.setClipRect(QRectF(gw, y, width() - gw, h));
        if (isRaw(r)) {
            const QString &s = lines[r];
            // Auswahl
            if (vis && r >= selA.r && r <= selB.r) {
                double sx, ex;
                if (mode_ == VisualLine) {
                    sx = 0;
                    ex = std::max(fm.horizontalAdvance(s), fm.horizontalAdvance(' '));
                } else {
                    int a = r == selA.r ? selA.c : 0;
                    int b = r == selB.r ? std::min(int(s.size()), selB.c + 1) : s.size();
                    sx = xOfCol(r, a);
                    ex = xOfCol(r, b) + (r != selB.r ? fm.horizontalAdvance(' ') : 0);
                    if (ex <= sx) ex = sx + fm.horizontalAdvance(' ');
                }
                p.fillRect(QRectF(x0 + sx, y + linePad(fm) * 0.5, ex - sx, h - linePad(fm)), SEL);
            }
            p.setFont(fnt);
            p.setPen(FG);
            if (isComment(s) && r != row) {
                // Kommentar: Text gedämpft, danach eine Linie bis zum Rand (Abschnittstrenner)
                QString txt = s.trimmed().mid(2).trimmed();
                while (txt.startsWith('/')) txt = txt.mid(1).trimmed();
                double my = base - fm.ascent() * 0.35;
                double lx = x0;
                p.setPen(GUTTER);
                if (!txt.isEmpty()) {
                    QFont cf = fnt;
                    cf.setItalic(true);
                    p.setFont(cf);
                    p.drawText(QPointF(x0, base), txt);
                    lx = x0 + QFontMetricsF(cf).horizontalAdvance(txt) + fm.horizontalAdvance(' ');
                    p.setFont(fnt);
                }
                p.setPen(QPen(GUTTER, std::max(1.0, fm.height() * 0.06)));
                if (lx < width() - 8) p.drawLine(QPointF(lx, my), QPointF(width() - 8, my));
                p.setPen(FG);
            } else {
                p.drawText(QPointF(x0, base), s);
            }

            if (r == row) {
                double cx = x0 + xOfCol(r, col);
                double top = base - fm.ascent(), ch = fm.height();
                if (mode_ == Insert) {
                    drawGhost(p, cx, base);
                    p.fillRect(QRectF(cx, top, 2, ch), CURSOR);
                } else if (mode_ != Command && mode_ != Search) {
                    QString under = col < s.size() ? QString(s[col]) : QString(" ");
                    double cw = std::max(fm.horizontalAdvance(under), fm.horizontalAdvance(' ') * 0.8);
                    p.fillRect(QRectF(cx, top, cw, ch), CURSOR);
                    p.setPen(BG);
                    p.drawText(QPointF(cx, base), under);
                }
            }
        } else {
            p.setPen(MATH_FG);
            boxFor(r)->draw(p, x0, base);
            if (r == row && mode_ != Command && mode_ != Search) {
                if (auto st = caretAt(r, col)) {
                    double cx = x0 + st->x, top = base + st->top, ch = st->bottom - st->top;
                    if (mode_ == Insert) {
                        drawGhost(p, cx, base);
                        p.fillRect(QRectF(cx, top, 2, ch), CURSOR);
                    } else {
                        QColor cc = CURSOR;
                        cc.setAlphaF(0.55);
                        double cw = st->charW > 0 ? st->charW : 2;
                        p.fillRect(QRectF(cx, top, cw, ch), cc);
                    }
                }
            }
        }
        if (r == row) {
            if (QString g2 = ghost2(); !g2.isEmpty()) {
                // zweite Vorschlagszeile (− Variante) unter der Cursor-Zeile
                QColor gc = T.fg;
                gc.setAlphaF(T.light ? 0.42 : 0.38);
                p.setFont(fnt);
                p.setPen(gc);
                p.drawText(QPointF(x0, y + h - fm.descent() - linePad(fm)), g2);
            }
        }
        p.restore();
        y += h;
    }
    // Zeilen nach Dateiende wie in Vim (nicht bei Papier-Themen mit Trennlinie)
    p.setFont(fnt);
    p.setPen(GUTTER);
    double rh = fm.height() + 2 * linePad(fm);
    if (!T.gutterLine.isValid())
        for (; y < th; y += rh) p.drawText(QPointF(8, y + linePad(fm) + fm.ascent()), "~");
    if (T.gutterLine.isValid()) {
        p.setPen(QPen(T.gutterLine, 1));
        p.drawLine(QPointF(gw + 1.5, 0), QPointF(gw + 1.5, th));
    }

    // Statuszeile: Modus, Dateiname, rechts Variablen und Position
    double sh = fm.height() + 6;
    p.fillRect(QRectF(0, th, width(), height() - th), STATUS_BG);
    p.fillRect(QRectF(0, th, width(), 1), T.line());
    QFont sf = fnt;
    sf.setPointSizeF(fnt.pointSizeF() * 0.85);
    QFontMetricsF sfm(sf);
    QFont bf = sf;
    bf.setBold(true);
    bf.setPointSizeF(sf.pointSizeF() * 0.9);
    QString mname = modeName(mode_);
    QRectF pill(8, th + 4, QFontMetricsF(bf).horizontalAdvance(mname) + 18, sh - 6);
    QColor mc = modeColor(mode_, T);
    p.setPen(Qt::NoPen);
    p.setBrush(mc);
    p.drawRoundedRect(pill, 5, 5);
    p.setFont(bf);
    p.setPen(T.on(mc));
    p.drawText(pill, Qt::AlignCenter, mname);

    QRectF bar(pill.right() + 12, th + 1, width() - pill.right() - 22, sh);
    p.setFont(sf);
    p.setPen(FG);
    QString name = sfm.elidedText(fileName.isEmpty() ? "Unbenannt" : fileName, Qt::ElideMiddle, bar.width() * 0.5);
    p.drawText(bar, Qt::AlignVCenter, name);
    double left = bar.left() + sfm.horizontalAdvance(name) + 12;
    if (modified) {
        // Punkt = nicht gespeichert
        p.setPen(Qt::NoPen);
        p.setBrush(T.gutterCur);
        p.drawEllipse(QPointF(left - 2, bar.center().y()), 3.5, 3.5);
        left += 14;
    }

    double rx = bar.right();
    auto rightText = [&](const QString &s) {
        rx -= sfm.horizontalAdvance(s);
        p.setPen(HINT);
        p.drawText(QPointF(rx, bar.center().y() + (sfm.ascent() - sfm.descent()) / 2), s);
        rx -= 14;
    };
    rightText(QString("%1:%2").arg(row + 1).arg(col + 1));
    if (!pending.isEmpty() || count) rightText((count ? QString::number(count) : QString()) + pending);
    // Variablen als Kärtchen, soweit Platz ist; der Rest als "+3"
    math::Defs d = defsBefore(row + 1);
    QStringList vars;
    for (auto &[k, v] : d)
        vars << QString(k) + " = " + math::formatValue(v, {});
    auto chipW = [&](const QString &s) { return sfm.horizontalAdvance(s) + 14; };
    double room = rx - left, used = 0;
    int fit = 0;
    for (; fit < vars.size(); ++fit) {
        double more = fit + 1 < vars.size() ? sfm.horizontalAdvance("+99") + 8 : 0;
        if (used + chipW(vars[fit]) + 6 + more > room) break;
        used += chipW(vars[fit]) + 6;
    }
    if (fit < vars.size() && room > sfm.horizontalAdvance("+99")) rightText(QString("+%1").arg(vars.size() - fit)), rx += 8;
    for (int k = fit - 1; k >= 0; --k) {
        QRectF chip(rx - chipW(vars[k]), th + 4, chipW(vars[k]), sh - 6);
        p.setPen(QPen(T.line(), 1));
        p.setBrush(T.raised());
        p.drawRoundedRect(chip.adjusted(0.5, 0.5, -0.5, -0.5), 5, 5);
        p.setPen(FG);
        p.drawText(chip, Qt::AlignCenter, vars[k]);
        rx = chip.left() - 6;
    }

    // Befehlszeile / Meldung
    QRectF cr(10, th + sh, width() - 20, sh);
    p.setFont(fnt);
    auto errorText = [&](const QString &s) {
        p.setPen(Qt::NoPen);
        p.setBrush(ERR);
        p.drawEllipse(QPointF(cr.left() + 4, cr.center().y()), 4, 4);
        p.setPen(ERR);
        p.drawText(cr.adjusted(16, 0, 0, 0), Qt::AlignVCenter, s);
    };
    if (mode_ == Command || mode_ == Search) {
        QString t = (mode_ == Command ? ":" : "/") + cmdline;
        p.setPen(FG);
        p.drawText(cr, Qt::AlignVCenter, t);
        double cx = cr.left() + fm.horizontalAdvance(t);
        p.fillRect(QRectF(cx + 1, th + sh + 3, 2, sh - 6), CURSOR);
    } else if (!msg.isEmpty()) {
        if (msgError) errorText(msg);
        else {
            p.setPen(FG);
            p.drawText(cr, Qt::AlignVCenter, msg);
        }
    } else if (row < int(errs.size()) && !errs[row].isEmpty()) {
        errorText("Stimmt nicht: " + errs[row]);
    } else if (QString pr = suggestionProblem(); !pr.isEmpty()) {
        p.setPen(HINT);
        p.drawText(cr, Qt::AlignVCenter, pr);
    } else if (mode_ == Normal && lines.size() == 1 && lines[0].isEmpty()) {
        p.setPen(HINT);
        p.drawText(cr, Qt::AlignVCenter, "i = schreiben · Esc = Normalmodus · :w speichern · Strg+K Sonderzeichen · F1 Hilfe");
    }
}

// ================= Maus =================

Editor::Pos Editor::posAt(QPointF pt) const {
    double y = 0, my = std::min(pt.y(), textHeight() - 1);
    int target = lines.size() - 1;
    double rowBase = 0;
    for (int r = topLine; r < lines.size(); ++r) {
        double h = lineHeight(r);
        rowBase = y + lineAscent(r);
        if (my < y + h) { target = r; break; }
        y += h;
    }
    double rx = pt.x() - (gutterWidth() + 8 - hOffset);
    Pos p{target, 0};
    std::vector<layout::Stop> st = isRaw(target) ? std::vector<layout::Stop>{} : stopsFor(target);
    if (!st.empty()) {
        // nächste Cursor-Stelle in der gesetzten Zeile (auch Zähler/Nenner)
        double ry = my - rowBase, best = 1e18;
        for (auto &s : st) {
            double dy = ry < s.top ? s.top - ry : ry > s.bottom ? ry - s.bottom : 0;
            double d = std::abs(s.x - rx) + dy * 3 - s.prio * 0.5;
            if (d < best) { best = d; p.c = s.pos; }
        }
    } else {
        p.c = colAtX(target, rx);
    }
    p.c = std::clamp(p.c, 0, int(lines[target].size()));
    return p;
}

void Editor::mousePressEvent(QMouseEvent *e) {
    setFocus();
    if (e->position().y() >= textHeight()) return;
    if (mode_ == Visual || mode_ == VisualLine) endSelection();
    if (mode_ == Command || mode_ == Search) setMode(Normal);
    Pos p = posAt(e->position());
    row = p.r;
    col = p.c;
    dragging = e->button() == Qt::LeftButton;
    dragFrom = p;
    clampCursor();
    ensureVisible();
    update();
}

void Editor::mouseMoveEvent(QMouseEvent *e) {
    if (!dragging || !(e->buttons() & Qt::LeftButton)) return;
    Pos p = posAt(e->position());
    bool vis = mode_ == Visual || mode_ == VisualLine;
    if (p == dragFrom && !vis) return;
    startSelection();
    // Maus markiert zwischen zwei Zeichen [lo, hi); Visual zählt das Endzeichen mit
    Pos lo = dragFrom, hi = p;
    bool back = hi < lo;
    if (back) std::swap(lo, hi);
    Pos end = hi;
    if (end.c > 0) --end.c;
    else if (end.r > lo.r) { --end.r; end.c = lines[end.r].size(); }
    if (back) { anchor = end; row = lo.r; col = lo.c; }
    else { anchor = lo; row = end.r; col = end.c; }
    clampCursor();
    ensureVisible();
    update();
}

void Editor::mouseReleaseEvent(QMouseEvent *) {
    dragging = false;
}

void Editor::mouseDoubleClickEvent(QMouseEvent *e) {
    // Doppelklick markiert ein Wort / eine Zahl
    if (e->position().y() >= textHeight()) return;
    if (mode_ == Visual || mode_ == VisualLine) endSelection();
    Pos p = posAt(e->position());
    if (lines[p.r].isEmpty()) return;
    row = p.r;
    col = std::min(p.c, int(lines[p.r].size()) - 1);
    Pos a, b;
    if (!innerWord(a, b)) return;
    setMode(Visual);
    anchor = a;
    row = b.r;
    col = std::max(a.c, b.c - 1);
    dragging = false;
    update();
}

void Editor::wheelEvent(QWheelEvent *e) {
    int steps = e->angleDelta().y() / 40;
    topLine = std::clamp(topLine - steps, 0, std::max(0, int(lines.size()) - 1));
    // Cursor im Bild halten
    if (row < topLine) row = topLine;
    double sum = 0;
    int r = topLine;
    for (; r < lines.size(); ++r) {
        sum += lineHeight(r);
        if (sum > textHeight()) break;
    }
    if (row >= r && r > topLine) row = r - 1;
    clampCursor();
    update();
}
