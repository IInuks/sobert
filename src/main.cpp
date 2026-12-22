#include "mathengine.h"
#include <algorithm>
#include <cmath>
#include "charmenu.h"
#include "editor.h"
#include "startscreen.h"
#include "ui.h"

#include <QActionGroup>
#include <QApplication>
#include <QCloseEvent>
#include <QLabel>
#include <QSettings>
#include <QDialog>
#include <QDir>
#include <QScrollBar>
#include <QFile>
#include <QFileDialog>
#include <QInputDialog>
#include <QLibraryInfo>
#include <QLineEdit>
#include <QFileInfo>
#include <QKeyEvent>
#include <QMainWindow>
#include <QMenuBar>
#include <QMessageBox>
#include <QScreen>
#include <QScrollArea>
#include <QStackedWidget>
#include <QTabWidget>
#include <QTextBrowser>
#include <QTranslator>
#include <QVBoxLayout>

// ---------- Hilfe ----------

static QString table(const QString &title, const std::vector<std::pair<QString, QString>> &rows) {
    QString h = "<h3>" + title + "</h3><table cellspacing=0 cellpadding=4 width='100%'>";
    for (auto &[k, d] : rows)
        h += "<tr><td width='34%'><code>" + k.toHtmlEscaped() +
             "</code></td><td>" + d.toHtmlEscaped() + "</td></tr>";
    return h + "</table>";
}

