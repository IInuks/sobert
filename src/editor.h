// Vim-artiger Editor mit Mathe-Darstellung und grauen Vorschlägen.
// Die Cursor-Zeile ist Rohtext, alle anderen Zeilen werden als Mathe gesetzt.
#pragma once

#include "mathengine.h"
#include "mathlayout.h"
#include "theme.h"

#include <QHash>
#include <QStringList>
#include <QWidget>
#include <functional>
#include <set>

class Editor : public QWidget {
    Q_OBJECT
public:
    enum Mode { Normal, Insert, Visual, VisualLine, Command, Search };
    struct Settings {
        bool autoFrac = true;      // "3/" -> Tab macht einen Bruch
        bool allSlashFrac = false; // jedes a/b als Bruch zeigen
        bool liveCursor = true;    // Cursor-Zeile auch als Mathe zeigen
        bool suggestions = true;   // Rechenergebnisse vorschlagen
        bool simplify = true;      // "= Enter" fasst zusammen
        bool relNumbers = false;   // relative Zeilennummern (wie Vim)
        bool autoClose = true;     // ( tippt gleich ) dazu
        bool degrees = true;       // sin/cos/tan in Grad (sonst Bogenmaß)
        bool expMode = true;       // ^ öffnet eine Hochzahl ^() zum Reinschreiben
        bool spaceExit = true;     // Leertaste springt aus Bruch/Hochzahl
        bool startInsert = true;   // nach Öffnen/Neu im Einfügemodus (Datei: am Ende)
        bool fixSuggest = true;    // falsche Gleichung: Korrektur vorschlagen (Strg+↑↓ blättert)
        bool jumpMarked = true;    // Alt+↑↓: nur doppelt unterstrichene Ergebnisse (sonst alle)
        bool pmOffer = true;       // "+-" -> Tab macht ±
        bool pmSplit = true;       // ± in der Rechnung: = Enter schlägt + und − in zwei Zeilen vor
        bool liveUpdate = true;    // Wert darüber geändert: Ergebnisse/Umformungen darunter rechnen sich neu
        int decimals = 4;          // Nachkommastellen bei gerundeten Ergebnissen
        QString theme = "Dunkel";
    };

    explicit Editor(QWidget *parent = nullptr);

    QString text() const { return lines.join('\n'); }
    void setText(const QString &t);
    bool isModified() const { return modified; }
    void setModified(bool m);
    Mode mode() const { return mode_; }
    QStringList lineList() const { return lines; }
    int cursorRow() const { return row; }
    int cursorCol() const { return col; }

    void insertSnippet(const QString &text, int cursorBack);
    void insertFraction() { insertSnippet("()/()", 4); }
    void startEditing(bool atEnd);   // je nach Einstellung in den Einfügemodus
    void setSettings(const Settings &s);
    const Settings &settings() const { return cfg; }
    void zoom(int delta);
    void toggleRaw();
    void message(const QString &m, bool error = false);
    void setFileName(const QString &name) { fileName = name; update(); }

    // vom Hauptfenster gesetzt
    std::function<bool(const QString &path)> onSave;     // leer = aktueller Pfad
    std::function<bool(const QString &path, bool force)> onOpen;
    std::function<void(bool force)> onQuit;
    std::function<void(bool force)> onNew;
    std::function<void()> onHelp;
    std::function<void()> onCharMenu;
    std::function<void()> onSettings;
    std::function<void()> onStart;
    std::function<void(const QString &dir)> onWorkspace;  // :ordner [pfad]

signals:
    void modifiedChanged(bool);
    void settingsChanged();

protected:
    void paintEvent(QPaintEvent *) override;
    void keyPressEvent(QKeyEvent *e) override;
    void inputMethodEvent(QInputMethodEvent *e) override;
    QVariant inputMethodQuery(Qt::InputMethodQuery q) const override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;
    bool focusNextPrevChild(bool) override { return false; }
    void resizeEvent(QResizeEvent *) override { ensureVisible(); }

private:
    struct Pos {
        int r = 0, c = 0;
        bool operator<(const Pos &o) const { return r < o.r || (r == o.r && c < o.c); }
        bool operator==(const Pos &o) const { return r == o.r && c == o.c; }
    };
    struct Snapshot { QStringList lines; int row, col; };
    struct Motion { Pos to; bool linewise = false, inclusive = false, ok = false; };

    // Inhalt
    QStringList lines{QString()};
    int row = 0, col = 0;
    bool modified = false;
    Mode mode_ = Normal;
    QString fileName;

    // Vim-Zustand
    int count = 0;
    QString pending;           // "d", "c", "y", "g", "r", "di", "z" …
    Pos anchor;                // Visual-Anker
    QString reg;
    bool regLinewise = false;
    QString cmdline;
    QStringList cmdHistory;
    int cmdHistPos = -1;
    QString lastSearch;
    QString msg;
    bool msgError = false;

    // Markieren wie in normalen Editoren (Maus, Umschalt+Pfeile, Strg+A/C/X/V)
    bool selFromInsert = false; // Auswahl kam aus dem Einfügemodus -> danach dorthin zurück
    bool dragging = false;
    Pos dragFrom;               // Maus: Stelle zwischen zwei Zeichen, an der gedrückt wurde

    // Undo
    std::vector<Snapshot> undoStack, redoStack;
    Snapshot insertStart;
    bool insertDirty = false;

