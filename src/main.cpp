#include "charmenu.h"
#include "editor.h"

#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QLabel>
#include <QSettings>
#include <QDialog>
#include <QDir>
#include <QScrollBar>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QKeyEvent>
#include <QMainWindow>
#include <QMenuBar>
#include <QMessageBox>
#include <QTabWidget>
#include <QTextBrowser>
#include <QVBoxLayout>

// ---------- Hilfe ----------

static QString table(const QString &title, const std::vector<std::pair<QString, QString>> &rows) {
    QString h = "<h3>" + title + "</h3><table cellspacing=0 cellpadding=4 width='100%'>";
    for (auto &[k, d] : rows)
        h += "<tr><td width='34%'><code style='color:#e5c07b'>" + k.toHtmlEscaped() +
             "</code></td><td>" + d.toHtmlEscaped() + "</td></tr>";
    return h + "</table>";
}

static QString keysHtml() {
    QString h;
    h += table("Überall", {
        {"F1", "Diese Hilfe"},
        {"Strg+K", "Sonderzeichen-Menü (auch per Maus: Menü „Zeichen“)"},
        {"Strg+B", "Bruch einsetzen – Cursor steht im Zähler"},
        {"Strg+,", "Einstellungen"},
        {"F2", "Mathe-Ansicht ↔ Rohtext"},
        {"Strg+S", "Speichern"},
        {"Strg++ / Strg+-", "Schrift größer / kleiner"},
    });
    h += table("Modi", {
        {"Esc", "zurück in den Normalmodus"},
        {"i  a", "Einfügen vor / nach dem Cursor"},
        {"I  A", "Einfügen am Zeilenanfang / -ende"},
        {"o  O", "neue Zeile darunter / darüber"},
        {"v  V", "Auswahl zeichenweise / zeilenweise"},
        {":", "Befehlszeile"},
        {"/", "Suchen"},
    });
    h += table("Bewegen (Normalmodus, mit Zahl davor: 5j, 3w …)", {
        {"h j k l  /  Pfeile", "links, runter, hoch, rechts"},
        {"w  b  e", "nächstes Wort, Wort zurück, Wortende"},
        {"0  ^  $", "Zeilenanfang, erstes Zeichen, Zeilenende"},
        {"gg  G", "Anfang / Ende der Datei (5G = Zeile 5)"},
        {"{  }", "Absatz zurück / vor"},
        {"Strg+D  Strg+U", "halbe Seite runter / hoch"},
        {"zz", "Cursor-Zeile in die Mitte"},
        {"n  N", "nächster / vorheriger Suchtreffer"},
        {"Enter", "nächste Zeile"},
    });
    h += table("Bearbeiten (Normalmodus)", {
        {"x  X", "Zeichen löschen (unter / vor Cursor)"},
        {"dd  3dd", "Zeile(n) löschen"},
        {"dw  d$  diw  dG …", "löschen mit Bewegung"},
        {"cc  cw  ciw  C", "ändern (löschen + Einfügen)"},
        {"yy  yw  Y", "kopieren"},
        {"p  P", "einfügen nach / vor"},
        {"D", "bis Zeilenende löschen"},
        {"s  S", "Zeichen / Zeile ersetzen"},
        {"r<Zeichen>", "ein Zeichen ersetzen"},
        {"J", "Zeilen verbinden"},
        {"~", "Groß-/Kleinschreibung tauschen"},
        {"u  Strg+R", "rückgängig / wiederholen"},
    });
    h += table("Auswahl (v / V)", {
        {"Bewegungen", "Auswahl erweitern"},
        {"d  x", "löschen"},
        {"y", "kopieren"},
        {"c  s", "ändern"},
        {"J", "Zeilen verbinden"},
        {"o", "zum anderen Ende springen"},
    });
    h += table("Einfügemodus", {
        {"Tab", "grauen Vorschlag annehmen · nach 3/ einen Bruch machen · in Bruch/Wurzel/Hochzahl: dahinter springen"},
        {"↑  ↓", "im Bruch: zwischen Zähler und Nenner wechseln (sonst Zeile hoch/runter)"},
        {"←  →", "über versteckte Klammern hinweg bewegen"},
        {"Esc", "Vorschlag ignorieren und Normalmodus"},
        {"Enter", "neue Zeile / Umformung / Abschreiben"},
        {"Strg+W", "Wort davor löschen"},
        {"Strg+U", "bis Zeilenanfang löschen"},
    });
    return h;
}

