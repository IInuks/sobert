// Bauen+laufen: ./run-tests.sh
#include "../src/mathengine.h"
#include <cstdio>

static int fails = 0;

static void ev(const char *in, const char *want) {
    auto st = math::detectStyle(in);
    auto r = math::evaluate(in, st);
    QString got = r ? *r : "<keins>";
    bool ok = got == QString::fromUtf8(want);
    if (!ok) ++fails;
    printf("%s eval  %-22s -> %s\n", ok ? "ok  " : "FAIL", in, got.toUtf8().constData());
}

static void tr(const char *eq, const char *op, const char *want) {
    QString err;
    auto r = math::transform(QString::fromUtf8(eq), QString::fromUtf8(op), &err);
    QString got = r ? *r : "<Fehler: " + err + ">";
    bool ok = got == QString::fromUtf8(want);
    if (!ok) ++fails;
    printf("%s trans %-14s | %-6s -> %s\n", ok ? "ok  " : "FAIL", eq, op, got.toUtf8().constData());
}

int main() {
    ev("1+1", "2");
    ev("3*4-2", "10");
    ev("2^10", "1024");
    ev("1/4", "0.25");
    ev("1,5*2", "3");
    ev("1,5+1", "2,5");
    ev("10/3", "≈ 3.3333");
    ev("20/6", "10/3");
    ev("1/4", "0.25");
    ev("2(3+4)", "14");
    ev("-3-4", "-7");
    ev("7:2", "3.5");
    ev("a+1", "<keins>");
    ev("5", "<keins>");
    ev("1/0", "<keins>");

    tr("a+b=7", "-b", "a=7-b");
    tr("a + b = 7", "-b", "a = 7 - b");
    tr("2x=6", "/2", "x=3");
    tr("2x=6", ":2", "x=3");
    tr("x-3=5", "+3", "x=8");
    tr("ab=c", "/b", "a=c/b");
    tr("x/2=4", "*2", "x=8");
    tr("3x+4=2x", "-2x", "x+4=0");
    tr("x+4=0", "-4", "x=-4");
    tr("x=a+b", "/(a+b)", "x/(a+b)=1");
    tr("2a+2b=4", "/(a+b)", "2=4/(a+b)");
    tr("x=7-b", "^2", "x^2=49-14b+b^2");
    tr("x/3=y", "*3", "x=3y");
    tr("a=b", "%2", "<Fehler: Umformung muss mit + - * / : oder ^ beginnen>");
    tr("0,5x=2", "/0,5", "x=4");

    printf("\n%d Fehler\n", fails);
    return fails ? 1 : 0;
}
