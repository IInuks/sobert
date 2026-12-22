// Bauen+laufen: ./run-tests.sh
#include "../src/mathengine.h"
#include <cstdio>

static int fails = 0;

static void ev(const char *in, const char *want) {
    auto st = math::detectStyle(in);
    math::Defs defs;
    defs["a"] = math::Value{true, math::Rational(10), 10};
    auto r = math::evaluate(QString::fromUtf8(in), defs, st);
    QString got = r ? *r : "<keins>";
    bool ok = got == QString::fromUtf8(want);
    if (!ok) ++fails;
    printf("%s eval  %-22s -> %s\n", ok ? "ok  " : "FAIL", in, got.toUtf8().constData());
}

// mit Namen aus mehreren Buchstaben: xl=2, x=3, l=5, rp1=7, abc=4
static void evn(const char *in, const char *want) {
    auto st = math::detectStyle(in);
    math::Defs d;
    d["xl"] = math::Value{true, math::Rational(2), 2};
    d["x"] = math::Value{true, math::Rational(3), 3};
    d["l"] = math::Value{true, math::Rational(5), 5};
    d["rp1"] = math::Value{true, math::Rational(7), 7};
    d["abc"] = math::Value{true, math::Rational(4), 4};
    auto r = math::looksLikeText(QString::fromUtf8(in), d) ? std::nullopt : math::evaluate(QString::fromUtf8(in), d, st);
    QString got = r ? *r : "<keins>";
    bool ok = got == QString::fromUtf8(want);
    if (!ok) ++fails;
    printf("%s evn   %-22s -> %s\n", ok ? "ok  " : "FAIL", in, got.toUtf8().constData());
}

