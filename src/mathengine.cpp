#include "mathengine.h"

#include <QStringList>
#include <numeric>
#include <stdexcept>

namespace math {

// ---------- Rational ----------

static Rational make(__int128 n, __int128 d) {
    if (d == 0) throw std::domain_error("Division durch 0");
    if (d < 0) { n = -n; d = -d; }
    __int128 a = n < 0 ? -n : n, b = d;
    while (b) { __int128 t = a % b; a = b; b = t; }
    if (a > 1) { n /= a; d /= a; }
    const __int128 lim = (__int128)1 << 62;
    if (n > lim || n < -lim || d > lim) throw std::overflow_error("Zahl zu groß");
    Rational r;
    r.n = (long long)n;
    r.d = (long long)d;
    return r;
}

Rational::Rational(long long num, long long den) { *this = make(num, den); }

Rational operator+(Rational a, Rational b) { return make((__int128)a.n * b.d + (__int128)b.n * a.d, (__int128)a.d * b.d); }
Rational operator-(Rational a, Rational b) { return make((__int128)a.n * b.d - (__int128)b.n * a.d, (__int128)a.d * b.d); }
Rational operator*(Rational a, Rational b) { return make((__int128)a.n * b.n, (__int128)a.d * b.d); }
Rational operator/(Rational a, Rational b) { return make((__int128)a.n * b.d, (__int128)a.d * b.n); }
bool operator==(Rational a, Rational b) { return a.n == b.n && a.d == b.d; }

// ---------- Poly ----------

Poly Poly::constant(Rational r) {
    Poly p;
    if (!r.isZero()) p.terms.push_back({Mono{}, r});
    return p;
}

Poly Poly::variable(QChar v) {
    Poly p;
    p.terms.push_back({Mono{{v, 1}}, Rational(1)});
    return p;
}

bool Poly::isConstant() const {
    for (auto &t : terms)
        if (!t.mono.empty()) return false;
    return true;
}

Rational Poly::constantValue() const {
    return terms.empty() ? Rational(0) : terms[0].coef;
}

static void addTerm(Poly &p, const Term &t) {
    if (t.coef.isZero()) return;
    for (auto it = p.terms.begin(); it != p.terms.end(); ++it) {
        if (it->mono == t.mono) {
            it->coef = it->coef + t.coef;
            if (it->coef.isZero()) p.terms.erase(it);
            return;
        }
    }
    p.terms.push_back(t);
}

Poly add(const Poly &a, const Poly &b) {
    Poly r = a;
    for (auto &t : b.terms) addTerm(r, t);
    return r;
}

Poly neg(const Poly &a) {
    Poly r = a;
    for (auto &t : r.terms) t.coef = Rational(0) - t.coef;
    return r;
}

static Mono mulMono(const Mono &a, const Mono &b) {
    Mono r = a;
    for (auto &[v, e] : b) {
        int ne = r[v] + e;
        if (ne == 0) r.erase(v); else r[v] = ne;
    }
    return r;
}

Poly mul(const Poly &a, const Poly &b) {
    Poly r;
    for (auto &x : a.terms)
        for (auto &y : b.terms)
            addTerm(r, {mulMono(x.mono, y.mono), x.coef * y.coef});
    return r;
}

std::optional<Poly> div(const Poly &a, const Poly &b) {
    if (b.terms.empty()) throw std::domain_error("Division durch 0");
    if (b.terms.size() != 1) {
        // Sonderfall: a ist ein Vielfaches von b (z.B. (2a+2b)/(a+b))
        if (a.terms.size() == b.terms.size() && !a.terms.empty()) {
            // Faktor über den ersten Term von b bestimmen
            for (auto &ta : a.terms) {
                if (ta.mono != b.terms[0].mono) continue;
                Rational f = ta.coef / b.terms[0].coef;
                Poly scaled = mul(b, Poly::constant(f));
                Poly diff = add(a, neg(scaled));
                if (diff.terms.empty()) return Poly::constant(f);
            }
        }
        return std::nullopt;
    }
    const Term &t = b.terms[0];
    Term inv;
    inv.coef = Rational(1) / t.coef;
    for (auto &[v, e] : t.mono) inv.mono[v] = -e;
    Poly ip;
    ip.terms.push_back(inv);
    return mul(a, ip);
}

static std::optional<Poly> power(const Poly &base, const Poly &ex) {
    if (!ex.isConstant() || !ex.constantValue().isInteger()) return std::nullopt;
    long long n = ex.constantValue().n;
    if (n > 64 || n < -64) return std::nullopt;
    Poly r = Poly::constant(Rational(1));
    for (long long i = 0; i < (n < 0 ? -n : n); ++i) r = mul(r, base);
    if (n < 0) return div(Poly::constant(Rational(1)), r);
    return r;
}

// ---------- Parser ----------

namespace {

struct Parser {
    QString s;
    int i = 0;
    QString err;

