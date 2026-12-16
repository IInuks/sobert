// Bauen+laufen: ./run-tests.sh
#include "../src/mathengine.h"
#include <cstdio>

static int fails = 0;

static void ev(const char *in, const char *want) {
    auto st = math::detectStyle(in);
    math::Defs defs;
    defs['a'] = math::Value{true, math::Rational(10), 10};
    auto r = math::evaluate(QString::fromUtf8(in), defs, st);
    QString got = r ? *r : "<keins>";
    bool ok = got == QString::fromUtf8(want);
    if (!ok) ++fails;
    printf("%s eval  %-22s -> %s\n", ok ? "ok  " : "FAIL", in, got.toUtf8().constData());
}

static void def(const char *line, const char *want) {
    math::Defs d;
    d['a'] = math::Value{true, math::Rational(10), 10};
    auto r = math::definition(QString::fromUtf8(line), d);
    QString got = r ? QString(r->first) + "=" + (r->second.exact ? math::formatNumber(r->second.r, {}) : math::formatApprox(r->second.d, {})) : "<keins>";
    bool ok = got == QString::fromUtf8(want);
    if (!ok) ++fails;
    printf("%s def   %-22s -> %s\n", ok ? "ok  " : "FAIL", line, got.toUtf8().constData());
}

static void sim(const char *in, const char *want) {
    auto r = math::simplify(QString::fromUtf8(in));
    QString got = r ? *r : "<keins>";
    bool ok = got == QString::fromUtf8(want);
    if (!ok) ++fails;
    printf("%s sim   %-22s -> %s\n", ok ? "ok  " : "FAIL", in, got.toUtf8().constData());
}

static void chk(const char *line, bool wantWrong) {
    math::Defs d;
    d['a'] = math::Value{true, math::Rational(10), 10};
    auto r = math::equationError(QString::fromUtf8(line).split('='), d);
    bool ok = bool(r) == wantWrong;
    if (!ok) ++fails;
    printf("%s check %-22s -> %s\n", ok ? "ok  " : "FAIL", line, r ? r->toUtf8().constData() : "stimmt");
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
    ev("10/3", "3.3333");
    ev("20/6", "(10)/(3)");
    ev("(10)/(3)", "3.3333");
    ev("1/4", "0.25");
    ev("2(3+4)", "14");
    ev("-3-4", "-7");
    ev("7:2", "3.5");
    ev("a+1", "11");
    ev("b+1", "<keins>");
    ev("√16", "4");
    ev("√2", "1.4142");
    ev("∛27", "3");
    ev("√[3](8)", "2");
    ev("2√9", "6");
    ev("π", "3.1416");
    ev("√(-4)", "<keins>");
    ev("sin(30)", "0.5");
    ev("cos(60)", "0.5");
    ev("tan(45)", "1");
    ev("sin 30°", "0.5");
    ev("sinx", "<keins>");
    ev("2sin(30)+1", "2");
    ev("arctan(1)", "45");
    ev("arcsin(0,5)", "30");
    ev("asin(2)", "<keins>");
    ev("tan(90)", "<keins>");
    ev("log(1000)", "3");
    ev("ln(1)", "0");
    ev("sin(a·3)", "0.5");
    ev("√(30^2+5^2", "30.4138");
    ev("sqrt(16)", "4");
    {
        math::setDegrees(false);
        auto r = math::evaluate("sin(π/2)", {}, {});
        bool ok = r && *r == "1"; if (!ok) ++fails;
        printf("%s eval  sin(π/2) im Bogenmaß -> %s\n", ok ? "ok  " : "FAIL", r ? r->toUtf8().constData() : "<keins>");
        r = math::evaluate("sin(30°)", {}, {});
        ok = r && *r == "0.5"; if (!ok) ++fails;
        printf("%s eval  sin(30°) im Bogenmaß -> %s\n", ok ? "ok  " : "FAIL", r ? r->toUtf8().constData() : "<keins>");
        math::setDegrees(true);
    }
    {
        bool ok = math::looksLikeText("Hallo") && !math::looksLikeText("sin(30)+arctan(x)") && math::looksLikeText("Ergebnis");
        if (!ok) ++fails;
        printf("%s looksLikeText\n", ok ? "ok  " : "FAIL");
    }
    ev("∛(-8)", "-2");
    ev("5", "<keins>");
    ev("1/0", "<keins>");
    // komplexe Zahlen / Polarform
    ev("101.3163∠48.6013", "66.9999+76i"); // gerundete Eingabe
    ev("67+76i", "101.3163∠48.6013");
    ev("2∠90", "2i");
    ev("(2+3i)(1-i)", "5+i");
    ev("i^2", "-1");
    ev("abs(3+4i)", "5");
    ev("1∠0+1∠90", "1+i");
    ev("2i+ab", "<keins>");

    tr("a+b=7", "-b", "a=7-b");
    tr("a + b = 7", "-b", "a = 7 - b");
    tr("2x=6", "/2", "x=3");
    tr("2x=6", ":2", "x=3");
    tr("x-3=5", "+3", "x=8");
    tr("ab=c", "/b", "a=(c)/(b)");
    tr("x/2=4", "*2", "x=8");
    tr("3x+4=2x", "-2x", "x+4=0");
    tr("x+4=0", "-4", "x=-4");
    tr("x=a+b", "/(a+b)", "(x)/(a+b)=1");
    tr("2a+2b=4", "/(a+b)", "2=(4)/(a+b)");
    tr("x=7-b", "^2", "x^2=49-14b+b^2");
    tr("x/3=y", "*3", "x=3y");
    tr("a=b", "%2", "<Fehler: Umformung muss mit + - * / : ^ oder √ beginnen>");
    tr("x^2=16", "√", "x=4");
    tr("x²=7", "√", "x=√7");
    tr("x^3=a+1", "∛", "x=∛(a+1)");
    tr("x=3", "²", "x^2=9");
    tr("3x=2", "/3", "x=(2)/(3)");
    tr("0,5x=2", "/0,5", "x=4");

    sim("1+4+6=11", "11=11");
    sim("2a+3a+b=7", "5a+b=7");
    sim("a+2+a+3 = x", "2a + 5 = x");
    sim("x/2+x/2", "x");
    sim("Hallo Welt", "<keins>");
    def("b=10", "b=10");
    def("b = 2a + 1", "b=21");
    def("c=√2", "c=1.4142");
    def("x=7-y", "<keins>");
    def("Hallo Welt", "<keins>");
    def("b=a/4=", "b=2.5");

    chk("1=2", true);
    chk("1+1=2", false);
    chk("1+1=2=3", true);
    chk("1+1=2 =", false);
    chk("√2=1.4142", false);
    chk("√2=1.41", false);
    chk("√2=1.42", true);
    chk("10/3 = 3.3333", false);
    chk("1/3=0.3", false);
    chk("1/3=0.4", true);
    chk("2a=20", false);
    chk("2a=21", true);
    chk("x+1=3", false);
    chk("67+76i=101.3163∠48.6013", false);
    chk("sin(30)=0.5", false);
    chk("Hallo=Welt", false);

    printf("\n%d Fehler\n", fails);
    return fails ? 1 : 0;
}
