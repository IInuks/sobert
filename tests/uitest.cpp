// Tastatur-Test des Vim-Editors (offscreen) + Screenshot
#include "../src/editor.h"
#include "../src/mathlayout.h"
#include <QApplication>
#include <QClipboard>
#include <QTest>
#include <QKeyEvent>
#include <cstdio>
static int fails = 0;
static void check(Editor &e, const char *what, const QString &want) {
    QString got = e.text();
    bool ok = got == want; if (!ok) ++fails;
    printf("%s %s\n   %s\n", ok ? "ok  " : "FAIL", what, QString(got).replace('\n', " ⏎ ").toUtf8().constData());
    if (!ok) printf("   erwartet: %s\n", QString(want).replace('\n', " ⏎ ").toUtf8().constData());
}
static void keys(Editor &e, const QString &s) {
    for (QChar c : s) {
        if (c.unicode() < 128) { QTest::keyClick(&e, char(c.unicode())); continue; }
        QKeyEvent ev(QEvent::KeyPress, Qt::Key_unknown, Qt::NoModifier, QString(c));
        QApplication::sendEvent(&e, &ev);
    }
}
static void key(Editor &e, Qt::Key k, Qt::KeyboardModifiers m = Qt::NoModifier) { QTest::keyClick(&e, k, m); }
static void reset(Editor &e) { e.setText(""); }

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    Editor e; e.resize(800, 600); e.show();

    reset(e); keys(e, "i1+1="); key(e, Qt::Key_Tab);
    check(e, "1+1= Tab", "1+1=2");

    reset(e); keys(e, "ia+b=7 | -b"); key(e, Qt::Key_Return); key(e, Qt::Key_Tab);
    check(e, "Umformung", "a+b=7 | -b\na=7-b");
    key(e, Qt::Key_Return); keys(e, "| *2"); key(e, Qt::Key_Return); keys(e, "2"); key(e, Qt::Key_Tab);
    check(e, "Umformung eigene Zeile + Tippen", "a+b=7 | -b\na=7-b\n| *2\n2a=14-2b");

    reset(e); keys(e, "i7+b=c ="); key(e, Qt::Key_Return);
    check(e, "Abschreiben nur Vorschlag", "7+b=c =\n");
    key(e, Qt::Key_Tab);
    check(e, "Abschreiben Tab", "7+b=c =\n7+b=c");

    reset(e); keys(e, "i1+4+6=11 ="); key(e, Qt::Key_Return); key(e, Qt::Key_Tab);
    check(e, "= Enter fasst Gleichung zusammen", "1+4+6=11 =\n11=11");
    reset(e); keys(e, "i2a+3a+b=7="); key(e, Qt::Key_Return); key(e, Qt::Key_Tab);
    check(e, "= Enter mit Variablen", "2a+3a+b=7=\n5a+b=7");
    reset(e); keys(e, "i3*4+2a+a ="); key(e, Qt::Key_Return);
    check(e, "Rechnung: neue Zeile beginnt mit =", "3*4+2a+a =\n= ");
    key(e, Qt::Key_Tab);
    check(e, "Rechnung zusammengefasst", "3*4+2a+a =\n= 12+3a");
    reset(e); keys(e, "i1+1="); key(e, Qt::Key_Return); key(e, Qt::Key_Tab);
    check(e, "1+1= Enter", "1+1=\n= 2");
    reset(e); keys(e, "i1+1=2 ="); key(e, Qt::Key_Tab);
    check(e, "1+1=2 = Tab ohne Enter", "1+1=2 = 2=2");
    reset(e); keys(e, "i3+-"); key(e, Qt::Key_Tab);
    check(e, "+- Tab -> ±", QString::fromUtf8("3±"));
    reset(e); keys(e, "ix=3+-"); key(e, Qt::Key_Tab); keys(e, "2="); key(e, Qt::Key_Return);
    check(e, "± Enter: nur Vorschlag", QString::fromUtf8("x=3±2=\n"));
    key(e, Qt::Key_Tab);
    check(e, "± Enter Tab: beide Zeilen", QString::fromUtf8("x=3±2=\nx1=3+2=5\nx2=3-2=1"));
    reset(e); e.setText("oben\nunten"); key(e, Qt::Key_Escape); keys(e, "A");
    key(e, Qt::Key_Return); keys(e, "10 "); keys(e, QString::fromUtf8("±")); keys(e, "4 ="); key(e, Qt::Key_Return); key(e, Qt::Key_Tab);
    check(e, "± Rechnung, keine Zeile geloescht", QString::fromUtf8("oben\n10 ±4 =\n= 10 +4 = 14\n= 10 -4 = 6\nunten"));
    { Editor::Settings s = e.settings(); s.pmSplit = false; e.setSettings(s);
      reset(e); keys(e, "ix=3"); keys(e, QString::fromUtf8("±")); keys(e, "2="); key(e, Qt::Key_Return); key(e, Qt::Key_Tab);
      check(e, "± aus: kein Teilen", QString::fromUtf8("x=3±2=\nx=3±2"));
      s.pmSplit = true; e.setSettings(s); }
    reset(e); keys(e, "ia=(4"); keys(e, QString::fromUtf8("±")); keys(e, "2)/2="); key(e, Qt::Key_Return); key(e, Qt::Key_Tab);
    check(e, "± a1/a2", QString::fromUtf8("a=(4±2)/2=\na1=(4+2)/2=3\na2=(4-2)/2=1"));
    reset(e); keys(e, "ilog(2)+x+x="); key(e, Qt::Key_Tab);
    check(e, "log mit Unbekannter = Tab", "log(2)+x+x=log(2)+2x");
    reset(e); e.setText("g=5200*b^(3)="); key(e, Qt::Key_Escape); keys(e, "GA"); key(e, Qt::Key_Tab);
    check(e, "Name-Seite nicht nochmal: g=5200*b^(3)= Tab", "g=5200*b^(3)=5200b^3");
    reset(e); keys(e, "i2+3=b="); key(e, Qt::Key_Tab);
    check(e, "Name-Seite nicht nochmal: 2+3=b= Tab", "2+3=b=5");
    reset(e); e.setText(QString::fromUtf8("∛((15)/(13))=a=1.0489=a\ng=5200*a^(3)=")); key(e, Qt::Key_Escape);
    keys(e, "GA"); key(e, Qt::Key_Tab);
    check(e, "a aus Zeile mit Name in der Mitte", QString::fromUtf8("∛((15)/(13))=a=1.0489=a\ng=5200*a^(3)=6000"));
    reset(e); keys(e, "ilog(2)=0.301="); key(e, Qt::Key_Tab);
    check(e, "log-Kette = Tab", "log(2)=0.301=0.301=0.301");
    reset(e); keys(e, "i1+1=2 ="); key(e, Qt::Key_Tab); keys(e, " ="); key(e, Qt::Key_Tab);
    check(e, "zweites = haengt nichts mehr an", "1+1=2 = 2=2 =    ");
    reset(e); keys(e, "i1.1761-1.1139=3lg(a) ="); key(e, Qt::Key_Tab); keys(e, " ="); key(e, Qt::Key_Tab);
    check(e, "lg-Kette waechst nicht", "1.1761-1.1139=3lg(a) = 0.0622=3lg(a) =    ");
    reset(e); keys(e, "i2a+3a+b=7="); key(e, Qt::Key_Tab);
    check(e, "Gleichung = Tab ohne Enter", "2a+3a+b=7=5a+b=7");
    reset(e); keys(e, "i3*4+2a+a ="); key(e, Qt::Key_Tab);
    check(e, "Rechnung = Tab ohne Enter", "3*4+2a+a = 12+3a");
    reset(e); keys(e, "i7+b=c ="); key(e, Qt::Key_Tab);
    check(e, "nichts zusammenzufassen: kein Vorschlag", "7+b=c =    ");
    reset(e); keys(e, "ia=2"); key(e, Qt::Key_Return); keys(e, "2a"); key(e, Qt::Key_Tab);
    check(e, "2a Tab -> 2*2", "a=2\n2*2");
    reset(e); keys(e, "ia=2"); key(e, Qt::Key_Return); keys(e, "2*a"); key(e, Qt::Key_Tab);
    check(e, "2*a Tab -> 2*2", "a=2\n2*2");
    reset(e); keys(e, "ia=-3"); key(e, Qt::Key_Return); keys(e, "2a"); key(e, Qt::Key_Tab);
    check(e, "2a Tab mit negativem a", "a=-3\n2*(-3)");
    reset(e); keys(e, "i1+1(2+2)"); key(e, Qt::Key_Tab);
    check(e, "Klammer Tab -> 1+1*4", "1+1*4");
    reset(e); keys(e, "i5-(2+3)"); key(e, Qt::Key_Tab);
    check(e, "Klammer Tab hinter Minus", "5-5");
    reset(e); keys(e, "i3*(1-4)"); key(e, Qt::Key_Tab);
    check(e, "Klammer Tab negativ", "3*(-3)");
    reset(e); keys(e, "ia=2"); key(e, Qt::Key_Return); keys(e, "(a+1)"); key(e, Qt::Key_Tab);
    check(e, "Klammer mit Variable", "a=2\n3");
    reset(e); keys(e, "i(x+1)"); key(e, Qt::Key_Tab);
    check(e, "Klammer mit unbekannter Variable: kein Vorschlag", "(x+1)    ");
    reset(e); keys(e, "i2^(1+2)"); key(e, Qt::Key_Tab);
    check(e, "Hochzahl behält Klammern", "2^(3)");
    reset(e); keys(e, "i2+sin(30)"); key(e, Qt::Key_Tab);
    check(e, "Funktion als Ganzes", "2+0.5");
    reset(e); keys(e, "i1+√(9+7)"); key(e, Qt::Key_Tab);
    check(e, "Wurzel als Ganzes", "1+4");
    reset(e); keys(e, "ixl=1+1"); key(e, Qt::Key_Return); keys(e, "xl*3="); key(e, Qt::Key_Tab);
    check(e, "Name xl: xl*3=", "xl=1+1\nxl*3=6");
    reset(e); keys(e, "ixl=1+1"); key(e, Qt::Key_Return); keys(e, "2xl"); key(e, Qt::Key_Tab);
    check(e, "2xl Tab", "xl=1+1\n2*2");
    reset(e); keys(e, "irp1=7"); key(e, Qt::Key_Return); keys(e, "rp1+1="); key(e, Qt::Key_Tab);
    check(e, "Name rp1", "rp1=7\nrp1+1=8");
    reset(e); keys(e, "ix=3"); key(e, Qt::Key_Return); keys(e, "l=5"); key(e, Qt::Key_Return);
    keys(e, "xl=2"); key(e, Qt::Key_Return); keys(e, "xl+:xl="); key(e, Qt::Key_Tab);
    check(e, ":xl = x*l", "x=3\nl=5\nxl=2\nxl+:xl=17");
    reset(e); keys(e, "ix=3"); key(e, Qt::Key_Return); keys(e, "l=5"); key(e, Qt::Key_Return);
    keys(e, "xl=2"); key(e, Qt::Key_Return); keys(e, ":xl"); key(e, Qt::Key_Tab);
    check(e, ":xl Tab ersetzt nur l", "x=3\nl=5\nxl=2\n:x*5");
    reset(e); keys(e, "ia=10"); key(e, Qt::Key_Return); keys(e, "a+2 ="); key(e, Qt::Key_Return); key(e, Qt::Key_Tab);
    check(e, "Variablenwert bei = Enter", "a=10\na+2 =\n= 12");

    reset(e); keys(e, "i√2+1 ="); key(e, Qt::Key_Return); key(e, Qt::Key_Tab);
    check(e, "Wurzel bei = Enter", "√2+1 =\n= 2.4142");
    reset(e); keys(e, "iErgebnis ="); key(e, Qt::Key_Return);
    check(e, "Text mit = bleibt Text", "Ergebnis =\n");

    reset(e); keys(e, QString::fromUtf8("i√(30²+5²) =\u00a0")); key(e, Qt::Key_Tab);
    check(e, "geschütztes Leerzeichen nach =", QString::fromUtf8("√(30²+5²) =\u00a030.4138"));
    reset(e); keys(e, QString::fromUtf8("i√(30ˆ2 +5ˆ2  =")); key(e, Qt::Key_Tab);
    check(e, "Tottasten-ˆ wird ^", QString::fromUtf8("√(30^(2)+5^(2)) = 30.4138"));
    reset(e); keys(e, QString::fromUtf8("i3ª+1 ="));
    QApplication::processEvents();
    e.grab().save("build/problem.png");

    // Klammern & Funktionen
    reset(e); keys(e, "i(");
    check(e, "( schließt sich selbst", "()");
    keys(e, "3)+1");
    check(e, ") wird übersprungen", "(3)+1");
    reset(e); keys(e, "i(");
    key(e, Qt::Key_Backspace);
    check(e, "Backspace löscht () zusammen", "");
    reset(e); keys(e, QString::fromUtf8("i√(30^2 +5^2 ) ="));
    key(e, Qt::Key_Tab);
    check(e, "Wurzelklammer zu vor =", QString::fromUtf8("√(30^(2)+5^(2)) = 30.4138"));
    reset(e); keys(e, "isin(30)+cos(60)="); key(e, Qt::Key_Tab);
    check(e, "sin+cos", "sin(30)+cos(60)=1");
    reset(e); keys(e, "iarctan(1) ="); key(e, Qt::Key_Return); key(e, Qt::Key_Tab);
    check(e, "arctan = Enter", "arctan(1) =\n= 45");
    e.insertSnippet("sin()", 1); keys(e, "90");
    check(e, "Menü-Snippet sin()", "arctan(1) =\n= 45sin(90)");

    // = springt hinter die Klammer
    reset(e); keys(e, "i√(30^2 +5^2  ="); key(e, Qt::Key_Tab);
    check(e, "= hinter die Wurzelklammer", "√(30^(2)+5^(2)) = 30.4138");
    reset(e); key(e, Qt::Key_B, Qt::ControlModifier); keys(e, "1"); key(e, Qt::Key_Down); keys(e, "4="); key(e, Qt::Key_Tab);
    check(e, "= aus dem Bruch heraus", "(1)/(4)=0.25");

    // Zeilen-Ergebnisse
    reset(e); keys(e, "i3*4="); key(e, Qt::Key_Tab); key(e, Qt::Key_Return);
    keys(e, "@1+1="); key(e, Qt::Key_Tab); key(e, Qt::Key_Return);
    keys(e, "@-1*2="); key(e, Qt::Key_Tab); key(e, Qt::Key_Return);
    keys(e, "@+@1="); key(e, Qt::Key_Tab); key(e, Qt::Key_Return);
    keys(e, "a=@2"); key(e, Qt::Key_Return); keys(e, "a-3="); key(e, Qt::Key_Tab);
    check(e, "@3 und @-1", "3*4=12\n@1+1=13\n@-1*2=26\n@+@1=38\na=@2\na-3=10");
    reset(e); keys(e, "i√2"); key(e, Qt::Key_Return); keys(e, "@1^2 ="); key(e, Qt::Key_Return); key(e, Qt::Key_Tab);
    check(e, "@ bei = Enter", "√2\n@1^(2)=\n= 2");

    reset(e); keys(e, "i3*4="); key(e, Qt::Key_Tab); key(e, Qt::Key_Return); keys(e, "√2"); key(e, Qt::Key_Return);
    keys(e, "x="); key(e, Qt::Key_Escape); keys(e, ":@1"); key(e, Qt::Key_Return); keys(e, "+"); key(e, Qt::Key_Escape);
    keys(e, ":@-1"); key(e, Qt::Key_Return);
    check(e, ":@1 und :@-1", "3*4=12\n√2\nx=12+1.4142");

    // Brüche
    reset(e); key(e, Qt::Key_B, Qt::ControlModifier); keys(e, "3"); key(e, Qt::Key_Down); keys(e, "4");
    key(e, Qt::Key_Tab); keys(e, "+1");
    check(e, "Strg+B, ↓, Tab", "(3)/(4)+1");
    key(e, Qt::Key_Home); key(e, Qt::Key_Right); key(e, Qt::Key_Right); key(e, Qt::Key_Down); key(e, Qt::Key_Up); keys(e, "0");
    check(e, "↓↑ im Bruch", "(30)/(4)+1");
    reset(e); keys(e, "i3/"); key(e, Qt::Key_Tab); keys(e, "4");
    check(e, "3/ Tab -> Bruch", "(3)/(4)");
    reset(e); keys(e, "i2x/"); key(e, Qt::Key_Tab); keys(e, "y");
    check(e, "2x/ Tab", "(2x)/(y)");
    reset(e); keys(e, "i(a+b)/"); key(e, Qt::Key_Tab); keys(e, "c");
    check(e, "(a+b)/ Tab", "(a+b)/(c)");
    reset(e); keys(e, "i3/4");
    check(e, "3/4 ohne Tab bleibt", "3/4");
    reset(e); keys(e, "i(3)/(4)x"); key(e, Qt::Key_Escape); keys(e, "0l");
    printf("%s l überspringt Klammer (Spalte %d)\n", e.cursorCol() == 1 ? "ok  " : "FAIL", e.cursorCol());
    if (e.cursorCol() != 1) ++fails;
    keys(e, "l");
    printf("%s l springt in den Nenner (Spalte %d)\n", e.cursorCol() == 5 ? "ok  " : "FAIL", e.cursorCol());
    if (e.cursorCol() != 5) ++fails;

    reset(e); keys(e, "ia=10"); key(e, Qt::Key_Return); keys(e, "b=a/4"); key(e, Qt::Key_Return);
    keys(e, "a*b+1="); key(e, Qt::Key_Tab);
    check(e, "Variablen", "a=10\nb=a/4\na*b+1=26");

    reset(e); keys(e, "i√2+∛27="); key(e, Qt::Key_Tab);
    check(e, "Wurzeln", "√2+∛27=4.4142");

    reset(e); keys(e, "x^2=16 | √"); // im Normalmodus: x löscht nichts (leer) …
    reset(e); keys(e, "ix^2=16 | √"); key(e, Qt::Key_Return); key(e, Qt::Key_Tab);
    check(e, "Wurzel-Umformung", "x^(2)=16 | √\nx=4");

    // Hochzahlen: ^ öffnet, Leertaste geht raus
    reset(e); keys(e, "i2^3 +4="); key(e, Qt::Key_Tab);
    check(e, "2^3 Leertaste +4", "2^(3)+4=12");
    reset(e); keys(e, "i2^3 b");
    check(e, "2^3 Leertaste b", "2^(3)b");
    reset(e); keys(e, "i2^3+4="); key(e, Qt::Key_Tab);
    check(e, "Hochzahl 3+4, = springt raus", "2^(3+4)=128");
    reset(e); keys(e, "i2^"); key(e, Qt::Key_Backspace);
    check(e, "Backspace löscht leere Hochzahl", "2");
    reset(e); keys(e, "ia=2 | ^2");
    check(e, "Umformung | ^2 bleibt", "a=2 | ^2");
    reset(e); keys(e, "i2^3"); key(e, Qt::Key_Tab); keys(e, "+1");
    check(e, "Tab aus Hochzahl", "2^(3)+1");
    reset(e); keys(e, "ia b ^2");
    check(e, "^ nach Leerzeichen bleibt ^", "a b ^2");
    reset(e); keys(e, "i√(2^1+24+ 2/"); key(e, Qt::Key_Tab); keys(e, "45="); key(e, Qt::Key_Tab);
    check(e, "Rechenzeichen am Ende kommt mit aus der Hochzahl", "√(2^(1+24)+(2)/(45))=5792.6188");
    // Leertaste aus Bruch
    reset(e); key(e, Qt::Key_B, Qt::ControlModifier); keys(e, "1"); key(e, Qt::Key_Down); keys(e, "4 +1");
    check(e, "Leertaste aus Bruch", "(1)/(4)+1");
    reset(e); key(e, Qt::Key_B, Qt::ControlModifier); keys(e, "1 x");
    check(e, "Leertaste im Zähler -> hinter den Bruch", "(1)/()x");
    reset(e); keys(e, "ia b");
    check(e, "normale Leertaste", "a b");

    // Falsche Gleichung: richtige Variante vorschlagen, Strg+↑↓ blättert, Tab übernimmt
    reset(e); keys(e, "i3=4"); key(e, Qt::Key_Tab);
    check(e, "3=4 Tab -> 3+1=4", "3+1=4");
    e.setText("2^(3)=16"); keys(e, "A"); key(e, Qt::Key_Tab);
    check(e, "2^3=16 Tab -> 2^4=16", "2^(4)=16");
    reset(e); keys(e, "i2=1"); key(e, Qt::Key_Down, Qt::ControlModifier); key(e, Qt::Key_Tab);
    check(e, "2=1 Strg+↓ Tab -> 1=1", "1=1");
    reset(e); keys(e, "i2=1"); key(e, Qt::Key_Up, Qt::ControlModifier); key(e, Qt::Key_Tab);
    check(e, "2=1 Strg+↑ Tab -> letzte Variante 2^0=1", "2^(0)=1");
    e.setText("a=5\nx=2a=11"); keys(e, "GA"); key(e, Qt::Key_Tab);
    check(e, "Kette mit Variable: nur die letzte Gleichung", "a=5\nx=2.2a=11");
    reset(e); keys(e, "i1+1=2"); key(e, Qt::Key_Tab);
    check(e, "richtige Gleichung: kein Vorschlag (Tab = Einrückung)", "1+1=2    ");
    e.setText("x^(2)=9 | √()"); keys(e, "A"); key(e, Qt::Key_Return); key(e, Qt::Key_Tab);
    check(e, "| √() zieht die Wurzel", "x^(2)=9 | √()\nx=3");
    e.setText("&a=5\nx&=2 # global\n// Abschnitt\na+x=7 # stimmt\n400*0.5^(n)<10 |:400 # Ungleichung\n0.5^(n)<0.025\n2^(3)=16"); keys(e, "GA");
    QApplication::processEvents();
    e.grab().save("build/korrektur.png");

    // n-te Wurzel aus dem Zeichenmenü: Tab / Leertaste / ] gehen vom Index in die Wurzel
    reset(e); keys(e, "i"); e.insertSnippet(QString::fromUtf8("√[]()"), 3); keys(e, "3"); key(e, Qt::Key_Tab); keys(e, "8");
    check(e, "√[3] Tab 8", QString::fromUtf8("√[3](8)"));
    reset(e); keys(e, "i"); e.insertSnippet(QString::fromUtf8("√[]()"), 3); keys(e, "3 8");
    check(e, "√[3] Leertaste 8", QString::fromUtf8("√[3](8)"));
    reset(e); keys(e, "i"); e.insertSnippet(QString::fromUtf8("√[]()"), 3); keys(e, "3]8");
    check(e, "√[3] ] 8", QString::fromUtf8("√[3](8)"));
    // globale Variablen: & davor oder dahinter, // setzt sie nicht zurück
    e.setText("&a=5\nb=2\n//"); keys(e, "Goa+1="); key(e, Qt::Key_Tab);
    check(e, "&a gilt hinter //", "&a=5\nb=2\n//\na+1=6");
    e.setText("x&=3\n//"); keys(e, "Go2x="); key(e, Qt::Key_Tab);
    check(e, "x& gilt hinter //", "x&=3\n//\n2x=6");
    e.setText("&a=5\nb=2\n//"); keys(e, "Gob"); key(e, Qt::Key_Tab);
    check(e, "normales b ist hinter // weg", "&a=5\nb=2\n//\nb    ");
    e.setText("&a=5\n//\na=7\n//"); keys(e, "Goa"); key(e, Qt::Key_Tab);
    check(e, "neu gesetztes globales a bleibt global", "&a=5\n//\na=7\n//\n7");

    // # Kommentare: ab # wird nicht gerechnet
    e.setText("a=5 # Seite a"); keys(e, "Goa+1="); key(e, Qt::Key_Tab);
    check(e, "Variable mit # Kommentar", "a=5 # Seite a\na+1=6");
    e.setText("x+1=3 | -1 # minus eins"); keys(e, "A"); key(e, Qt::Key_Return); key(e, Qt::Key_Tab);
    check(e, "Umformung mit # Kommentar", "x+1=3 | -1 # minus eins\nx=2");
    e.setText("x=2 # 2^"); keys(e, "A^");
    check(e, "^ im Kommentar bleibt ^", "x=2 # 2^^");
    e.setText("b=0.89 ich denke nicht\n400*0.5^(n)<10 |:400"); keys(e, "GA"); key(e, Qt::Key_Return); key(e, Qt::Key_Tab);
    check(e, "Ungleichung nimmt nicht die Zeile darüber", "b=0.89 ich denke nicht\n400*0.5^(n)<10 |:400\n0.5^(n)<0.025");

    // Zusammenfassen mit = auch bei Ungleichungen
    reset(e); keys(e, "i5<+2+21+1+3="); key(e, Qt::Key_Tab);
    check(e, "5<+2+21+1+3= Tab", "5<+2+21+1+3=5<27");
    reset(e); keys(e, "i2x+x>9 ="); key(e, Qt::Key_Return); key(e, Qt::Key_Tab);
    check(e, "2x+x>9 = Enter Tab", "2x+x>9 =\n3x>9");

    // Doppelt unterstrichene Ergebnisse + Alt+↑↓
    e.setText("1+1=2..\ntext\n3*4=12\nx=5..\n7");
    keys(e, "GA+");
    key(e, Qt::Key_Up, Qt::AltModifier); key(e, Qt::Key_Tab);
    check(e, "Alt+↑ Tab: unterstrichenes Ergebnis darüber", "1+1=2..\ntext\n3*4=12\nx=5..\n7+5");
    keys(e, "+");
    key(e, Qt::Key_Up, Qt::AltModifier); key(e, Qt::Key_Up, Qt::AltModifier); key(e, Qt::Key_Tab);
    check(e, "Alt+↑↑ Tab: das davor", "1+1=2..\ntext\n3*4=12\nx=5..\n7+5+2");
    keys(e, "+");
    key(e, Qt::Key_Up, Qt::AltModifier); key(e, Qt::Key_Escape); keys(e, "1");
    check(e, "Esc verwirft Vorschlag, bleibt im Einfügemodus", "1+1=2..\ntext\n3*4=12\nx=5..\n7+5+2+1");
    { Editor::Settings s = e.settings(); s.jumpMarked = false; e.setSettings(s); }
    keys(e, "+");
    key(e, Qt::Key_Up, Qt::AltModifier); key(e, Qt::Key_Up, Qt::AltModifier); key(e, Qt::Key_Tab);
    check(e, "alle Ergebnisse: 12 auch", "1+1=2..\ntext\n3*4=12\nx=5..\n7+5+2+1+12");
    { Editor::Settings s = e.settings(); s.jumpMarked = true; e.setSettings(s); }
    key(e, Qt::Key_Escape);
    // Tab nach @2 / Variable setzt den Wert ein
    e.setText("3*4=12\na=10\n√2");
    keys(e, "Go@1"); key(e, Qt::Key_Tab); keys(e, "+@-2"); key(e, Qt::Key_Tab); keys(e, "+a"); key(e, Qt::Key_Tab);
    keys(e, "+@"); key(e, Qt::Key_Tab);
    check(e, "Tab ersetzt @1, @-2, a, @", "3*4=12\na=10\n√2\n12+10+10+1.4142");
    key(e, Qt::Key_Escape);
    e.setText("b=-4");
    keys(e, "Go2*b"); key(e, Qt::Key_Tab);
    check(e, "negative Variable in Klammern", "b=-4\n2*(-4)");
    key(e, Qt::Key_Escape);
    e.setText("a=3");
    keys(e, "Gosina"); key(e, Qt::Key_Tab);
    check(e, "kein Wert in einem Wort (sina) -> Tab = Leerzeichen", "a=3\nsina    ");
    key(e, Qt::Key_Escape);
    e.setText("a=3");
    keys(e, "Goa"); key(e, Qt::Key_Tab);
    check(e, "a am Zeilenanfang wird 3", "a=3\n3");
    key(e, Qt::Key_Escape);
    e.setText("a=3");
    e.startEditing(true);
    printf("%s startEditing: Einfügemodus in neuer Zeile (Zeile %d, Modus %d)\n",
           e.mode() == Editor::Insert && e.cursorRow() == 1 ? "ok  " : "FAIL", e.cursorRow() + 1, int(e.mode()));
    if (!(e.mode() == Editor::Insert && e.cursorRow() == 1)) ++fails;
    key(e, Qt::Key_Escape);
    e.setText("x=12..");
    keys(e, "A"); key(e, Qt::Key_Backspace);
    check(e, "Backspace am Ende löscht vor den ..", "x=1..");
    key(e, Qt::Key_Backspace);
    check(e, "Ergebnis ganz gelöscht -> .. auch weg", "x=");
    key(e, Qt::Key_Escape);
    e.setText("3*4 = 12..");
    keys(e, "A5");
    check(e, "am Ende tippen geht vor die ..", "3*4 = 125..");
    key(e, Qt::Key_Escape);
    keys(e, "06ldiw");
    check(e, "diw auf der Zahl -> .. weg", "3*4 =");
    e.setText("2*3=6..\nx");
    keys(e, "j0"); key(e, Qt::Key_Up, Qt::AltModifier); key(e, Qt::Key_Tab);
    check(e, "aus dem Normalmodus: hinter dem Cursor", "2*3=6..\nx6");
    key(e, Qt::Key_Escape);
    e.setText("x=5..\nx+1=");
    keys(e, "jA"); key(e, Qt::Key_Tab);
    check(e, "Variable aus unterstrichener Zeile", "x=5..\nx+1=6");

    reset(e); keys(e, "3*4="); key(e, Qt::Key_Escape);
    keys(e, "i3*4="); key(e, Qt::Key_Escape); keys(e, "A"); key(e, Qt::Key_Tab);
    check(e, "Esc verwirft nicht dauerhaft (A danach)", "3*4=12");

    // Vim
    reset(e); keys(e, "ieins zwei drei"); key(e, Qt::Key_Escape);
    keys(e, "0dw"); check(e, "dw", "zwei drei");
    keys(e, "u"); check(e, "u", "eins zwei drei");
    key(e, Qt::Key_R, Qt::ControlModifier); check(e, "Strg+R", "zwei drei");
    keys(e, "u$ciwvier"); key(e, Qt::Key_Escape); check(e, "ciw", "eins zwei vier");
    keys(e, "yyp"); check(e, "yyp", "eins zwei vier\neins zwei vier");
    keys(e, "ddu"); check(e, "dd u", "eins zwei vier\neins zwei vier");
    keys(e, "ggdd"); check(e, "gg dd", "eins zwei vier");
    keys(e, "oneu"); key(e, Qt::Key_Escape); keys(e, "kJ"); check(e, "o + J", "eins zwei vier neu");
    keys(e, "0wvex"); check(e, "v e x", "eins  vier neu");
    keys(e, "0xx"); check(e, "x mit Zahl", "ns  vier neu");
    keys(e, "02x"); check(e, "2x", "  vier neu");
    keys(e, "Vd"); check(e, "V d", "");
    keys(e, "ia"); key(e, Qt::Key_Return); keys(e, "b"); key(e, Qt::Key_Return); keys(e, "c"); key(e, Qt::Key_Escape);
    keys(e, "gg2ddp"); check(e, "2dd p", "c\na\nb");
    keys(e, "ggrX"); check(e, "r", "X\na\nb");
    keys(e, "G/a"); key(e, Qt::Key_Return); keys(e, "x"); check(e, "/suche", "X\n\nb");
    keys(e, "u");

    // komplexe Zahlen / Polarform
    reset(e); keys(e, "i67+76i="); key(e, Qt::Key_Tab);
    check(e, "a+bi -> Polarform", "67+76i=101.3163∠48.6013");
    e.setText("√(67^(2)+76^(2)) = 101.3163\narctan((76)/(67))=48.6013");
    keys(e, "Go@1∠@2="); key(e, Qt::Key_Tab);
    check(e, "@1∠@2 ungerundet", "√(67^(2)+76^(2)) = 101.3163\narctan((76)/(67))=48.6013\n@1∠@2=67+76i");

    // Enter am Ende eines doppelt unterstrichenen Ergebnisses
    reset(e); keys(e, "i1+1="); key(e, Qt::Key_Tab); keys(e, ".."); key(e, Qt::Key_Return); keys(e, "3");
    check(e, "Enter nach 2.. nimmt .. nicht mit", "1+1=2..\n3");
    reset(e); keys(e, "i1+1="); key(e, Qt::Key_Tab); keys(e, ".."); key(e, Qt::Key_End); key(e, Qt::Key_Return); keys(e, "3");
    check(e, "End + Enter nach 2..", "1+1=2..\n3");

    // Fehlerpunkt bei falscher Gleichung
    e.setText("1+1=2\n1=2\na=5\n2a=11\n√2=1.4142");
    keys(e, "Gk");
    QApplication::processEvents();
    e.grab().save("build/fehler.png");
    reset(e); keys(e, "i1+4+6=11 =");
    QApplication::processEvents();
    e.grab().save("build/enter-ghost.png");

    // Screenshot mit Mathe-Darstellung
    reset(e); keys(e, "i5000*1.03^n =8000 |:5000"); key(e, Qt::Key_Return); key(e, Qt::Key_Tab);
    check(e, "Umformen mit Unbekannter in der Hochzahl", "5000*1.03^(n)=8000 |:5000\n1.03^(n)=1.6");

    // "//" trennt Abschnitte: Variablen von oben gelten darunter nicht
    e.setText("a=10\na+1="); keys(e, "GA"); key(e, Qt::Key_Tab);
    check(e, "Variable ohne Trenner", "a=10\na+1=11");
    e.setText("a=10\n//\na+1="); keys(e, "GA"); key(e, Qt::Key_Tab);
    check(e, "// trennt Variablen (Tab = nur Einrückung)", "a=10\n//\na+1=    ");
    e.setText("a=10\n//\na=3\na+1="); keys(e, "GA"); key(e, Qt::Key_Tab);
    check(e, "neue Variable nach //", "a=10\n//\na=3\na+1=4");
    e.setText("a=10\n// Aufgabe 2: a=5\na+1="); keys(e, "GA"); key(e, Qt::Key_Tab);
    check(e, "Kommentar mit Text: wird ignoriert, trennt trotzdem", "a=10\n// Aufgabe 2: a=5\na+1=    ");
    e.setText(""); keys(e, "i// 1+1=2^x (a"); key(e, Qt::Key_Tab);
    check(e, "im Kommentar keine Hilfen", "// 1+1=2^x (a    ");
    e.setText("a=10\n// Aufgabe 2 – Zinsen\nx=1\n//\na=2"); keys(e, "gg");
    e.grab().save("build/trenner.png");

    // Markieren + Kopieren/Einfügen
    {
        auto *cb = QGuiApplication::clipboard();
        e.setText("eins zwei drei"); keys(e, "A");
        for (int k = 0; k < 4; ++k) key(e, Qt::Key_Left, Qt::ShiftModifier);
        key(e, Qt::Key_C, Qt::ControlModifier);
        bool ok = cb->text() == "drei" && e.mode() == Editor::Insert; if (!ok) ++fails;
        printf("%s Umschalt+Pfeile + Strg+C -> \"%s\"\n", ok ? "ok  " : "FAIL", cb->text().toUtf8().constData());
        key(e, Qt::Key_V, Qt::ControlModifier);
        check(e, "Strg+V im Einfügemodus", "eins zwei dreidrei");
        key(e, Qt::Key_Home, Qt::ShiftModifier); keys(e, "X");
        check(e, "Tippen ersetzt Auswahl", "X");
        e.setText("a\nb"); key(e, Qt::Key_A, Qt::ControlModifier); key(e, Qt::Key_X, Qt::ControlModifier);
        check(e, "Strg+A Strg+X", "");
        key(e, Qt::Key_V, Qt::ControlModifier);
        check(e, "Strg+V nach Ausschneiden", "a\nb");
        cb->setText("von außen");
        e.setText("x"); keys(e, "p");
        check(e, "p nimmt Text aus anderem Programm", "xvon außen");
        // Maus ziehen über die ganze erste Zeile
        e.setText("hallo welt\nzweite"); keys(e, "i");
        QApplication::processEvents();
        QPointF from(60, 10), to(790, 10);
        QMouseEvent pr(QEvent::MouseButtonPress, from, e.mapToGlobal(from), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(&e, &pr);
        QMouseEvent mv(QEvent::MouseMove, to, e.mapToGlobal(to), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(&e, &mv);
        QMouseEvent rl(QEvent::MouseButtonRelease, to, e.mapToGlobal(to), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(&e, &rl);
        key(e, Qt::Key_C, Qt::ControlModifier);
        ok = cb->text() == "hallo welt"; if (!ok) ++fails;
        printf("%s Maus ziehen + Strg+C -> \"%s\"\n", ok ? "ok  " : "FAIL", cb->text().toUtf8().constData());
    }

    for (const char *t : {"Weiß", "Karopapier", "Tafel", "Synthwave", "Weltraum", "Matrix", "8-Bit", "Badeente", "Katze"}) {
        Editor::Settings s = e.settings(); s.theme = QString::fromUtf8(t); e.setSettings(s);
        e.setText("Hochzahlen\n2^(3)+4 = 12..\n2^(3+4) = 128..\n(1)/(4)+1 = (5)/(4)..\nx^(2)=16 | √\nx=4..");
        keys(e, "G");
        QApplication::processEvents();
        e.grab().save(QString("build/theme-%1.png").arg(QString::fromUtf8(t)));
    }
    { Editor::Settings s = e.settings(); s.theme = "Dunkel"; e.setSettings(s); }
    e.setText("Mathe-Notizen\n(3)/(4) + (1)/(2) = (5)/(4)\n(a+b)/(c-d) = x^2\n√(x+1) + ∛27 + √[5](32)\nx^(n-1) · 2^10 = 1024\na = 10\nb = (a)/(4) + √2\n\n2x+4=10 | -4\n2x=6 | :2\nx=3\n3/4 bleibt ein Schrägstrich");
    keys(e, "Go"); key(e, Qt::Key_B, Qt::ControlModifier); keys(e, "1"); key(e, Qt::Key_Down); keys(e, "x+1");
    QApplication::processEvents();
    e.grab().save("build/screenshot.png");
    // Bruchstrich statt () auch mit Hochzahl/Wurzel/Bruch direkt am /
    for (const char *l : {"(a)^2/(b)", "(a)/(b)^2", "(1)/(2)/(3)", "√(2)/(3)", "(1)/(2)^3"}) {
        bool ok = layout::fracJump(QString::fromUtf8(l), 1, true, {}).has_value();
        if (!ok) ++fails;
        printf("%s Bruch %s\n", ok ? "ok  " : "FAIL", l);
    }
    // Live nachrechnen: Wert darüber ändern -> Ergebnis/Umformung darunter ändert sich
    e.setText("a=2\n1+a=3\ntext"); keys(e, "ggA"); key(e, Qt::Key_Backspace);
    check(e, "live: halb getippt (a=) zeigt alten Stand", "a=\n1+a=3\ntext");
    keys(e, "4");
    check(e, "live: a=4 -> 1+a=5", "a=4\n1+a=5\ntext");
    key(e, Qt::Key_Escape); keys(e, "u");
    check(e, "live: u macht beides rückgängig", "a=2\n1+a=3\ntext");
    e.setText("a=2\n1+a=4"); keys(e, "ggA"); key(e, Qt::Key_Backspace); keys(e, "7");
    check(e, "live: falsches Ergebnis bleibt", "a=7\n1+a=4");
    e.setText("a=1\n2a=2\na=7\n2a=14"); keys(e, "ggA"); key(e, Qt::Key_Backspace); keys(e, "3");
    check(e, "live: nur bis zur nächsten Definition", "a=3\n2a=6\na=7\n2a=14");
    e.setText("a=1\n2a=2\na=7\n2a=14"); keys(e, "jjA"); key(e, Qt::Key_Backspace); keys(e, "5");
    check(e, "live: Änderung darunter lässt Rechnung darüber", "a=1\n2a=2\na=5\n2a=10");
    e.setText("a=2\nb=a+1=3..\n2b=6"); keys(e, "ggA"); key(e, Qt::Key_Backspace); keys(e, "4");
    check(e, "live: Kette über b", "a=4\nb=a+1=5..\n2b=10");
    reset(e); keys(e, "ia+b=c|+3"); key(e, Qt::Key_Return); key(e, Qt::Key_Tab);
    QString um = e.text();
    key(e, Qt::Key_Escape); keys(e, "ggA"); key(e, Qt::Key_Backspace); keys(e, "4");
    check(e, "live: Umformung |+3 -> |+4", QString(um).replace("3", "4"));
    keys(e, " | -b"); key(e, Qt::Key_Escape);
    e.setText("3x=y | -y\n3x-y=0\n| +1\n3x-y+1=1"); keys(e, "ggA"); key(e, Qt::Key_Backspace); key(e, Qt::Key_Backspace);
    keys(e, "+y");
    check(e, "live: Umformung mit Kette darunter", "3x=y | +y\n3x+y=2y\n| +1\n3x+y+1=2y+1");
    // Strg+↑↓: Ergebnisse und Werte
    e.setText("a=4\n1+a=5\nx"); keys(e, "GA+");
    key(e, Qt::Key_Up, Qt::ControlModifier); key(e, Qt::Key_Tab);
    check(e, "Strg+↑ Tab: Ergebnis darüber", "a=4\n1+a=5\nx+5");
    keys(e, "+");
    key(e, Qt::Key_Up, Qt::ControlModifier); key(e, Qt::Key_Up, Qt::ControlModifier); key(e, Qt::Key_Tab);
    check(e, "Strg+↑↑ Tab: Wert von a", "a=4\n1+a=5\nx+5+4");
    // Werte einsetzen, ohne dass sich die Rechnung ändert
    reset(e); keys(e, "i(2-5)"); keys(e, "^2"); key(e, Qt::Key_Home);
    for (int k = 0; k < 5; ++k) key(e, Qt::Key_Right);
    key(e, Qt::Key_Tab);
    check(e, "(2-5)^2: -3 bleibt geklammert", "(-3)^(2)");
    e.setText("a=1/3\n6/a"); keys(e, "GA"); key(e, Qt::Key_Tab);
    check(e, "6/a mit Bruch: Klammern", "a=1/3\n6/((1)/(3))");
    e.setText("a=1/3\n6*a"); keys(e, "GA"); key(e, Qt::Key_Tab);
    check(e, "6*a mit Bruch", "a=1/3\n6*(1)/(3)");
    e.setText("a=2.54/1.21\na"); keys(e, "GA"); key(e, Qt::Key_Tab);
    check(e, "aus Kommazahlen kein krummer Bruch", "a=2.54/1.21\n2.0992");
    // @ rechnet ungerundet weiter
    e.setText("1/1234567=\n@1*1234567="); keys(e, "GA"); key(e, Qt::Key_Tab);
    check(e, "@ mit kleinem Bruch", "1/1234567=\n@1*1234567=1");
    e.setText("10/3=3.3333\n@1*3="); keys(e, "GA"); key(e, Qt::Key_Tab);
    check(e, "@ nimmt 10/3 statt 3.3333", "10/3=3.3333\n@1*3=10");
    e.setText("1.23/3.7=0.3324\n@1*2="); keys(e, "GA"); key(e, Qt::Key_Tab);
    check(e, "@ mit Kommazahlen: kein krummer Bruch", "1.23/3.7=0.3324\n@1*2=0.6649");
    e.setText(QString::fromUtf8("a=√2\na*2=\n@2*1000000=\n@2^2-8=")); keys(e, "jjA"); key(e, Qt::Key_Tab);
    key(e, Qt::Key_Escape); keys(e, "GA"); key(e, Qt::Key_Tab);
    check(e, "@ auf Zeile mit Wurzel-Variable", QString::fromUtf8("a=√2\na*2=\n@2*1000000=2828427.1247\n@2^2-8=0"));
    key(e, Qt::Key_Escape); e.setText("10/3="); keys(e, ":stellen 6"); key(e, Qt::Key_Return); keys(e, "A"); key(e, Qt::Key_Tab);
    check(e, ":stellen 6", "10/3=3.333333");
    key(e, Qt::Key_Escape); keys(e, ":stellen 4"); key(e, Qt::Key_Return);
    // Screenshot: ± geteilt, zweite Vorschlagszeile vor dem Tab
    e.setText(QString::fromUtf8("x=(4±2)/2=\nunten")); key(e, Qt::Key_Escape); keys(e, "ggA"); key(e, Qt::Key_Return);
    QApplication::processEvents();
    e.grab().save("build/plusminus.png");
    printf("\n%d Fehler\n", fails);
    return fails ? 1 : 0;
}