    void skip() { while (i < s.size() && s[i].isSpace()) ++i; }
    QChar peek() { skip(); return i < s.size() ? s[i] : QChar(); }

    static bool isMulOp(QChar c) {
        return c == '*' || c == QChar(0x00B7) || c == QChar(0x00D7) || c == QChar(0x22C5);
    }
    static bool isDivOp(QChar c) { return c == '/' || c == ':' || c == QChar(0x00F7); }
    static bool isMinus(QChar c) { return c == '-' || c == QChar(0x2212) || c == QChar(0x2013); }

    std::optional<Poly> expr() {
        auto lhs = term();
        if (!lhs) return std::nullopt;
        Poly r = *lhs;
        for (;;) {
            QChar c = peek();
            if (c == '+' || isMinus(c)) {
                ++i;
                auto rhs = term();
                if (!rhs) return std::nullopt;
                r = add(r, c == '+' ? *rhs : neg(*rhs));
            } else {
                return r;
            }
        }
    }

    std::optional<Poly> term() {
        auto lhs = unary();
        if (!lhs) return std::nullopt;
        Poly r = *lhs;
        for (;;) {
            QChar c = peek();
            if (isMulOp(c) || isDivOp(c)) {
                ++i;
                auto rhs = unary();
                if (!rhs) return std::nullopt;
                if (isMulOp(c)) {
                    r = mul(r, *rhs);
                } else {
                    auto q = div(r, *rhs);
                    if (!q) { err = "Division durch einen Summenterm kann ich nicht vereinfachen"; return std::nullopt; }
                    r = *q;
                }
            } else if (c == '(' || c.isLetter() || c.isDigit()) {
                // implizite Multiplikation: 2a, 3(a+b), ab, (a+b)(a-b)
                auto rhs = power();
                if (!rhs) return std::nullopt;
                r = mul(r, *rhs);
            } else {
                return r;
            }
        }
    }

    std::optional<Poly> unary() {
        QChar c = peek();
        if (isMinus(c)) { ++i; auto u = unary(); if (!u) return std::nullopt; return neg(*u); }
        if (c == '+') { ++i; return unary(); }
        return power();
    }

    std::optional<Poly> power() {
        auto b = primary();
        if (!b) return std::nullopt;
        QChar c = peek();
        if (c == '^') {
            ++i;
            auto e = unary();
            if (!e) return std::nullopt;
            auto p = math::power(*b, *e);
            if (!p) { err = "Nur ganzzahlige Hochzahlen"; return std::nullopt; }
            return p;
        }
        if (c == QChar(0x00B2)) { ++i; return mul(*b, *b); }
        if (c == QChar(0x00B3)) { ++i; return mul(mul(*b, *b), *b); }
        return b;
    }

