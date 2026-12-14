// Tastatur-Test des Editors (offscreen)
#include "../src/editor.h"
#include <QApplication>
#include <QTest>
#include <cstdio>
static int fails = 0;
static void check(Editor &e, const char *what, const QString &want) {
    QString got = e.toPlainText();
    bool ok = got == want; if (!ok) ++fails;
    printf("%s %s\n   %s\n", ok ? "ok  " : "FAIL", what, got.replace('\n', " ⏎ ").toUtf8().constData());
}
int main(int argc, char **argv) {
    QApplication app(argc, argv);
    Editor e; e.show();
    QTest::keyClicks(&e, "1+1="); QTest::keyClick(&e, Qt::Key_Tab);
    check(e, "1+1= Tab", "1+1=2");
    e.clear();
    QTest::keyClicks(&e, "a+b=7 | -b"); QTest::keyClick(&e, Qt::Key_Return); QTest::keyClick(&e, Qt::Key_Tab);
    check(e, "Umformung gleiche Zeile", "a+b=7 | -b\na=7-b");
    QTest::keyClick(&e, Qt::Key_Return); QTest::keyClicks(&e, "| *2"); QTest::keyClick(&e, Qt::Key_Return);
    QTest::keyClicks(&e, "2"); QTest::keyClick(&e, Qt::Key_Tab);
    check(e, "Umformung eigene Zeile + Tippen", "a+b=7 | -b\na=7-b\n| *2\n2a=14-2b");
    e.clear();
    QTest::keyClicks(&e, "7+b=c ="); QTest::keyClick(&e, Qt::Key_Return);
    check(e, "Abschreiben", "7+b=c =\n7+b=c");
    e.clear();
    QTest::keyClicks(&e, "Hallo Welt"); QTest::keyClick(&e, Qt::Key_Return); QTest::keyClick(&e, Qt::Key_Tab);
    check(e, "normaler Text + Tab", "Hallo Welt\n\t");
    e.clear();
    QTest::keyClicks(&e, "3*4="); QTest::keyClick(&e, Qt::Key_Escape); QTest::keyClick(&e, Qt::Key_Tab);
    check(e, "Esc verwirft", "3*4=\t");
    printf("\n%d Fehler\n", fails);
    return fails ? 1 : 0;
}