static QString keysHtml() {
    QString h;
    h += table("Überall", {
        {"F1", "Diese Hilfe"},
        {"Strg+K", "Sonderzeichen-Menü (auch per Maus: Menü „Zeichen“)"},
        {"Strg+B", "Bruch einsetzen – Cursor steht im Zähler"},
        {"Maus ziehen / Umschalt+Pfeile", "markieren (Doppelklick: ein Wort/eine Zahl); Tippen ersetzt die Auswahl"},
        {"Strg+A / Strg+C / Strg+X / Strg+V", "alles markieren / kopieren / ausschneiden / einfügen (Systemzwischenablage)"},
        {"Strg+,", "Einstellungen"},
        {"F2", "Mathe-Ansicht ↔ Rohtext"},
        {"Alt+↑  Alt+↓", "doppelt unterstrichenes Ergebnis einer anderen Zeile einfügen (Tab bestätigt)"},
        {"Strg+↑  Strg+↓", "Ergebnis oder Wert (a=4) einer anderen Zeile einfügen (Tab bestätigt)"},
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
        {"Tab nach @2 / a", "@2, @-1 oder eine definierte Variable durch ihren Wert ersetzen (grau: → 12)"},
        {"^", "öffnet eine Hochzahl: 2^3 Leertaste +4 → 2³+4"},
        {"Leertaste", "in Bruch oder Hochzahl: dahinter springen (sonst Leerzeichen)"},
        {"Alt+↑  Alt+↓", "Ergebnis einer anderen Zeile grau vorschlagen (↑ = darüber), nochmal drücken = nächstes, Tab fügt ein, Esc bricht ab"},
        {"↑  ↓", "im Bruch: zwischen Zähler und Nenner wechseln (sonst Zeile hoch/runter)"},
        {"Strg+↑  Strg+↓", "Ergebnis oder Wert einer anderen Zeile grau vorschlagen (auch a=4 → 4), Tab fügt ein · am Ende einer falschen Gleichung: andere richtige Varianten (3+1=4, 4=4 …)"},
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
        {":start", "zurück zur Startseite (zuletzt bearbeitete Dateien, Ordner)"},
        {":ordner  :ordner ~/mathe", "Arbeitsordner wählen (Dialog / Pfad) – neue Dateien und :w name / :e name landen dort"},
        {":ordner -", "Arbeitsordner wieder abwählen"},
        {":12", "zu Zeile 12 springen"},
        {":@3  :@-1", "Ergebnis von Zeile 3 / der Zeile darüber als Zahl einfügen"},
        {":vars", "alle definierten Variablen zeigen"},
        {":stellen 6", "Nachkommastellen für gerundete Ergebnisse (0–12)"},
        {":zeichen", "Sonderzeichen-Menü"},
        {":roh", "Mathe-Ansicht ↔ Rohtext (wie F2)"},
        {":bruch", "Bruch einsetzen (wie Strg+B)"},
        {":thema  :thema weiß", "nächstes Farbthema / bestimmtes Thema (Dunkel, Weiß, Karopapier, Tafel, Nord, Sepia, Synthwave, Weltraum, Matrix, 8-Bit, Badeente, Katze)"},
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
<p>Eine Zeile, die mit <code>//</code> beginnt, ist ein Kommentar (z.B. <code>// Aufgabe 2</code>): darin wird
nichts gerechnet, und sie teilt die Datei in Abschnitte (wird als Linie gezeigt). Darunter sind alle
Variablen von oben vergessen, <code>a</code> kann neu definiert werden.</p>
<p>Mit <code>#</code> geht ein Kommentar bis zum Zeilenende, wie in Python: <code>b=0.8909 # 89 % ist viel</code>.
Davor wird normal gerechnet, dahinter nichts (wird schräg und gedämpft gezeigt). Die Variablen bleiben erhalten.</p>
<p>Globale Variablen: <code>&amp;g=9.81</code> oder <code>g&amp;=9.81</code> – das <code>&amp;</code> gehört nicht zum Namen
(danach einfach <code>g</code> schreiben). Eine globale Variable wird von <code>//</code> nicht vergessen.</p>
<p>Namen dürfen auch länger sein: <code>xl=1+1</code> definiert <code>xl</code> (= 2), genauso <code>rp1=7</code>.
Ein definierter Name gilt vor einzelnen Buchstaben: <code>xl</code> ist dann 2, nicht <code>x·l</code>.
Ist <code>xl</code> nicht definiert, bleibt es <code>x·l</code> wie bisher.
Mit Doppelpunkt davor sind es immer einzelne Variablen: <code>:xl</code> = <code>x·l</code>.
Direkt hinter einer Zahl oder Variable heißt <code>:</code> weiterhin „geteilt“ (<code>10:xl</code> = 10 durch xl) –
für 10·x·l schreibe <code>10*:xl</code>.</p>

<h3>Ergebnis einer anderen Zeile: @</h3>
<p><code>@3</code> ist das Ergebnis von Zeile 3, <code>@-1</code> das der Zeile darüber,
<code>@-2</code> zwei darüber (passt zu den relativen Zeilennummern links), <code>@</code> allein = Zeile darüber.<br>
Als Befehl: <code>:@3</code> im Normalmodus fügt das Ergebnis von Zeile 3 als Zahl hinter dem Cursor ein.<br>
Beispiel: Zeile 1 <code>3·4=12</code>, dann <code>@1+1=</code> → <code>13</code>.
Direkt nach <code>@1</code> steht grau <code>→ 12 (Tab)</code>: <b>Tab</b> ersetzt <code>@1</code> durch die Zahl.
Das geht genauso mit Variablen: nach <code>a</code> (mit <code>a=10</code> darüber) macht Tab daraus <code>10</code>, nach <code>2a</code> wird es <code>2·10</code>. Geht auch in Definitionen: <code>a=@2</code>.<br>
Direkt hinter einer geschlossenen Klammer steht grau ihr Ergebnis: <code>1+1(2+2)</code> + Tab wird <code>1+1·4</code>, <code>sin(30)</code> wird <code>0.5</code>. In Hochzahlen und Brüchen bleiben die Klammern stehen.<br>
Das Ergebnis einer Zeile ist die letzte Seite, die sich ausrechnen lässt. Nicht exakte Werte wie √2
werden ungerundet weitergegeben.</p>

<h3>Umformen mit |</h3>
<p><code>a+b=7 | -b</code> und <b>Enter</b> → die nächste Zeile schlägt <code>a=7-b</code> vor, <b>Tab</b> übernimmt.<br>
Die Umformung kann auch allein in der Zeile unter der Gleichung stehen: <code>| ·2</code></p>
<p>Erlaubt: <code>| +x</code> <code>| -3</code> <code>| ·2</code> <code>| :4</code> <code>| /(a+b)</code>
<code>| ^2</code> <code>| ²</code> <code>| √</code> <code>| ∛</code> <code>| √[n]</code>
(auch <code>| √()</code> aus dem Zeichenmenü oder <code>| sqrt</code>)</p>
<p>Ungleichungen gehen genauso: <code>400·0.5^n&lt;10 | :400</code> → <code>0.5^(n)&lt;0.025</code>. Mal oder durch eine
negative Zahl dreht das Zeichen um (auch <code>| :ln(0.5)</code>, weil ln(0.5) negativ ist). <code>&lt;=</code> und
<code>&gt;=</code> werden zu ≤ und ≥.</p>
<p>Unbekannte in der Hochzahl: <code>5000·1.03^n=8000 | :5000</code> → <code>1.03^(n)=1.6</code>, dann
<code>| log</code> (oder <code>| ln</code>) → <code>n·log(1.03)=log(1.6)</code>, dann <code>| :log(1.03)</code>.</p>
<p>Quadrieren: <code>√(x+7)=x+1 | ^2</code> → <code>x+7=x^2+2x+1</code>. Logarithmieren löst mit den
Log-Regeln auf: <code>3·2^x=24 | log</code> → <code>log(3)+x·log(2)=log(24)</code>, <code>log(100)</code> wird <code>2</code>.
Beides ist keine Äquivalenzumformung: am Ende die Probe machen.</p>
<p>Logarithmus rückgängig: <code>lg(a)=0.0207 | 10^</code> → <code>a=10^(0.0207)</code>,
<code>3lg(a)=0.06 | 10^</code> → <code>a^(3)=10^(0.06)</code>; bei ln: <code>| e^</code> (oder <code>| exp</code>).</p>

<h3>Zusammenfassen mit = Enter</h3>
<p>Gleichung: <code>1+4+6=11 =</code> und <b>Enter</b> → nächste Zeile schlägt <code>11=11</code> vor.
Mit Variablen genauso: <code>2a+3a+b=7 =</code> → <code>5a+b=7</code>.</p>
<p>Rechnung ohne Gleichung: <code>3·4+2a+a =</code> und <b>Enter</b> → die nächste Zeile beginnt mit
<code>= </code> und schlägt <code>12+3a</code> vor. Ist nichts zusammenzufassen, aber die Variablen sind
definiert, wird der Wert vorgeschlagen. <b>Tab</b> übernimmt immer.</p>
<p>Ohne Enter: schon nach dem <code>=</code> steht der Vorschlag grau in derselben Zeile
(<code>1+1=2 =</code> → <code>2=2</code>, <code>3·4+2a+a =</code> → <code>12+3a</code>). <b>Tab</b> übernimmt ihn.</p>

<h3>Falsche Gleichungen</h3>
<p>Stimmt eine Zeile nicht (<code>1=2</code>, oder <code>2a=11</code> mit <code>a=5</code>), steht links am Rand ein
roter Punkt mit „!“. Steht der Cursor in der Zeile, erklärt die Statuszeile, was nicht passt.
Geprüft werden nur Seiten, die sich ausrechnen lassen. Gerundete Zahlen wie <code>√2=1.4142</code> zählen als richtig.
Wie viele Nachkommastellen Ergebnisse haben, stellst du in den Einstellungen (Strg+,) ein oder mit <code>:stellen 6</code>.
In der Zeile, die du gerade tippst, wird erst geprüft, wenn du sie verlässt.</p>
<p>Steht der Cursor am Ende einer falschen Gleichung, steht grau daneben, wie sie richtig wäre. Zuerst mit
der Rechnung, die schon dasteht (<code>2^3=16</code> → <code>2^4=16</code>), ohne Rechnung mit einem Schritt dazu
(<code>3=4</code> → <code>3+1=4</code>). <b>Strg+↑↓</b> zeigt andere Möglichkeiten (<code>4=4</code>,
<code>2=1</code> → <code>2^0=1</code> …), <b>Tab</b> ersetzt die Zeile. Ausschalten in den Einstellungen.</p>

<h3>Brüche</h3>
<p><b>Strg+B</b> setzt einen leeren Bruch ein. Du schreibst den Zähler, mit <b>↓</b> geht es in den Nenner,
mit <b>↑</b> zurück, <b>Tab</b> springt hinter den Bruch.</p>
<p>Tippst du <code>3/</code>, erscheint „Tab ⇒ Bruch“: Tab macht daraus einen echten Bruch mit 3 oben.
Ohne Tab bleibt <code>/</code> ein normaler Schrägstrich. Abschalten geht in den Einstellungen (Strg+,).</p>
<p>In der Datei steht ein Bruch als <code>(3)/(4)</code>. <b>Leertaste</b> springt wie Tab hinter den Bruch.</p>

<h3>Hochzahlen</h3>
<p>Tippst du <code>^</code>, öffnet sich eine Hochzahl (gestricheltes Kästchen oben). Alles, was du jetzt
schreibst, steht hoch. <b>Leertaste</b> (oder Tab) geht wieder heraus:<br>
<code>2^3</code> Leertaste <code>+4</code> → 2³+4 &nbsp;·&nbsp; <code>2^3</code> Leertaste <code>b</code> → 2³b
&nbsp;·&nbsp; <code>2^3+4</code> → 2<sup>3+4</sup><br>
Ein <code>=</code> springt automatisch aus der Hochzahl. In der Datei steht <code>2^(3)</code>.
Backspace in einer leeren Hochzahl löscht sie ganz. Abschalten geht in den Einstellungen.</p>

<h3>Ergebnis doppelt unterstreichen: ..</h3>
<p>Schreib <code>..</code> direkt hinter ein Ergebnis: <code>3·4=12..</code> → die <u>12</u> wird doppelt
unterstrichen, die Punkte verschwinden. Das ist alles nach dem letzten <code>=</code>, z.B. auch <code>x=3..</code>.<br>
<b>Alt+↑</b> zeigt das nächste unterstrichene Ergebnis darüber grau an der Cursor-Stelle (seine Zeile wird
markiert). Nochmal Alt+↑ / Alt+↓ nimmt ein anderes, <b>Tab</b> fügt es ein, <b>Esc</b> bricht ab.
Im Normalmodus wird hinter dem Cursor eingefügt. In den Einstellungen kannst du umstellen, dass
<i>alle</i> Ergebnisse angeboten werden.<br>
<b>Strg+↑ / Strg+↓</b> geht genauso, bietet aber jede Zeile mit einem Wert an: Ergebnisse und
Variablen (<code>a=4</code> → 4).</p>

<h3>Live nachrechnen</h3>
<p>Änderst du einen Wert, rechnen sich die Zeilen <i>darunter</i> neu: <code>a=2</code>, darunter
<code>1+a=3</code> – aus <code>a=4</code> wird darunter <code>1+a=5</code>. Genauso bei Umformungen:
aus <code>a+b=c|+3</code> wird <code>|+4</code>, dann wird die Zeile darunter <code>a+b+4=c+4</code>.
Nur Zeilen, die vorher richtig ausgerechnet waren, ändern sich; ein falsches Ergebnis bleibt stehen.
Zeilen darüber ändern sich nie, und eine neue Definition (<code>a=7</code> weiter unten) gilt erst ab dort.
Abschalten geht in den Einstellungen.</p>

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
    HelpDialog(QWidget *parent, const Theme &t) : QDialog(parent) {
        setWindowTitle("Hilfe");
        resize(720, 640);
        setStyleSheet(t.dialogSheet());
        auto *lay = new QVBoxLayout(this);
        tabs = new QTabWidget(this);
        QString codeColor = t.light ? t.accent.name() : t.gutterCur.name(), head = t.link().name();
        auto add = [this, codeColor, head](const QString &title, const QString &html) {
            auto *b = new QTextBrowser(tabs);
            b->document()->setDefaultStyleSheet("code{font-family:monospace;color:" + codeColor + ";} h3{color:" + head + ";}");
            b->setHtml(html);
            b->installEventFilter(this);
            tabs->addTab(b, title);
        };
        add("Tastenkürzel", keysHtml());
        add("Mathe", mathHtml());
        add("Befehle", commandsHtml());
        lay->addWidget(tabs, 1);
        lay->addSpacing(4);
        lay->addWidget(new ui::KeyHints({{"Tab", "nächster Reiter"}, {"h l", "Reiter"}, {"j k", "scrollen"}, {"Esc", "schließen"}}, t, this));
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
        auto *outer = new QVBoxLayout(this);
        outer->setContentsMargins(14, 12, 8, 12);
        scroll = new QScrollArea(this);
        scroll->setWidgetResizable(true);
        scroll->setFocusPolicy(Qt::NoFocus);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        page = new QWidget;
        page->setObjectName("page");
        lay = new QVBoxLayout(page);
        lay->setContentsMargins(0, 0, 8, 0);
        lay->setSpacing(1);
        using S = Editor::Settings;

        section("Aussehen");
        auto *picker = new ui::ThemePicker(&thm, page);
        picker->onPick = [this](int k) { change([k](S &s) { s.theme = themes()[k].name; }); };
        addRow(picker);
        add("Relative Zeilennummern", "praktisch für 5j, 3dd …", &S::relNumbers);
        add("Cursor-Zeile auch als Mathe zeigen", "aus = in der Zeile steht Rohtext", &S::liveCursor);

        section("Schreiben");
        add("Im Einfügemodus starten", "geöffnete Datei: neue Zeile am Ende", &S::startInsert);
        add("Klammern automatisch schließen", "( → ()", &S::autoClose);
        add("Bruch vorschlagen beim Tippen von /", "3/ und Tab macht den Bruch", &S::autoFrac);
        add("Jedes a/b sofort als Bruch zeigen", "ohne Tab", &S::allSlashFrac);
        add("^ öffnet eine Hochzahl", "2^3 Leertaste +4 → 2³+4", &S::expMode);
        add("Leertaste springt aus Bruch und Hochzahl heraus", {}, &S::spaceExit);

        section("Vorschläge");
        add("Rechenergebnisse vorschlagen", "1+1= → 2", &S::suggestions);
        add("= Enter fasst zusammen", "1+4+6=11 → 11=11", &S::simplify);
        add("Falsche Gleichung: richtige Variante vorschlagen", "3=4 → 3+1=4, Strg+↑↓ blättert", &S::fixSuggest);
        add("+- schlägt ± vor", "Tab übernimmt", &S::pmOffer);
        add("± rechnet zwei Zeilen aus", "= Enter schlägt eine mit + und eine mit − vor", &S::pmSplit);
        add("Alt+↑↓ nur für doppelt unterstrichene Ergebnisse", "aus = alle Ergebnisse", &S::jumpMarked);

        section("Rechnen");
        add("Winkel in Grad", "sin(30) = 0.5, aus = Bogenmaß", &S::degrees);
        add("Ergebnisse live nachrechnen", "a=2 → a=4: 1+a=3 darunter wird 1+a=5, Umformungen auch", &S::liveUpdate);
        auto *dec = new ui::StepRow("Nachkommastellen", &thm, page);
        dec->value = [this] { return QString::number(this->ed->settings().decimals); };
        dec->detail = [] { return "√2 = " + math::formatApprox(std::sqrt(2.0), {}); };
        dec->onStep = [this](int dir) { change([dir](S &s) { s.decimals = std::clamp(s.decimals + dir, 0, 12); }); };
        addRow(dec);
        lay->addStretch();

        scroll->setWidget(page);
        outer->addWidget(scroll, 1);
        hints = new ui::KeyHints({{"j k", "wählen"}, {"Leertaste", "umschalten"}, {"← →", "Thema / Wert ändern"},
                                  {"Esc", "schließen"}}, *thm, this);
        outer->addSpacing(4);
        outer->addWidget(hints);
        applyTheme();
        int maxH = screen() ? screen()->availableGeometry().height() - 80 : 720;
        resize(640, std::min(720, maxH));
        rows.front()->setFocus();
    }

protected:
    void keyPressEvent(QKeyEvent *e) override {
        switch (e->key()) {
        case Qt::Key_Return: case Qt::Key_Enter: case Qt::Key_Q: accept(); return;
        default: QDialog::keyPressEvent(e);
        }
    }
    // vor der Rollfläche, die sonst ↑ ↓ selbst nimmt
    bool eventFilter(QObject *o, QEvent *e) override {
        if (e->type() == QEvent::KeyPress) {
            int n = int(rows.size()), i = int(std::find(rows.begin(), rows.end(), o) - rows.begin());
            switch (static_cast<QKeyEvent *>(e)->key()) {
            case Qt::Key_J: case Qt::Key_Down: go((i + 1) % n); return true;
            case Qt::Key_K: case Qt::Key_Up: go((i + n - 1) % n); return true;
            default: break;
            }
        } else if (e->type() == QEvent::FocusIn) {
            scroll->ensureWidgetVisible(static_cast<QWidget *>(o), 0, 40);
        }
        return QDialog::eventFilter(o, e);
    }

private:
    Editor *ed;
    const Theme *thm = &themes().front();
    QScrollArea *scroll;
    QWidget *page;
    QVBoxLayout *lay;
    ui::KeyHints *hints = nullptr;
    std::vector<QWidget *> rows;

    void go(int i) { rows[i]->setFocus(Qt::TabFocusReason); }

    void applyTheme() {
        thm = &themeByName(ed->settings().theme);
        setStyleSheet(thm->dialogSheet() + "QLabel#section{color:" + thm->link().name() + ";font-weight:bold;}");
        hints->setTheme(*thm);
        for (auto *r : rows) r->update();
    }

    void change(const std::function<void(Editor::Settings &)> &f) {
        Editor::Settings s = ed->settings();
        f(s);
        ed->setSettings(s);
        emit ed->settingsChanged();
        applyTheme();
    }

    void section(const QString &text) {
        auto *l = new QLabel(text, page);
        l->setObjectName("section");
        l->setContentsMargins(12, rows.empty() ? 2 : 16, 0, 4);
        lay->addWidget(l);
    }

    void addRow(QWidget *w) {
        w->installEventFilter(this);
        lay->addWidget(w);
        rows.push_back(w);
    }

    void add(const QString &title, const QString &detail, bool Editor::Settings::*field) {
        auto *b = new ui::SwitchRow(title, detail, &thm, page);
        b->setChecked(ed->settings().*field);
        connect(b, &QCheckBox::toggled, this, [this, field](bool on) { change([=](Editor::Settings &s) { s.*field = on; }); });
        addRow(b);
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
        q.setValue("expMode", s.expMode);
        q.setValue("spaceExit", s.spaceExit);
        q.setValue("jumpMarked", s.jumpMarked);
        q.setValue("fixSuggest", s.fixSuggest);
        q.setValue("pmOffer", s.pmOffer);
        q.setValue("pmSplit", s.pmSplit);
        q.setValue("liveUpdate", s.liveUpdate);
        q.setValue("startInsert", s.startInsert);
        q.setValue("theme", s.theme);
        q.setValue("decimals", s.decimals);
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
        s.expMode = q.value("expMode", s.expMode).toBool();
        s.spaceExit = q.value("spaceExit", s.spaceExit).toBool();
        s.jumpMarked = q.value("jumpMarked", s.jumpMarked).toBool();
        s.fixSuggest = q.value("fixSuggest", s.fixSuggest).toBool();
        s.pmOffer = q.value("pmOffer", s.pmOffer).toBool();
        s.pmSplit = q.value("pmSplit", s.pmSplit).toBool();
        s.liveUpdate = q.value("liveUpdate", s.liveUpdate).toBool();
        s.startInsert = q.value("startInsert", s.startInsert).toBool();
        s.theme = themeByName(q.value("theme", s.theme).toString()).name;
        s.decimals = std::clamp(q.value("decimals", s.decimals).toInt(), 0, 12);
        return s;
    }
};

// ---------- Hauptfenster ----------

class MainWindow : public QMainWindow {
public:
    MainWindow() {
        stack = new QStackedWidget(this);
        ed = new Editor(stack);
        start = new StartScreen(stack);
        stack->addWidget(start);
        stack->addWidget(ed);
        setCentralWidget(stack);
        resize(980, 680);
        start->onOpen = [this](const QString &p) { if (maybeSave()) open(p, true); };
        start->onNew = [this] { if (maybeSave()) newDoc(true); };
        start->onOpenDialog = [this] { if (maybeSave()) open({}, true); };
        start->onQuit = [this] { close(); };
        start->onChooseDir = [this] { chooseWorkspace({}); };

        auto *file = menuBar()->addMenu("&Datei");
        file->addAction("&Neu   (:neu)", QKeySequence::New, this, [this] { newDoc(false); });
        file->addAction("Ö&ffnen…   (:e)", QKeySequence::Open, this, [this] { open({}, false); });
        file->addAction("&Arbeitsordner wählen…   (:ordner)", QKeySequence("Ctrl+Shift+O"), this,
                        [this] { chooseWorkspace({}); });
        file->addAction("S&tartseite   (:start)", QKeySequence("Ctrl+Shift+H"), this, [this] { showStart(); });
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
        view->addAction("Größer", this, [this] { ed->zoom(1); })->setShortcuts({QKeySequence("Ctrl++"), QKeySequence("Ctrl+=")});
        view->addAction("Kleiner", QKeySequence("Ctrl+-"), this, [this] { ed->zoom(-1); });
        view->addSeparator();
        auto *themeMenu = view->addMenu("Farbthema");
        themeGroup = new QActionGroup(this);
        for (auto &t : themes()) {
            QString name = t.name;
            auto *act = themeMenu->addAction(name, this, [this, name] {
                Editor::Settings s = ed->settings();
                s.theme = name;
                ed->setSettings(s);
                emit ed->settingsChanged();
            });
            act->setCheckable(true);
            themeGroup->addAction(act);
        }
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
        ed->onStart = [this] { showStart(); };
        ed->onWorkspace = [this](const QString &d) { chooseWorkspace(d); };
        ed->setSettings(SettingsDialog::load());
        applyTheme();
        connect(ed, &Editor::settingsChanged, this, [this] {
            SettingsDialog::save(ed->settings());
            applyTheme();
        });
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
            p = QFileDialog::getOpenFileName(this, "Öffnen", path.isEmpty() ? baseDir() : QFileInfo(path).absolutePath());
            if (p.isEmpty()) return false;
        }
        p = expand(p);
        QFile f(p);
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            if (!QFileInfo::exists(p)) {
                ed->setText({});
                setPath(p);
                showEditor();
                ed->startEditing(false);
                ed->message("Neue Datei: " + p);
                return true;
            }
            ed->message("Kann " + p + " nicht öffnen", true);
            return false;
        }
        ed->setText(QString::fromUtf8(f.readAll()));
        setPath(p);
        StartScreen::addRecent(p);
        showEditor();
        ed->startEditing(true);
        ed->message(QString("„%1“ geöffnet, %2 Zeilen").arg(QFileInfo(p).fileName()).arg(ed->lineList().size()));
        return true;
    }

protected:
    void closeEvent(QCloseEvent *e) override {
        if (forceQuit || maybeSave()) e->accept();
        else e->ignore();
    }

public:
    void showStart() {
        start->setTheme(themeByName(ed->settings().theme));
        start->refresh();
        stack->setCurrentWidget(start);
        start->focusFirst();
        setWindowTitle("sobert");
    }

private:
    QStackedWidget *stack;
    StartScreen *start;
    Editor *ed;
    QString path;
    QActionGroup *themeGroup;

    void showEditor() {
        stack->setCurrentWidget(ed);
        ed->setFocus();
        updateTitle();
    }

    // ungespeicherte Änderungen? -> fragen. false = abbrechen
    bool maybeSave() {
        if (!ed->isModified()) return true;
        auto r = QMessageBox::question(this, "Ungespeichert", "Änderungen speichern?",
                                       QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
        if (r == QMessageBox::Save) return save({});
        return r == QMessageBox::Discard;
    }
    bool forceQuit = false;

    void applyTheme() {
        const Theme &t = themeByName(ed->settings().theme);
        setStyleSheet(t.menuSheet());
        start->setTheme(t);
        for (auto *a : themeGroup->actions()) a->setChecked(a->text() == t.name);
    }

    // Arbeitsordner, sonst Home
    static QString baseDir() {
        QString ws = StartScreen::workspace();
        return ws.isEmpty() ? QDir::homePath() : ws;
    }

    // ~ auflösen; relative Namen liegen im Arbeitsordner
    static QString expand(QString p) {
        if (p == "~") return QDir::homePath();
        if (p.startsWith("~/")) p = QDir::homePath() + p.mid(1);
        QString ws = StartScreen::workspace();
        if (!ws.isEmpty() && QDir::isRelativePath(p)) p = QDir(ws).filePath(p);
        return p;
    }

    // freier Name im Arbeitsordner: notiz.txt, notiz-2.txt, …
    static QString freeName(const QString &dir) {
        QDir d(dir);
        if (!d.exists("notiz.txt")) return "notiz.txt";
        for (int i = 2;; ++i)
            if (!d.exists(QString("notiz-%1.txt").arg(i))) return QString("notiz-%1.txt").arg(i);
    }

    // neue Datei ohne Namen: im Arbeitsordner nur nach dem Namen fragen
    QString askNewName() {
        QString ws = StartScreen::workspace();
        if (ws.isEmpty()) return QFileDialog::getSaveFileName(this, "Speichern unter", QDir(baseDir()).filePath("notiz.txt"));
        for (;;) {
            bool ok = false;
            QString n = QInputDialog::getText(this, "Neue Datei", "Name im Arbeitsordner " + ws + ":",
                                              QLineEdit::Normal, freeName(ws), &ok).trimmed();
            if (!ok || n.isEmpty()) return {};
            if (QFileInfo(n).suffix().isEmpty()) n += ".txt";
            QString p = expand(n);
            if (!QFileInfo::exists(p)) {
                QDir().mkpath(QFileInfo(p).absolutePath());
                return p;
            }
            if (QMessageBox::question(this, "Gibt es schon", QFileInfo(p).fileName() + " gibt es schon. Überschreiben?") ==
                QMessageBox::Yes)
                return p;
        }
    }

    void chooseWorkspace(const QString &arg) {
        QString d;
        if (arg == "-") {
            StartScreen::setWorkspace({});
            ed->message("Kein Arbeitsordner mehr");
            updateTitle();
            if (stack->currentWidget() == start) showStart();
            return;
        }
        if (arg.isEmpty()) {
            d = QFileDialog::getExistingDirectory(this, "Arbeitsordner wählen", baseDir());
            if (d.isEmpty()) { ed->setFocus(); return; }
        } else {
            d = arg.startsWith("~") ? QDir::homePath() + arg.mid(1) : arg;
            if (QDir::isRelativePath(d)) d = QDir(baseDir()).filePath(d);
            if (!QFileInfo(d).isDir()) {
                ed->message("Ordner " + d + " gibt es nicht", true);
                return;
            }
        }
        StartScreen::setWorkspace(d);
        ed->message("Arbeitsordner: " + QDir(d).absolutePath() + " – neue Dateien landen hier");
        updateTitle();
        if (stack->currentWidget() == start) showStart();
        else ed->setFocus();
    }

    void setPath(const QString &p) {
        path = p;
        ed->setFileName(p.isEmpty() ? QString() : QFileInfo(p).fileName());
        updateTitle();
    }

    void updateTitle() {
        QString name = path.isEmpty() ? "Unbenannt" : QFileInfo(path).fileName();
        QString ws = StartScreen::workspace();
        QString folder = ws.isEmpty() ? QString() : " – " + QFileInfo(ws).fileName();
        setWindowTitle((ed->isModified() ? "• " : "") + name + folder + " – sobert");
    }

    void newDoc(bool force) {
        if (!force && ed->isModified()) {
            ed->message("Ungespeicherte Änderungen – erst :w, oder :neu! verwirft sie", true);
            return;
        }
        ed->setText({});
        setPath({});
        showEditor();
        ed->startEditing(false);
    }

    bool save(const QString &target) {
        QString p = target.isEmpty() ? path : expand(target);
        if (p.isEmpty()) {
            p = askNewName();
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
        StartScreen::addRecent(p);
        ed->setModified(false);
        ed->message(QString("„%1“ gespeichert, %2 Zeilen").arg(QFileInfo(p).fileName()).arg(ed->lineList().size()));
        updateTitle();
        return true;
    }

    void saveAs() {
        QString p = QFileDialog::getSaveFileName(this, "Speichern unter",
                                                 path.isEmpty() ? QDir(baseDir()).filePath(freeName(baseDir())) : path);
        if (!p.isEmpty()) save(p);
    }

    void charMenu() {
        CharMenu m(this, themeByName(ed->settings().theme));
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
        HelpDialog h(this, themeByName(ed->settings().theme));
        h.exec();
        ed->setFocus();
    }
};

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setApplicationName("sobert");
    app.setOrganizationName("sobert");
    app.setDesktopFileName("sobert");
    // Qt-eigene Texte auf Deutsch: Strg statt Ctrl, Speichern/Verwerfen/Abbrechen
    QTranslator de;
    if (de.load("qtbase_de", QLibraryInfo::path(QLibraryInfo::TranslationsPath))) app.installTranslator(&de);
    {
        // Einstellungen vom alten Namen "notepad" übernehmen
        QSettings now, old("notepad", "notepad");
        if (now.allKeys().isEmpty())
            for (const QString &k : old.allKeys()) now.setValue(k, old.value(k));
    }
    MainWindow w;
    if (argc > 1) w.open(QString::fromLocal8Bit(argv[1]), true);
    else w.showStart();
    w.show();
    return app.exec();
}