    // Vorschläge
    int pendingRow = -1;
    QString pendingLine;
    QString pendingLine2;      // ± geteilt: zweite vorgeschlagene Zeile (− Variante)
    bool dismissed = false;
    int pickRow = -1;          // Alt+↑↓: Zeile, deren Ergebnis gerade vorgeschlagen wird
    QString pickText;
    QStringList liveBase, liveOut; // Stand vor der Bearbeitung / was live hineingeschrieben wurde
    int liveRow = -1;
    bool liveReset = true;
    int fixIdx = 0, fixRow = -1; // Strg+↑↓: welche Korrektur gerade gezeigt wird
    QString fixLine;
    mutable QString fixKey;      // Zwischenspeicher für fixes()
    mutable std::vector<QString> fixList;

    // Darstellung
    Settings cfg;
    const Theme *thm = &themes().front();
    bool rawAll = false;
    QFont fnt;
    double hOffset = 0;
    int topLine = 0;
    mutable QHash<QString, layout::BoxP> layoutCache;

    // --- Bearbeiten ---
    void modify();
    void undo();
    void redo();
    void setMode(Mode m);
    void clampCursor();
    void insertText(const QString &t);
    QString rangeText(Pos a, Pos b) const;      // [a, b)
    void removeRange(Pos a, Pos b);
    void yank(const QString &t, bool linewise);
    void paste(bool before);
    void applyOperator(QChar op, const Motion &m);
    bool keySelection(QKeyEvent *e); // Strg+A/C/X/V, Umschalt+Pfeile, Tippen ersetzt Auswahl
    void selectionRange(Pos &a, Pos &b, bool *linewise) const; // [a, b)
    void startSelection();
    void endSelection();
    void pasteClipboard();
    void deleteLines(int r1, int r2, bool toReg);
    void joinLines(int n);

    // --- Bewegung ---
    Motion motion(const QString &key, int n);
    Pos wordForward(Pos p, bool toEnd) const;
    Pos wordBackward(Pos p) const;
    int firstNonBlank(int r) const;
    bool innerWord(Pos &a, Pos &b) const;
    void search(bool forward, bool skipCurrent = true);

    // --- Tasten ---
    void keyNormal(QKeyEvent *e);
    void keyInsert(QKeyEvent *e);
    void keyVisual(QKeyEvent *e);
    void keyCmdline(QKeyEvent *e);
    void runCommand(const QString &cmd);
    bool handleMathEnter();
    bool pmPlan(int r, QString *plus, QString *minus, int *prefix) const; // ± -> + / − Zeile
    QString ghost2() const;          // zweite Vorschlagszeile unter dem Cursor (±)
    double ghost2Height() const;
    bool pmOfferHere() const;        // "+-" vor dem Cursor -> Tab macht ±
    bool enterPlan(int r, QString *out, int *outPrefix, QString *outMsg, QString *errMsg) const;
    QString inlineEnterSuggestion() const; // "1+1=2 =" -> " 2=2" in derselben Zeile
    std::vector<QString> lineErrors(int upTo) const; // falsche Gleichungen ("1=2"), leer = ok
    bool typeCaret();               // ^ als Hochzahl öffnen
    void pickResult(int dir, bool values = false); // Alt+↑↓ Ergebnisse, Strg+↑↓ auch Werte (a=4)
    bool hasConstResult(int r) const; // hinter dem letzten = steht ein Zahlenwert
    // Live nachrechnen: Zustand, bevor die Cursor-Zeile bearbeitet wurde
    void liveBegin();
    void liveRecalc();
    void liveStep(math::Defs &d, std::set<QString> &global, int i) const;
    QString planFor(int p) const;  // was Enter unter Zeile p vorschlagen würde (null = nichts)
    bool isResultRow(int r) const;
    void dropEmptyMark();           // "x=.." ohne Ergebnis -> "x="
    QString resultText(int r) const;
    int resultCol(int r) const;     // Spalte, an der das Ergebnis beginnt (-1 = keins)

    // --- Mathe ---
    math::Defs defsBefore(int r, int depth = 0) const;
    std::optional<QString> lineValue(int r, int depth = 0, bool full = false) const;   // Ergebnis von Zeile r
    QString expandRefs(const QString &text, int r, int depth = 0, QString *err = nullptr) const; // @3, @-1, @
    QString liveSuggestion() const;
    QString suggestionExpr(const QString &line) const;
    QString suggestionProblem() const;
    static QString normalizeInput(QString t);
    QString ghost() const;
    bool cursorInComment() const;       // in //-Zeile oder hinter #
    std::vector<QString> fixes() const;  // falsche Gleichung am Cursor: richtige Varianten
    int fixIndex() const;                // gerade gezeigte Variante
    QString currentFix() const;
    QString findEquation(int r, const QString &beforePipe) const;

    // --- Zeichnen ---
    bool isRaw(int r) const;
    layout::BoxP boxFor(int r) const;
    double lineAscent(int r) const;
    double lineHeight(int r) const;
    double gutterWidth() const;
    double textHeight() const;
    double xOfCol(int r, int c) const;
    layout::Options lopts() const { layout::Options o; o.allSlashFrac = cfg.allSlashFrac; return o; }
    std::vector<layout::Stop> stopsFor(int r) const;
    std::optional<layout::Stop> caretAt(int r, int c) const;
    int stepVisible(int c, int dir) const;
    double cursorX() const;
    void drawGhost(QPainter &p, double x, double base) const;
    bool fracOffer() const;
    std::optional<std::pair<int, QString>> tokenValue() const; // @2 / a vor dem Cursor -> (Anfang, Wert)
    std::optional<std::pair<int, QString>> bracketValue() const; // 1+1(2+2) -> Ergebnis der Klammer
    void acceptFrac();
    int colAtX(int r, double x) const;
    Pos posAt(QPointF pt) const;   // Mausposition -> Zeile/Spalte
    void ensureVisible();
};