static void def(const char *line, const char *want) {
    math::Defs d;
    d["a"] = math::Value{true, math::Rational(10), 10};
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
    d["a"] = math::Value{true, math::Rational(10), 10};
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

static void fix(const char *left, const char *right, const char *want) {
    math::Defs d;
    d["a"] = math::Value{true, math::Rational(10), 10};
    auto v = math::corrections(QString::fromUtf8(left), QString::fromUtf8(right), d);
    QStringList l(v.begin(), v.end());
    QString got = l.join("  |  ");
    bool ok = got == QString::fromUtf8(want);
    if (!ok) ++fails;
    printf("%s fix   %s=%s -> %s\n", ok ? "ok  " : "FAIL", left, right, got.toUtf8().constData());
}

int main() {
    math::setDecimals(6);
    ev("√2", "1.414214");
    ev("10/3", "3.333333");
    math::setDecimals(2);
    ev("10/3", "3.33");
    math::setDecimals(4);
    // Namen aus mehreren Buchstaben
    evn("xl+1", "3");
    evn("xl*3", "6");
    evn("2xl", "4");
    evn(":xl", "15");
    evn("2*:xl", "30");
    evn("xl^2", "4");
    evn(":xl^2", "75");
    evn("rp1-1", "6");
    evn("rp12", "14");
    evn("abc+1", "5");
    evn("x+l", "8");
    evn("xll", "10");
    evn("10:xl", "5");
    evn("xsin(30)", "1.5");
    evn("y+xl", "<keins>");
    // keine Riesenbrüche
    math::setDecimals(4);
    ev("3.14159*2.71828*1.41421", "12.077");
    ev("0.1234567*0.7654321", "0.0945");
    ev("1.23/3.7", "0.3324");
    ev("12345.678/0.0013", "9496675.3846");
    ev("1/7+1/13", "(20)/(91)");
    ev("1.2345*6.789", "8.3810205");
    sim("2.5x+1.37x=0", "3.87x=0");
    sim("x/2+0=1", "(x)/(2)=1");
    ev("xl^2", "<keins>");
    sim("xl+lx", "2lx");
    sim("2xl²", "2l^2x");
    def("xl=1+1", "xl=2");
    def("w=2π50=314.1593", "w=314.1593");
    def("b=1/3=0.3333", "b=1/3");
    def("b=x+1=6", "b=6");
    {   // ungerundet gespeichert: w*1000 mit w=2π50 ist 314159.2654, nicht 314159.3
        math::Defs d;
        auto w = math::definition("w=2π50=314.1593", d);
        if (w) d[w->first] = w->second;
        auto r = math::evaluate("w*1000", d, {});
        bool ok = r && *r == "314159.2654";
        if (!ok) ++fails;
        printf("%s def   w ungerundet           -> %s\n", ok ? "ok  " : "FAIL", r ? r->toUtf8().constData() : "<keins>");
    }
    def("rp1 = 3a", "rp1=30");
    def("2x=4", "<keins>");
    def(":xl=4", "<keins>");
    def("sin=4", "<keins>");
    def("∛((15)/(13))=b=1.0489=b", "b=1.0489");
    def("15/13=b", "b=15/13");
    def("3=a", "<keins>");              // a schon definiert: Gleichung zum Prüfen
    def("2x=b", "<keins>");             // kein Wert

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
    // Unbekannte in der Hochzahl: 1.03^(n) wird als Ganzes mitgenommen, | log holt n herunter
    tr("5000*1.03^(n)=8000", ":5000", "1.03^(n)=1.6");
    tr("2*1.03^(n)+3=7", "-3", "2*1.03^(n)=4");
    tr("1.03^(n)=1.6", "log", "n*log(1.03)=log(1.6)");
    tr("n*log(1.03)=log(1.6)", ":log(1.03)", "n=(log(1.6))/(log(1.03))");
    tr("2^(x+1)=8", "ln", "x*ln(2)+ln(2)=ln(8)");
    // Quadrieren / Logarithmieren mit Vereinfachung
    tr("√x=3", "^2", "x=9");
    tr("√(x+7)=x+1", "^2", "x+7=x^2+2x+1");
    tr("2√x=6", "²", "4x=36");
    tr("∛x=2", "^3", "x=8");
    tr("√x+1=3", "^2", "x+2√(x)+1=9");
    tr("1.03^(n)=1.6", "^2", "1.03^(2n)=2.56");
    tr("x=100", "log", "log(x)=2");
    tr("x^2=100", "log", "2log(x)=2");
    tr("3*2^(x)=24", "log", "log(3)+x*log(2)=log(24)");
    tr("lg(a)=0.0207", "10^", "a=10^(0.0207)");
    tr("0.0622=3lg(a)", "10^", "10^(0.0622)=a^(3)");
    tr("ln(x+1)=2", "e^", "x+1=exp(2)");
    tr("lg(a)<2", "10^", "a<10^(2)");
    tr("x=0.01", "lg", "lg(x)=-2");
    tr("3x+π=10", "-π", "3x=10-π");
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
    tr("a=b", "%2", "<Fehler: Umformung muss mit + - * / : ^ √ oder log/ln beginnen>");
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

    def("&b=5", "b=5");
    def("b& = 5", "b=5");
    ev("&a+1", "11");
    // Ungleichungen
    tr("400*0.5^(n)<10", ":400", "0.5^(n)<0.025");
    tr("0.5^(n)<0.025", "ln", "n*ln(0.5)<ln(0.025)");
    tr("n*ln(0.5)<ln(0.025)", ":ln(0.5)", "n>(ln(0.025))/(ln(0.5))");
    tr("-2x>6", ":(-2)", "x<-3");
    tr("x+1<=5", "-1", "x≤4");
    tr("-2x>6", ":-2", "x<-3");
    tr("b=0.8909 ich denke nicht", ":400", "<Fehler: Da steht Text in der Gleichung – Kommentare mit # abtrennen>");
    sim("5<+2+21+1+3", "5<27");
    sim("5 < 2+21+1+3", "5 < 27");
    sim("(1)/(2)+(1)/(4)>x+x", "0.75>2x");
    sim("2a+3a<=10", "5a≤10");
    // Teile, die keine Polynome sind (log, √, π), werden mitgenommen
    sim("log(2)+x+x", "log(2)+2x");
    sim("2log(x)+3log(x)", "5log(x)");
    sim("log(100)+x+x", "2+2x");
    sim("x=(log(24))/(log(2))-(log(3))/(log(2))", "x=3");
    sim("log(2)=0.301", "0.301=0.301");
    sim("π+x+x", "π+2x");
    // Wurzel ziehen mit |
    tr("x^2=9", "√", "x=3");
    tr("x^2=9", "√()", "x=3");
    tr("x^2=9", "sqrt", "x=3");
    tr("x^3=8", "√[3]()", "x=2");
    tr("x^2=7", "√()", "x=√7");
    // Korrektur-Vorschläge bei falschen Gleichungen
    fix("3", "4", "3+1=4  |  4=4");
    fix("2^(3)", "16", "2^(4)=16  |  2^(3)=8  |  2^(3)+8=16  |  2^(3)*2=16");
    fix("2", "1", "2-1=1  |  1=1  |  2:2=1  |  2^(0)=1");
    fix("3+1", "5", "3+2=5  |  4+1=5  |  3+1=4  |  3+1+1=5");
    fix("3 + 4 ", " 8", "3 + 5 = 8  |  4 + 4 = 8  |  3 + 4 = 7  |  3 + 4 + 1 = 8");
    fix("2a", "25", "2.5a=25  |  2a=20  |  2a+5=25");
    fix("2*3", "7", "2*3.5=7  |  2*3=6  |  2*3+1=7");
    fix("9", "3", "9-6=3  |  3=3  |  9:3=3  |  √(9)=3");

    // sehr kleine / sehr große Zahlen: nie 0, keine erfundenen Ziffern
    ev("1/30000", "0.00003333");
    ev("√2/10000", "0.0001414");
    ev("1/1234567", "8.1*10^(-7)");
    ev("1.6*10^(-19)*2", "3.2*10^(-19)");
    ev("6.022*10^(23)*2", "1.2044*10^(24)");
    ev("1000000^4", "10^(24)");
    ev("10^(20)/3", "3.3333*10^(19)");
    sim("x/30000=1", "0.00003333x=1");
    tr("30000x=1", ":30000", "x=0.00003333");
    sim("10^20+x", "10^(20)+x");
    tr("1.6*10^(-19)*x=5", "*2", "3.2x*10^(-19)=10");
    chk("1/30000=0.00003333", false);
    chk("1/1234567=8.1*10^(-7)", false);
    chk("1.6*10^(-19)=3.2*10^(-19)", true);
    math::setDecimals(0);
    chk("√12=3", false);
    chk("11/7=2", false);
    chk("√12=4", true);
    math::setDecimals(4);
    // Rundungsrauschen ist 0
    ev("1/(√2*√2-2)", "<keins>");
    ev("(1000+√2)-1000-√2", "0");
    chk("0.0072^4-9=-9", false);        // 0.0072^4 hat 16 Stellen, vorgeschlagen wird -9
    chk("5*10^3=5400", true);
    chk("5.4*10^3=5400", false);
    ev("sin(10^18)", "<keins>");
    ev("tan(35307^2)-6.3", "-6.1416");
    ev("arcsin(√2*√2/2)", "90");
    // Kommazahlen: keine krummen Brüche
    tr("1.21x=45.5", ":1.21", "x=37.6033");
    tr("9.81t^2=20", ":9.81", "t^2=2.0387");
    sim("1.23x/3.7=0", "0.3324x=0");
    sim("1.03/x=2", "(1.03)/(x)=2");
    sim("2.5x*1.5y", "3.75xy");
    sim("0.5x=2", "0.5x=2");
    sim("x/2=4.5", "(x)/(2)=4.5");
    tr("0.3x=1", ":0.3", "x=(10)/(3)");
    {
        math::Defs d;
        for (const char *l : {"h=2.54/1.21", "c=1/3"})
            if (auto r = math::definition(l, d)) d[r->first] = r->second;
        for (auto [in, want] : {std::pair{"h*3", "6.2975"}, std::pair{"c+c", "(2)/(3)"}}) {
            auto r = math::evaluate(in, d, math::detectStyle(in));
            bool ok = r && *r == want;
            if (!ok) ++fails;
            printf("%s eval  %s mit Variable -> %s\n", ok ? "ok  " : "FAIL", in, r ? r->toUtf8().constData() : "<keins>");
        }
    }
    // Zahlen mit Leerzeichen
    ev("10 000*2", "20000");
    ev("1 234 567+1", "1234568");
    ev("1 2+3", "<keins>");
    ev("log2(8)", "3");
    ev("log10(1000)", "3");
    sim("(x+y)^20", "(x+y)^(20)");
    // Umformen
    tr("4x^2=9y", "√", "2x=√(9y)");
    tr("(x+1)/(x-1)=3", "*(x-1)", "x+1=3x-3");
    tr("1+1/(x+1)=5", "*(x+1)", "x+2=5x+5");
    tr("x=-5", "log", "<Fehler: Logarithmus geht nur von positiven Zahlen>");
    tr("x=2", "*0", "<Fehler: Mal 0 ist keine Umformung – die Gleichung geht verloren>");
    tr("-3<x", "^2", "<Fehler: Quadrieren geht bei Ungleichungen nur, wenn beide Seiten positiv sind>");
    fix("1/7", "2", "14/7=2  |  1/7=0.1429  |  1/7*14=2");

    printf("\n%d Fehler\n", fails);
    return fails ? 1 : 0;
}