    std::optional<Poly> primary() {
        QChar c = peek();
        if (c.isNull()) { err = "Ausdruck unvollständig"; return std::nullopt; }
        if (c == '(' || c == '[') {
            QChar close = c == '(' ? ')' : ']';
            ++i;
            auto e = expr();
            if (!e) return std::nullopt;
            if (peek() != close) { err = "Klammer fehlt"; return std::nullopt; }
            ++i;
            return e;
        }
        if (c.isDigit() || ((c == '.' || c == ',') && i + 1 < s.size() && s[i + 1].isDigit())) {
            __int128 num = 0, den = 1;
            bool frac = false;
            int digits = 0;
            while (i < s.size()) {
                QChar d = s[i];
                if (d.isDigit()) {
                    num = num * 10 + d.digitValue();
                    if (frac) den *= 10;
                    if (++digits > 17) { err = "Zahl zu lang"; return std::nullopt; }
                    ++i;
                } else if ((d == '.' || d == ',') && !frac && i + 1 < s.size() && s[i + 1].isDigit()) {
                    frac = true;
                    ++i;
                } else {
                    break;
                }
            }
            return Poly::constant(Rational((long long)num, (long long)den));
        }
        if (c.isLetter()) { ++i; return Poly::variable(c); }
        err = QString("Unerwartetes Zeichen '%1'").arg(c);
        return std::nullopt;
    }
};

} // namespace

std::optional<Poly> parse(const QString &text, QString *error) {
    Parser p;
    p.s = text;
    try {
        auto r = p.expr();
        if (r && p.peek().isNull()) return r;
        if (r) p.err = QString("Unerwartetes Zeichen '%1'").arg(p.peek());
    } catch (const std::exception &e) {
        p.err = QString::fromUtf8(e.what());
    }
    if (error) *error = p.err;
    return std::nullopt;
}

// ---------- Ausgabe ----------

Style detectStyle(const QString &text) {
    Style st;
    QString t = text.trimmed();
    st.spaced = t.contains(' ');
    // Komma als Dezimaltrenner nur, wenn es zwischen Ziffern steht
    for (int i = 1; i + 1 < t.size(); ++i)
        if (t[i] == ',' && t[i - 1].isDigit() && t[i + 1].isDigit()) st.comma = true;
    return st;
}

static QString decimalOrFraction(long long n, long long d, const Style &st) {
    // abbrechende Dezimalzahl? (Nenner nur aus 2en und 5en)
    long long q = d;
    int twos = 0, fives = 0;
    while (q % 2 == 0) { q /= 2; ++twos; }
    while (q % 5 == 0) { q /= 5; ++fives; }
    if (q != 1) return QString("%1/%2").arg(n).arg(d);
    int places = std::max(twos, fives);
    if (places > 12) return QString("%1/%2").arg(n).arg(d);
    __int128 scale = 1;
    for (int k = 0; k < places; ++k) scale *= 10;
    __int128 v = (__int128)n * (scale / d);
    bool negv = v < 0;
    if (negv) v = -v;
    QString digits;
    if (v == 0) digits = "0";
    while (v > 0) { digits.prepend(QChar('0' + int(v % 10))); v /= 10; }
    while (digits.size() <= places) digits.prepend('0');
    QString res = digits;
    if (places > 0) res.insert(res.size() - places, st.comma ? ',' : '.');
    return (negv ? "-" : "") + res;
}

QString formatNumber(Rational r, const Style &st) {
    if (r.isInteger()) return QString::number(r.n);
    return decimalOrFraction(r.n, r.d, st);
}

static QString varPart(const Mono &m, bool positive) {
    QString s;
    for (auto &[v, e] : m) {
        if (positive ? e <= 0 : e >= 0) continue;
        int a = e < 0 ? -e : e;
        s += v;
        if (a != 1) s += "^" + QString::number(a);
    }
    return s;
}

static int factorCount(const Mono &m, bool positive) {
    int c = 0;
    for (auto &[v, e] : m)
        if (positive ? e > 0 : e < 0) ++c;
    return c;
}

QString format(const Poly &p, const Style &st) {
    if (p.terms.empty()) return "0";
    QString out;
    bool first = true;
    for (auto &t : p.terms) {
        bool negative = t.coef.n < 0;
        long long an = negative ? -t.coef.n : t.coef.n;
        long long ad = t.coef.d;
        QString numVars = varPart(t.mono, true);
        QString denVars = varPart(t.mono, false);

        QString body;
        if (denVars.isEmpty() && (ad == 1 || numVars.isEmpty())) {
            // einfache Zahl oder ganzzahliger Koeffizient: 3a, a, 0,5, 1/3
            QString c = formatNumber(Rational(an, ad), st);
            if (numVars.isEmpty()) body = c;
            else body = (an == 1 && ad == 1) ? numVars : c + numVars;
        } else {
            QString num = (an == 1 && !numVars.isEmpty()) ? numVars : QString::number(an) + numVars;
            QString den = (ad == 1 ? QString() : QString::number(ad)) + denVars;
            int dfac = (ad == 1 ? 0 : 1) + factorCount(t.mono, false);
            if (dfac > 1) den = "(" + den + ")";
            body = num + "/" + den;
        }

        if (first) {
            out = (negative ? "-" : "") + body;
            first = false;
        } else if (st.spaced) {
            out += (negative ? " - " : " + ") + body;
        } else {
            out += (negative ? "-" : "+") + body;
        }
    }
    return out;
}

static bool isPlainNumber(const QString &s) {
    QString t = s.trimmed();
    if (t.startsWith('-')) t = t.mid(1);
    if (t.isEmpty()) return false;
    for (QChar c : t)
        if (!c.isDigit() && c != '.' && c != ',') return false;
    return true;
}

std::optional<QString> evaluate(const QString &expr, const Style &st) {
    if (expr.trimmed().isEmpty() || isPlainNumber(expr)) return std::nullopt;
    auto p = parse(expr);
    if (!p || !p->isConstant()) return std::nullopt;
    Rational v = p->constantValue();
    QString res = formatNumber(v, st);
    QString compact = expr;
    compact.remove(' ');
    if (res == compact) {
        // schon gekürzter Bruch wie 10/3: gerundeten Wert vorschlagen
        double x = double(v.n) / double(v.d);
        res = QString::number(x, 'f', 4);
        while (res.endsWith('0')) res.chop(1);
        if (st.comma) res.replace('.', ',');
        res = QString::fromUtf8("≈ ") + res;
    }
    return res;
}

std::optional<QString> transform(const QString &equation, const QString &opText, QString *error) {
    auto fail = [&](const QString &m) -> std::optional<QString> {
        if (error) *error = m;
        return std::nullopt;
    };

    QStringList sides = equation.split('=');
    if (sides.size() < 2) return fail("Keine Gleichung gefunden");
    Style st = detectStyle(equation);

    QString op = opText.trimmed();
    if (op.isEmpty()) return fail("Nach | fehlt die Umformung, z.B. | -b");
    QChar kind = op[0];
    QString arg = op.mid(1).trimmed();
    if (kind == QChar(0x2212) || kind == QChar(0x2013)) kind = '-';
    if (kind == QChar(0x00B7) || kind == QChar(0x00D7) || kind == QChar(0x22C5)) kind = '*';
    if (kind == ':' || kind == QChar(0x00F7)) kind = '/';
    if (kind != '+' && kind != '-' && kind != '*' && kind != '/' && kind != '^')
        return fail("Umformung muss mit + - * / : oder ^ beginnen");

    QString perr;
    auto a = parse(arg, &perr);
    if (!a) return fail("Umformung: " + perr);

    QStringList outSides;
    try {
        for (const QString &side : sides) {
            auto p = parse(side, &perr);
            if (!p) return fail("Gleichung: " + perr);
            Poly r;
            switch (kind.unicode()) {
            case '+': r = add(*p, *a); break;
            case '-': r = add(*p, neg(*a)); break;
            case '*': r = mul(*p, *a); break;
            case '^': {
                auto q = power(*p, *a);
                if (!q) return fail("Nur ganzzahlige Hochzahlen");
                r = *q;
                break;
            }
            case '/': {
                if (a->terms.empty()) return fail("Division durch 0");
                auto q = div(*p, *a);
                if (q) {
                    r = *q;
                } else {
                    // nicht vereinfachbar: als Bruch stehen lassen
                    QString num = format(*p, st), den = format(*a, st);
                    if (p->terms.size() > 1) num = "(" + num + ")";
                    outSides << num + "/(" + den + ")";
                    continue;
                }
                break;
            }
            }
            outSides << format(r, st);
        }
    } catch (const std::exception &e) {
        return fail(QString::fromUtf8(e.what()));
    }
    return outSides.join(st.spaced ? " = " : "=");
}

} // namespace math