static QString commandsHtml() {
    return table("Befehle (mit : im Normalmodus)", {
        {":w", "speichern"},
        {":w datei.txt", "speichern unter"},
        {":q", "beenden (warnt bei Ungespeichertem)"},
        {":q!", "beenden ohne Speichern"},
        {":wq  :x", "speichern und beenden"},
        {":e datei.txt", "Datei öffnen (:e ohne Namen = Dialog)"},
        {":neu", "neues leeres Dokument"},
        {":12", "zu Zeile 12 springen"},
        {":@3  :@-1", "Ergebnis von Zeile 3 / der Zeile darüber als Zahl einfügen"},
        {":vars", "alle definierten Variablen zeigen"},
        {":zeichen", "Sonderzeichen-Menü"},
        {":roh", "Mathe-Ansicht ↔ Rohtext (wie F2)"},
        {":bruch", "Bruch einsetzen (wie Strg+B)"},
        {":einstellungen  :set", "Einstellungen (wie Strg+,)"},
        {":hilfe", "diese Hilfe"},
        {"↑ ↓", "frühere Befehle"},
    });
}

static QString mathHtml() {
    return R"(
<h3>Rechnen</h3>
<p>Schreib eine Rechnung mit <code>=</code> am Ende, z.B. <code>3·4+2=</code>.
Das Ergebnis erscheint grau, <b>Tab</b> übernimmt es.
Nur reine Zahlen werden ausgerechnet – Gleichungen löst du selbst.</p>
<p>Geht: <code>+ - * · : / ^ ( )</code>, Dezimalkomma, <code>√16</code>, <code>∛27</code>,
<code>√[5](32)</code>, <code>π</code>. Nicht abbrechende Ergebnisse werden auf 4 Stellen gerundet.
Fehlende Klammern am Ende werden fürs Rechnen ergänzt.</p>

<h3>Funktionen</h3>
<p><code>sin cos tan cot arcsin arccos arctan</code> (auch <code>asin acos atan</code>),
<code>sinh cosh tanh</code>, <code>ln</code>, <code>log</code>/<code>lg</code> (Zehnerlogarithmus),
<code>exp</code>, <code>abs</code>, <code>sqrt</code>.<br>
Schreibweise: <code>sin(30)</code>, <code>sin 30°</code> oder <code>sinx</code>.
Winkel sind in <b>Grad</b> – umstellen auf Bogenmaß in den Einstellungen (Strg+,).
Mit <code>°</code> hinter einer Zahl ist sie auch im Bogenmaß-Modus in Grad gemeint.
Alle Funktionen sind auch im Strg+K-Menü unter „Funktionen“ (Suche: „sin“, „log“ …).</p>

<h3>Variablen</h3>
<p><code>a=10</code> in einer Zeile definiert <code>a</code> für alle Zeilen darunter.
Danach ergibt <code>a·2=</code> den Vorschlag <code>20</code>. Auch <code>b=2a+1</code> geht.
Die aktuellen Werte stehen unten rechts in der Statuszeile (<code>:vars</code> zeigt alle).</p>

<h3>Ergebnis einer anderen Zeile: @</h3>
<p><code>@3</code> ist das Ergebnis von Zeile 3, <code>@-1</code> das der Zeile darüber,
<code>@-2</code> zwei darüber (passt zu den relativen Zeilennummern links), <code>@</code> allein = Zeile darüber.<br>
Als Befehl: <code>:@3</code> im Normalmodus fügt das Ergebnis von Zeile 3 als Zahl hinter dem Cursor ein.<br>
Beispiel: Zeile 1 <code>3·4=12</code>, dann <code>@1+1=</code> → <code>13</code>. Geht auch in Definitionen: <code>a=@2</code>.<br>
Das Ergebnis einer Zeile ist die letzte Seite, die sich ausrechnen lässt. Nicht exakte Werte wie √2
werden ungerundet weitergegeben.</p>

<h3>Umformen mit |</h3>
<p><code>a+b=7 | -b</code> und <b>Enter</b> → die nächste Zeile schlägt <code>a=7-b</code> vor, <b>Tab</b> übernimmt.<br>
Die Umformung kann auch allein in der Zeile unter der Gleichung stehen: <code>| ·2</code></p>
<p>Erlaubt: <code>| +x</code> <code>| -3</code> <code>| ·2</code> <code>| :4</code> <code>| /(a+b)</code>
<code>| ^2</code> <code>| ²</code> <code>| √</code> <code>| ∛</code> <code>| √[n]</code></p>

<h3>Zusammenfassen mit = Enter</h3>
<p>Gleichung: <code>1+4+6=11 =</code> und <b>Enter</b> → nächste Zeile schlägt <code>11=11</code> vor.
Mit Variablen genauso: <code>2a+3a+b=7 =</code> → <code>5a+b=7</code>.</p>
<p>Rechnung ohne Gleichung: <code>3·4+2a+a =</code> und <b>Enter</b> → die nächste Zeile beginnt mit
<code>= </code> und schlägt <code>12+3a</code> vor. Ist nichts zusammenzufassen, aber die Variablen sind
definiert, wird der Wert vorgeschlagen. <b>Tab</b> übernimmt immer.</p>

<h3>Brüche</h3>
<p><b>Strg+B</b> setzt einen leeren Bruch ein. Du schreibst den Zähler, mit <b>↓</b> geht es in den Nenner,
mit <b>↑</b> zurück, <b>Tab</b> springt hinter den Bruch.</p>
<p>Tippst du <code>3/</code>, erscheint „Tab ⇒ Bruch“: Tab macht daraus einen echten Bruch mit 3 oben.
Ohne Tab bleibt <code>/</code> ein normaler Schrägstrich. Abschalten geht in den Einstellungen (Strg+,).</p>
<p>In der Datei steht ein Bruch als <code>(3)/(4)</code>.</p>

<h3>Schreibweise</h3>
<p>Alle Zeilen werden schön gesetzt, auch die, in der du schreibst:<br>
<code>(3)/(4)</code> und <code>(a+b)/(c-d)</code> → echte Brüche (Klammern fallen weg)<br>
<code>√(x+1)</code>, <code>∛8</code>, <code>√[n](x)</code> → Wurzelzeichen mit Index<br>
<code>x^2</code>, <code>(a+b)^(n-1)</code> → Hochzahlen<br>
F2 schaltet zwischen Mathe-Ansicht und Rohtext. In Auswahl (v/V) ist die Zeile immer Rohtext.</p>
)";
}

class HelpDialog : public QDialog {
public:
    explicit HelpDialog(QWidget *parent) : QDialog(parent) {
        setWindowTitle("Hilfe");
        resize(720, 640);
        setStyleSheet("QDialog{background:#1e1f24;} QTextBrowser{background:#1e1f24;color:#d7dae0;border:none;}"
                      "QTabWidget::pane{border:none;} QTabBar::tab{background:#2a2d34;color:#d7dae0;padding:6px 14px;}"
                      "QTabBar::tab:selected{background:#3d5a80;}");
        auto *lay = new QVBoxLayout(this);
        tabs = new QTabWidget(this);
        auto add = [this](const QString &title, const QString &html) {
            auto *b = new QTextBrowser(tabs);
            b->setHtml("<style>code{font-family:monospace;}</style>" + html +
                       "<p style='color:#7f8794'>Tab / Shift+Tab bzw. h l: Reiter wechseln · j k: scrollen · Esc / q: schließen</p>");
            b->installEventFilter(this);
            tabs->addTab(b, title);
        };
        add("Tastenkürzel", keysHtml());
        add("Mathe", mathHtml());
        add("Befehle", commandsHtml());
        lay->addWidget(tabs);
    }

protected:
    bool eventFilter(QObject *o, QEvent *e) override {
        if (e->type() == QEvent::KeyPress) {
            auto *k = static_cast<QKeyEvent *>(e);
            auto *b = static_cast<QTextBrowser *>(o);
            int n = tabs->count();
            switch (k->key()) {
            case Qt::Key_Tab: case Qt::Key_L: tabs->setCurrentIndex((tabs->currentIndex() + 1) % n); return true;
            case Qt::Key_Backtab: case Qt::Key_H: tabs->setCurrentIndex((tabs->currentIndex() + n - 1) % n); return true;
            case Qt::Key_J: b->verticalScrollBar()->triggerAction(QAbstractSlider::SliderSingleStepAdd); return true;
            case Qt::Key_K: b->verticalScrollBar()->triggerAction(QAbstractSlider::SliderSingleStepSub); return true;
            case Qt::Key_Q: case Qt::Key_F1: close(); return true;
            default: break;
            }
        }
        return QDialog::eventFilter(o, e);
    }

private:
    QTabWidget *tabs;
};

// ---------- Einstellungen ----------

class SettingsDialog : public QDialog {
public:
    SettingsDialog(QWidget *parent, Editor *ed) : QDialog(parent), ed(ed) {
        setWindowTitle("Einstellungen");
        setStyleSheet("QDialog{background:#1e1f24;} QCheckBox{color:#d7dae0;padding:6px;}"
                      "QCheckBox:focus{background:#2a2d34;border-radius:4px;} QLabel{color:#7f8794;}");
        auto *lay = new QVBoxLayout(this);
        Editor::Settings c = ed->settings();
        add(lay, "Bruch-Vorschlag beim Tippen von /   (Tab macht den Bruch)", &Editor::Settings::autoFrac, c);
        add(lay, "Jedes a/b sofort als Bruch zeigen   (ohne Tab)", &Editor::Settings::allSlashFrac, c);
        add(lay, "Zeile mit dem Cursor auch als Mathe zeigen", &Editor::Settings::liveCursor, c);
        add(lay, "Rechenergebnisse vorschlagen   (1+1= → 2)", &Editor::Settings::suggestions, c);
        add(lay, "= Enter fasst zusammen   (1+4+6=11 → 11=11)", &Editor::Settings::simplify, c);
        add(lay, "Relative Zeilennummern   (für 5j, 3dd …)", &Editor::Settings::relNumbers, c);
        add(lay, "Klammern automatisch schließen   ( → ()", &Editor::Settings::autoClose, c);
        add(lay, "Winkel in Grad   (aus = Bogenmaß)   sin(30) = 0.5", &Editor::Settings::degrees, c);
        lay->addWidget(new QLabel("j k / ↑ ↓ = wählen · Leertaste = umschalten · Esc / Enter = schließen", this));
        boxes.front()->setFocus();
    }

protected:
    void keyPressEvent(QKeyEvent *e) override {
        int i = focusIndex();
        switch (e->key()) {
        case Qt::Key_J: case Qt::Key_Down: boxes[(i + 1) % boxes.size()]->setFocus(); return;
        case Qt::Key_K: case Qt::Key_Up: boxes[(i + boxes.size() - 1) % boxes.size()]->setFocus(); return;
        case Qt::Key_Return: case Qt::Key_Enter: case Qt::Key_Q: accept(); return;
        default: QDialog::keyPressEvent(e);
        }
    }

private:
    Editor *ed;
    std::vector<QCheckBox *> boxes;

    int focusIndex() const {
        for (size_t k = 0; k < boxes.size(); ++k)
            if (boxes[k]->hasFocus()) return int(k);
        return 0;
    }

    void add(QVBoxLayout *lay, const QString &text, bool Editor::Settings::*field, const Editor::Settings &c) {
        auto *b = new QCheckBox(text, this);
        b->setChecked(c.*field);
        connect(b, &QCheckBox::toggled, this, [this, field](bool on) {
            Editor::Settings s = ed->settings();
            s.*field = on;
            ed->setSettings(s);
            save(s);
        });
        lay->addWidget(b);
        boxes.push_back(b);
    }

public:
    static void save(const Editor::Settings &s) {
        QSettings q;
        q.setValue("autoFrac", s.autoFrac);
        q.setValue("allSlashFrac", s.allSlashFrac);
        q.setValue("liveCursor", s.liveCursor);
        q.setValue("suggestions", s.suggestions);
        q.setValue("simplify", s.simplify);
        q.setValue("relNumbers", s.relNumbers);
        q.setValue("autoClose", s.autoClose);
        q.setValue("degrees", s.degrees);
    }
    static Editor::Settings load() {
        QSettings q;
        Editor::Settings s;
        s.autoFrac = q.value("autoFrac", s.autoFrac).toBool();
        s.allSlashFrac = q.value("allSlashFrac", s.allSlashFrac).toBool();
        s.liveCursor = q.value("liveCursor", s.liveCursor).toBool();
        s.suggestions = q.value("suggestions", s.suggestions).toBool();
        s.simplify = q.value("simplify", s.simplify).toBool();
        s.relNumbers = q.value("relNumbers", s.relNumbers).toBool();
        s.autoClose = q.value("autoClose", s.autoClose).toBool();
        s.degrees = q.value("degrees", s.degrees).toBool();
        return s;
    }
};

// ---------- Hauptfenster ----------

class MainWindow : public QMainWindow {
public:
    MainWindow() {
        ed = new Editor(this);
        setCentralWidget(ed);
        resize(900, 650);
        setStyleSheet("QMainWindow{background:#1e1f24;} QMenuBar{background:#2a2d34;color:#d7dae0;}"
                      "QMenuBar::item:selected{background:#3d5a80;} QMenu{background:#2a2d34;color:#d7dae0;}"
                      "QMenu::item:selected{background:#3d5a80;}");

        auto *file = menuBar()->addMenu("&Datei");
        file->addAction("&Neu   (:neu)", QKeySequence::New, this, [this] { newDoc(false); });
        file->addAction("Ö&ffnen…   (:e)", QKeySequence::Open, this, [this] { open({}, false); });
        file->addAction("&Speichern   (:w)", QKeySequence::Save, this, [this] { save({}); });
        file->addAction("Speichern &unter…", QKeySequence::SaveAs, this, [this] { saveAs(); });
        file->addSeparator();
        file->addAction("&Beenden   (:q)", QKeySequence::Quit, this, [this] { close(); });

        auto *chars = menuBar()->addMenu("&Zeichen");
        chars->addAction("Sonderzeichen…", QKeySequence("Ctrl+K"), this, [this] { charMenu(); });
        chars->addAction("Bruch einsetzen", QKeySequence("Ctrl+B"), this, [this] { ed->insertFraction(); });
        chars->addSeparator();
        // Schnellzugriff per Maus
        for (const char *g : {"Wurzeln & Brüche", "Funktionen", "Rechenzeichen", "Griechisch", "Mengen", "Logik & Pfeile"}) {
            auto *sub = chars->addMenu(QString::fromUtf8(g));
            for (auto &e : charEntries()) {
                if (e.group != QString::fromUtf8(g)) continue;
                const CharEntry *ep = &e;
                sub->addAction(e.show + "    " + e.names.section(' ', 0, 0), this,
                               [this, ep] { ed->insertSnippet(ep->insert, ep->cursorBack); });
            }
        }

        auto *view = menuBar()->addMenu("&Ansicht");
        view->addAction("Mathe ↔ Rohtext", QKeySequence(Qt::Key_F2), this, [this] { ed->toggleRaw(); });
        view->addAction("Größer", QKeySequence("Ctrl++"), this, [this] { ed->zoom(1); });
        view->addAction("Größer", QKeySequence("Ctrl+="), this, [this] { ed->zoom(1); });
        view->addAction("Kleiner", QKeySequence("Ctrl+-"), this, [this] { ed->zoom(-1); });
        view->addSeparator();
        view->addAction("Einstellungen…", QKeySequence("Ctrl+,"), this, [this] { settings(); });

        auto *help = menuBar()->addMenu("&Hilfe");
        help->addAction("Hilfe && Tastenkürzel", QKeySequence(Qt::Key_F1), this, [this] { showHelp(); });

        ed->onSave = [this](const QString &p) { return save(p); };
        ed->onOpen = [this](const QString &p, bool force) { return open(p, force); };
        ed->onNew = [this](bool force) { newDoc(force); };
        ed->onQuit = [this](bool force) { forceQuit = force; close(); };
        ed->onHelp = [this] { showHelp(); };
        ed->onCharMenu = [this] { charMenu(); };
        ed->onSettings = [this] { settings(); };
        ed->setSettings(SettingsDialog::load());
        connect(ed, &Editor::modifiedChanged, this, [this] { updateTitle(); });
        updateTitle();
        ed->setFocus();
    }

    bool open(const QString &pathIn, bool force) {
        if (!force && ed->isModified()) {
            ed->message("Ungespeicherte Änderungen – erst :w, oder :e! verwirft sie", true);
            return false;
        }
        QString p = pathIn;
        if (p.isEmpty()) {
            p = QFileDialog::getOpenFileName(this, "Öffnen", QFileInfo(path).absolutePath());
            if (p.isEmpty()) return false;
        }
        p = expand(p);
        QFile f(p);
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            if (!QFileInfo::exists(p)) {
                ed->setText({});
                setPath(p);
                ed->message("Neue Datei: " + p);
                return true;
            }
            ed->message("Kann " + p + " nicht öffnen", true);
            return false;
        }
        ed->setText(QString::fromUtf8(f.readAll()));
        setPath(p);
        ed->message(QString("„%1“ geöffnet, %2 Zeilen").arg(QFileInfo(p).fileName()).arg(ed->lineList().size()));
        return true;
    }

protected:
    void closeEvent(QCloseEvent *e) override {
        if (forceQuit || !ed->isModified()) { e->accept(); return; }
        auto r = QMessageBox::question(this, "Ungespeichert", "Änderungen speichern?",
                                       QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
        if (r == QMessageBox::Save ? save({}) : r == QMessageBox::Discard) e->accept();
        else e->ignore();
    }

private:
    Editor *ed;
    QString path;
    bool forceQuit = false;

    static QString expand(QString p) {
        if (p.startsWith("~/")) p = QDir::homePath() + p.mid(1);
        return p;
    }

    void setPath(const QString &p) {
        path = p;
        ed->setFileName(p.isEmpty() ? QString() : QFileInfo(p).fileName());
        updateTitle();
    }

    void updateTitle() {
        QString name = path.isEmpty() ? "Unbenannt" : QFileInfo(path).fileName();
        setWindowTitle((ed->isModified() ? "• " : "") + name + " – notepad");
    }

    void newDoc(bool force) {
        if (!force && ed->isModified()) {
            ed->message("Ungespeicherte Änderungen – erst :w, oder :neu! verwirft sie", true);
            return;
        }
        ed->setText({});
        setPath({});
    }

    bool save(const QString &target) {
        QString p = target.isEmpty() ? path : expand(target);
        if (p.isEmpty()) {
            p = QFileDialog::getSaveFileName(this, "Speichern unter", "notiz.txt");
            if (p.isEmpty()) return false;
        }
        QFile f(p);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
            ed->message("Kann " + p + " nicht speichern", true);
            return false;
        }
        f.write((ed->text() + "\n").toUtf8());
        f.close();
        setPath(p);
        ed->setModified(false);
        ed->message(QString("„%1“ gespeichert, %2 Zeilen").arg(QFileInfo(p).fileName()).arg(ed->lineList().size()));
        updateTitle();
        return true;
    }

    void saveAs() {
        QString p = QFileDialog::getSaveFileName(this, "Speichern unter", path.isEmpty() ? "notiz.txt" : path);
        if (!p.isEmpty()) save(p);
    }

    void charMenu() {
        CharMenu m(this);
        if (m.exec() == QDialog::Accepted && m.chosen())
            ed->insertSnippet(m.chosen()->insert, m.chosen()->cursorBack);
        ed->setFocus();
    }

    void settings() {
        SettingsDialog d(this, ed);
        d.exec();
        ed->setFocus();
    }

    void showHelp() {
        HelpDialog h(this);
        h.exec();
        ed->setFocus();
    }
};

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setApplicationName("notepad");
    app.setOrganizationName("notepad");
    app.setDesktopFileName("notepad");
    MainWindow w;
    if (argc > 1) w.open(QString::fromLocal8Bit(argv[1]), true);
    w.show();
    return app.exec();
}
