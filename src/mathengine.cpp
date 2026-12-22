#include "mathengine.h"

#include <QRegularExpression>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <complex>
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

// ganzzahlige n-te Wurzel, falls exakt
static std::optional<long long> iroot(long long x, int n) {
    if (x < 0) {
        if (n % 2 == 0) return std::nullopt;
        auto r = iroot(-x, n);
        if (!r) return std::nullopt;
        return -*r;
    }
    long long g = llround(std::pow(double(x), 1.0 / n));
    for (long long c = std::max(0LL, g - 2); c <= g + 2; ++c) {
        __int128 p = 1;
        for (int i = 0; i < n && p <= x; ++i) p *= c;
        if (p == x) return c;
    }
    return std::nullopt;
}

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

static Poly add(const Poly &a, const Poly &b) {
    Poly r = a;
    for (auto &t : b.terms) addTerm(r, t);
    return r;
}

static Poly neg(const Poly &a) {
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

static Poly mul(const Poly &a, const Poly &b) {
    Poly r;
    for (auto &x : a.terms)
        for (auto &y : b.terms)
            addTerm(r, {mulMono(x.mono, y.mono), x.coef * y.coef});
    return r;
}

static std::optional<Poly> div(const Poly &a, const Poly &b) {
    if (b.terms.empty()) throw std::domain_error("Division durch 0");
    if (b.terms.size() != 1) {
        // a ist ein Vielfaches von b, z.B. (2a+2b)/(a+b)
        if (a.terms.size() == b.terms.size() && !a.terms.empty()) {
            for (auto &ta : a.terms) {
                if (ta.mono != b.terms[0].mono) continue;
                Rational f = ta.coef / b.terms[0].coef;
                if (add(a, neg(mul(b, Poly::constant(f)))).terms.empty()) return Poly::constant(f);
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
    if (n > 1000 || n < -1000) return std::nullopt;
    // (x+y)^64 nicht ausmultiplizieren: niemand will 65 Summanden mit Riesenzahlen
    if (base.terms.size() > 1 && (n > 12 || n < -12)) return std::nullopt;
    Poly r = Poly::constant(Rational(1));
    for (long long i = 0; i < (n < 0 ? -n : n); ++i) r = mul(r, base);
    if (n < 0) return div(Poly::constant(Rational(1)), r);
    return r;
}

// exakte n-te Wurzel eines Einzelterms: √(16x²) = 4x
static std::optional<Poly> root(const Poly &x, int n) {
    if (n < 2) return std::nullopt;
    if (x.terms.empty()) return Poly{};
    if (x.terms.size() != 1) return std::nullopt;
    const Term &t = x.terms[0];
    auto rn = iroot(t.coef.n, n), rd = iroot(t.coef.d, n);
    if (!rn || !rd) return std::nullopt;
    Term r;
    r.coef = Rational(*rn, *rd);
    for (auto &[v, e] : t.mono) {
        if (e % n) return std::nullopt;
        r.mono[v] = e / n;
    }
    Poly p;
    p.terms.push_back(r);
    return p;
}

// ---------- Parser ----------

static NodeP mk(Node::Kind k, NodeP a = nullptr, NodeP b = nullptr) {
    auto n = std::make_shared<Node>();
    n->kind = k;
    n->a = a;
    n->b = b;
    return n;
}

static NodeP mkVar(const QString &name) {
    auto n = mk(Node::Var);
    n->name = name;
    n->var = name[0];
    return n;
}

static NodeP mkNum(Rational r) {
    auto n = mk(Node::Num);
    n->num = r;
    return n;
}

namespace {

const QChar SQRT(0x221A), CBRT(0x221B), QDRT(0x221C), PI(0x03C0);

struct Parser {
    QString s;
    int i = 0;
    QString err;

    // & markiert globale Variablen (&a=5) und gehört nicht zur Rechnung
    void skip() { while (i < s.size() && (s[i].isSpace() || s[i] == '&')) ++i; }
    QChar peek() { skip(); return i < s.size() ? s[i] : QChar(); }

    static bool isMulOp(QChar c) {
        return c == '*' || c == QChar(0x00B7) || c == QChar(0x00D7) || c == QChar(0x22C5);
    }
    static bool isDivOp(QChar c) { return c == '/' || c == ':' || c == QChar(0x00F7); }
    static bool isMinus(QChar c) { return c == '-' || c == QChar(0x2212) || c == QChar(0x2013); }
    static bool startsAtom(QChar c) {
        return c == '(' || c == '[' || c.isLetter() || c.isDigit() || c == SQRT || c == CBRT || c == QDRT;
    }

    NodeP expr() {
        NodeP r = term();
        while (r) {
            QChar c = peek();
            if (c == '+' || isMinus(c)) {
                ++i;
                NodeP rhs = term();
                if (!rhs) return nullptr;
                r = mk(c == '+' ? Node::Add : Node::Sub, r, rhs);
            } else {
                break;
            }
        }
        return r;
    }

    NodeP term() {
        NodeP r = unary();
        while (r) {
            QChar c = peek();
            if (isMulOp(c) || isDivOp(c) || c == QChar(0x2220)) {
                ++i;
                NodeP rhs = unary();
                if (!rhs) return nullptr;
                r = mk(c == QChar(0x2220) ? Node::Polar : isMulOp(c) ? Node::Mul : Node::Div, r, rhs);
            } else if (startsAtom(c)) {
                // implizite Multiplikation: 2a, 3(a+b), ab, 2√3
                NodeP rhs = power();
                if (!rhs) return nullptr;
                r = mk(Node::Mul, r, rhs);
            } else {
                break;
            }
        }
        return r;
    }

    NodeP unary() {
        QChar c = peek();
        if (isMinus(c)) { ++i; NodeP u = unary(); return u ? mk(Node::Neg, u) : nullptr; }
        if (c == '+') { ++i; return unary(); }
        return power();
    }

    NodeP power() {
        NodeP b = primary();
        while (b) {
            QChar c = peek();
            if (c == '^') {
                ++i;
                NodeP e = unary();
                if (!e) return nullptr;
                b = mk(Node::Pow, b, e);
            } else if (c == QChar(0x00B2) || c == QChar(0x00B3)) {
                ++i;
                b = mk(Node::Pow, b, mkNum(Rational(c == QChar(0x00B2) ? 2 : 3)));
            } else if (c == QChar(0x00B0)) {
                ++i;
                b = mk(Node::Deg, b);
            } else {
                break;
            }
        }
        return b;
    }

    // Buchstaben und Ziffern am Stück ("xl", "rp1"). Endet vor einem Funktionsnamen
    // (xsin30 = x·sin30) und vor Ziffern mit Komma (a2.5 = a·2.5).
    QString readWord(bool stopAtFunc) {
        int st = i;
        while (i < s.size()) {
            QChar d = s[i];
            if (d.isLetter() && d != PI) {
                if (stopAtFunc && i > st) {
                    bool fn = false;
                    for (const QString &f : functionNames())
                        if (s.mid(i, f.size()).compare(f, Qt::CaseInsensitive) == 0) fn = true;
                    if (fn) break;
                }
                ++i;
            } else if (d.isDigit()) {
                int e = i;
                while (e < s.size() && s[e].isDigit()) ++e;
                if (e + 1 < s.size() && (s[e] == '.' || s[e] == ',') && s[e + 1].isDigit()) break;
                i = e;
            } else {
                break;
            }
        }
        return s.mid(st, i - st);
    }

    NodeP group(QChar close) {
        ++i;
        NodeP e = expr();
        if (!e) return nullptr;
        if (peek() != close) { err = "Klammer fehlt"; return nullptr; }
        ++i;
        return e;
    }

    NodeP primary() {
        QChar c = peek();
        if (c.isNull()) { err = "Ausdruck unvollständig"; return nullptr; }
        if (c == '(') return group(')');
        if (c == '[') return group(']');
        if (c == SQRT || c == CBRT || c == QDRT) {
            ++i;
            NodeP index = mkNum(Rational(c == SQRT ? 2 : c == CBRT ? 3 : 4));
            if (c == SQRT && peek() == '[') {
                index = group(']');
                if (!index) return nullptr;
            }
            NodeP rad = primary();
            if (!rad) return nullptr;
            return mk(Node::Root, index, rad);
        }
        if (c.isDigit() || ((c == '.' || c == ',') && i + 1 < s.size() && s[i + 1].isDigit())) {
            __int128 num = 0, den = 1;
            bool frac = false;
            int digits = 0; // ohne führende Nullen
            const int first = i;
            // Tausendergruppe: genau ein Leerzeichen und genau drei Ziffern (10 000)
            auto groupAt = [&](int p) {
                if (p + 3 >= s.size() || !s[p].isSpace()) return false;
                for (int k = 1; k <= 3; ++k)
                    if (!s[p + k].isDigit()) return false;
                return p + 4 >= s.size() || !s[p + 4].isDigit();
            };
            bool grouped = false;
            while (i < s.size()) {
                QChar d = s[i];
                if (d.isDigit()) {
                    ++i;
                    if (digits > 0 || d != '0') ++digits;
                    if (frac && digits > 17) continue; // genauer rechnet hier nichts
                    num = num * 10 + d.digitValue();
                    if (frac) den *= 10;
                    if (digits > 19 || den > (__int128)1000000000000000000LL) { err = "Zahl zu lang"; return nullptr; }
                } else if ((d == '.' || d == ',') && !frac && i + 1 < s.size() && s[i + 1].isDigit()) {
                    frac = true;
                    ++i;
                } else if (!frac && s[first] != '0' && (grouped || i - first <= 3) && groupAt(i)) {
                    grouped = true;
                    ++i;
                } else {
                    break;
                }
            }
            // "1 2+3": zwei Zahlen ohne Rechenzeichen sind ein Tippfehler, kein Malnehmen
            int nx = i;
            while (nx < s.size() && s[nx].isSpace()) ++nx;
            if (nx > i && nx < s.size() && s[nx].isDigit()) {
                err = "Zwischen zwei Zahlen fehlt ein Rechenzeichen";
                return nullptr;
            }
            return mkNum(make(num, den));
        }
        if (c == PI) { ++i; return mk(Node::Pi); }
        if (c == ':' && i + 1 < s.size() && s[i + 1].isLetter() && s[i + 1] != PI) {
            // ":xl" = x·l, auch wenn xl ein Name ist
            ++i;
            auto n = mk(Node::Word);
            n->name = readWord(false);
            n->func = "split";
            return n;
        }
        if (c.isLetter()) {
            // Funktion? (längster Name zuerst)
            for (const QString &f : functionNames()) {
                if (s.mid(i, f.size()).compare(f, Qt::CaseInsensitive) != 0) continue;
                i += f.size();
                // log2(8): die Ziffern direkt hinter log sind die Basis
                NodeP logBase;
                if (f == "log" && i < s.size() && s[i].isDigit()) {
                    int e = i;
                    while (e < s.size() && s[e].isDigit()) ++e;
                    if (e < s.size() && s[e] == '(' && e - i <= 9) {
                        logBase = mkNum(Rational(s.mid(i, e - i).toLongLong()));
                        i = e;
                    }
                }
                NodeP arg;
                if (peek() == '(') arg = group(')');
                else arg = power(); // sin 30°, ln x
                if (!arg) { if (err.isEmpty()) err = f + ": Argument fehlt"; return nullptr; }
                auto n = mk(Node::Func, arg);
                n->func = f.toLower();
                if (n->func == "sqrt") { n->kind = Node::Root; n->a = mkNum(Rational(2)); n->b = arg; }
                if (logBase) {
                    auto bn = mk(Node::Func, logBase);
                    bn->func = n->func;
                    return mk(Node::Div, n, bn);
                }
                return n;
            }
            QString w = readWord(true);
            if (w.size() == 1) return mkVar(w);
            auto n = mk(Node::Word);
            n->name = w;
            return n;
        }
        err = QString("Unerwartetes Zeichen '%1' (U+%2)").arg(c).arg(int(c.unicode()), 4, 16, QChar('0'));
        return nullptr;
    }
};

} // namespace

NodeP parse(const QString &text, QString *error) {
    Parser p;
    p.s = text;
    NodeP r;
    try {
        r = p.expr();
        if (r && !p.peek().isNull()) {
            p.err = QString("Unerwartetes Zeichen '%1' (U+%2)").arg(p.peek()).arg(int(p.peek().unicode()), 4, 16, QChar('0'));
            r = nullptr;
        }
    } catch (const std::exception &e) {
        p.err = QString::fromUtf8(e.what());
        r = nullptr;
    }
    if (!r && error) *error = p.err;
    return r;
}

// ---------- Auswerten ----------

QStringList splitWord(const QString &w, const Defs &defs) {
    QStringList out;
    int p = 0;
    while (p < w.size()) {
        if (w[p].isDigit()) {
            int e = p;
            while (e < w.size() && w[e].isDigit()) ++e;
            out << w.mid(p, e - p);
            p = e;
            continue;
        }
        int best = 1;
        for (auto &[k, v] : defs)
            if (k.size() > best && w.mid(p, k.size()) == k) best = k.size();
        out << w.mid(p, best);
        p += best;
    }
    return out;
}

static NodeP numberNode(const QString &digits) {
    long long v = 0;
    for (QChar c : digits) {
        if (v > 99999999999999999LL / 10) return nullptr; // Zahl zu lang
        v = v * 10 + c.digitValue();
    }
    return mkNum(Rational(v));
}

// Word ("xl") in Namen/Buchstaben auflösen; eine Hochzahl/° hinter dem Wort gehört nur
// zum letzten Teil: xl² = x·l² (wenn xl kein Name ist).
static bool needsResolve(const NodeP &n) {
    return n && (n->kind == Node::Word ||
                 ((n->kind == Node::Pow || n->kind == Node::Deg) && n->a && n->a->kind == Node::Word));
}

static NodeP resolve(const NodeP &n, const Defs &defs) {
    const bool wrap = n->kind != Node::Word;
    const NodeP &w = wrap ? n->a : n;
    QStringList parts;
    if (w->func == "split") {
        for (const QString &t : splitWord(w->name, {})) parts << t;
    } else {
        parts = splitWord(w->name, defs);
    }
    std::vector<NodeP> f;
    for (const QString &t : parts) {
        f.push_back(t[0].isDigit() ? numberNode(t) : mkVar(t));
        if (!f.back()) return nullptr;
    }
    if (wrap) {
        auto last = std::make_shared<Node>(*n);
        last->a = f.back();
        f.back() = last;
    }
    NodeP r = f[0];
    for (size_t k = 1; k < f.size(); ++k) r = mk(Node::Mul, r, f[k]);
    return r;
}

static std::optional<Poly> polyRec(const NodeP &n, const Defs &defs) {
    if (needsResolve(n)) {
        NodeP r = resolve(n, defs);
        if (!r) return std::nullopt;
        return polyRec(r, defs);
    }
    switch (n->kind) {
    case Node::Num: return Poly::constant(n->num);
    case Node::Var: {
        auto it = defs.find(n->name);
        if (it == defs.end()) {
            if (n->name.size() != 1) return std::nullopt;
            return Poly::variable(n->var);
        }
        if (!it->second.exact) return std::nullopt;
        return Poly::constant(it->second.r);
    }
    case Node::Pi: return std::nullopt;
    case Node::Func: return std::nullopt;
    case Node::Deg: {
        if (!degrees()) return std::nullopt;
        return polyRec(n->a, defs);
    }
    case Node::Neg: {
        auto a = polyRec(n->a, defs);
        if (!a) return std::nullopt;
        return neg(*a);
    }
    default: break;
    }
    auto a = polyRec(n->a, defs);
    auto b = polyRec(n->b, defs);
    if (!a || !b) return std::nullopt;
    switch (n->kind) {
    case Node::Add: return add(*a, *b);
    case Node::Sub: return add(*a, neg(*b));
    case Node::Mul: return mul(*a, *b);
    case Node::Div: return div(*a, *b);
    case Node::Pow: return power(*a, *b);
    case Node::Root: {
        // a = Index, b = Radikand
        if (!a->isConstant() || !a->constantValue().isInteger()) return std::nullopt;
        long long k = a->constantValue().n;
        if (k < 2 || k > 64) return std::nullopt;
        return root(*b, int(k));
    }
    default: return std::nullopt;
    }
}

std::optional<Poly> toPoly(const NodeP &n, const Defs &defs) {
    if (!n) return std::nullopt;
    try {
        return polyRec(n, defs);
    } catch (const std::exception &) {
        return std::nullopt;
    }
}

// Gleitkommazahl mit Fehlerschranke: hebt sich beim + oder - alles bis auf Rundungsrauschen
// weg, ist das Ergebnis genau 0. Sonst wäre 1/(√2·√2-2) = 2251799813685248.
namespace {
struct Approx {
    double v = 0, e = 0;
};
}

static const double EPS = 2.3e-16;

// a+b, wobei Rundungsrauschen zu 0 wird. Nur wenn sich a und b wirklich wegheben: bei
// sin(10^18)+1 ist der Fehler auch groß, das Ergebnis aber nicht 0.
static double sum(double a, double b, double err) {
    const double v = a + b;
    return std::fabs(v) <= 8 * err && std::fabs(v) <= 1e-9 * (std::fabs(a) + std::fabs(b)) ? 0.0 : v;
}

static std::optional<Approx> approx(const NodeP &n, const Defs &defs) {
    if (!n) return std::nullopt;
    auto ok = [](double v, double e) -> std::optional<Approx> {
        if (!std::isfinite(v)) return std::nullopt;
        return Approx{v, (std::isfinite(e) ? e : 0) + EPS * std::fabs(v)};
    };
    auto rational = [&](Rational r) -> std::optional<Approx> {
        const long long lim = 1LL << 53;
        if (r.isInteger() && r.n < lim && r.n > -lim) return Approx{double(r.n), 0};
        return ok(r.toDouble(), 0);
    };
    if (needsResolve(n)) {
        NodeP r = resolve(n, defs);
        if (!r) return std::nullopt;
        return approx(r, defs);
    }
    switch (n->kind) {
    case Node::Num: return rational(n->num);
    case Node::Pi: return ok(M_PI, 0);
    case Node::Var: {
        auto it = defs.find(n->name);
        if (it == defs.end()) return std::nullopt;
        return it->second.exact ? rational(it->second.r) : ok(it->second.d, 3 * EPS * std::fabs(it->second.d));
    }
    case Node::Neg: {
        auto a = approx(n->a, defs);
        if (!a) return std::nullopt;
        return Approx{-a->v, a->e};
    }
    case Node::Deg: {
        auto a = approx(n->a, defs);
        if (!a) return std::nullopt;
        if (degrees()) return a;
        return ok(a->v * M_PI / 180.0, a->e * M_PI / 180.0);
    }
    case Node::Func: {
        auto a = approx(n->a, defs);
        if (!a) return std::nullopt;
        double x = a->v;
        const double toRad = degrees() ? M_PI / 180.0 : 1.0;
        const QString &f = n->func;
        double r, slope = 1; // slope: wie stark ein Fehler in x durchschlägt
        auto trig = [&](double v) { // Rundungsrauschen weg: sin(180°) = 0
            return std::fabs(v) < 1e-12 ? 0.0 : v;
        };
        const double radErr = toRad * a->e + EPS * std::fabs(x * toRad);
        auto unit = [&] { // 1.0000000000000002 aus √2·√2/2 ist 1
            if (std::fabs(x) > 1 && std::fabs(x) - 1 <= 8 * a->e) x = x > 0 ? 1 : -1;
            slope = 1 / std::sqrt(std::max(1 - x * x, 1e-15)) / toRad;
            return x >= -1 && x <= 1;
        };
        // sin(10^18): schon die letzte Stelle des Winkels ist mehr als eine Umdrehung
        if ((f == "sin" || f == "cos" || f == "tan" || f == "cot") && radErr > 1e-4) return std::nullopt;
        if (f == "sin") return ok(trig(std::sin(x * toRad)), radErr);
        else if (f == "cos") return ok(trig(std::cos(x * toRad)), radErr);
        else if (f == "tan") {
            double c = std::cos(x * toRad);
            if (std::fabs(c) < 1e-12) return std::nullopt; // tan(90°) gibt es nicht
            r = trig(std::sin(x * toRad) / c);
            return ok(r, (1 + r * r) * radErr);
        } else if (f == "cot") {
            double sn = std::sin(x * toRad);
            if (std::fabs(sn) < 1e-12) return std::nullopt;
            r = trig(std::cos(x * toRad) / sn);
            return ok(r, (1 + r * r) * radErr);
        } else if (f == "arcsin" || f == "asin") { if (!unit()) return std::nullopt; r = std::asin(x) / toRad; }
        else if (f == "arccos" || f == "acos") { if (!unit()) return std::nullopt; r = std::acos(x) / toRad; }
        else if (f == "arctan" || f == "atan") { r = std::atan(x) / toRad; slope = 1 / toRad; }
        else if (f == "sinh") { r = std::sinh(x); slope = std::cosh(x); }
        else if (f == "cosh") { r = std::cosh(x); slope = std::fabs(std::sinh(x)); }
        else if (f == "tanh") r = std::tanh(x);
        else if (f == "ln") { if (x <= 0) return std::nullopt; r = std::log(x); slope = 1 / x; }
        else if (f == "log" || f == "lg") { if (x <= 0) return std::nullopt; r = std::log10(x); slope = 1 / x; }
        else if (f == "exp") { r = std::exp(x); slope = r * (1 + std::fabs(x)); }
        else if (f == "abs") r = std::fabs(x);
        else return std::nullopt;
        return ok(r, slope * a->e);
    }
    default: break;
    }
    auto a = approx(n->a, defs), b = approx(n->b, defs);
    if (!a || !b) return std::nullopt;
    const double av = std::fabs(a->v), bv = std::fabs(b->v);
    switch (n->kind) {
    case Node::Add: return ok(sum(a->v, b->v, a->e + b->e), a->e + b->e);
    case Node::Sub: return ok(sum(a->v, -b->v, a->e + b->e), a->e + b->e);
    case Node::Mul: return ok(a->v * b->v, av * b->e + bv * a->e);
    case Node::Div:
        if (b->v == 0) return std::nullopt;
        return ok(a->v / b->v, (a->e + av / bv * b->e) / bv);
    case Node::Pow: {
        double r = std::pow(a->v, b->v);
        if (av == 0) return ok(r, 0);
        double l = std::fabs(std::log(av));
        return ok(r, std::fabs(r) * (bv * a->e / av + l * b->e + EPS * bv * l));
    }
    case Node::Root: {
        double k = a->v, x = b->v;
        if (k < 1) return std::nullopt;
        bool neg = x < 0;
        if (neg) {
            bool oddInt = std::fabs(k - std::round(k)) < 1e-12 && (long long)std::round(k) % 2 == 1;
            if (!oddInt) return std::nullopt;
        }
        double r = std::pow(bv, 1.0 / k);
        return ok(neg ? -r : r, bv == 0 ? 0 : r * (b->e / (k * bv) + EPS));
    }
    default: return std::nullopt;
    }
}

std::optional<double> toDouble(const NodeP &n, const Defs &defs) {
    auto a = approx(n, defs);
    if (!a) return std::nullopt;
    return a->v;
}

// Kommt im Ausdruck eine Variable vor, die aus Kommazahlen berechnet wurde?
static bool usesDecimalVar(const NodeP &n, const Defs &defs) {
    if (!n) return false;
    auto isDec = [&](const QString &name) {
        auto it = defs.find(name);
        return it != defs.end() && it->second.decimal;
    };
    if (n->kind == Node::Var) return isDec(n->name);
    if (n->kind == Node::Word) {
        for (const QString &t : splitWord(n->name, n->func == "split" ? Defs{} : defs))
            if (isDec(t)) return true;
        return false;
    }
    return usesDecimalVar(n->a, defs) || usesDecimalVar(n->b, defs);
}

static bool hasDecimal(const QString &text) {
    static const QRegularExpression re("\\d[.,]\\d");
    return text.contains(re);
}

// ---------- Komplexe Zahlen: i (wenn nicht als Variable definiert) und r∠φ ----------

using Cx = std::complex<double>;

static std::optional<Cx> toComplex(const NodeP &n, const Defs &defs) {
    if (!n) return std::nullopt;
    auto ok = [](Cx v) -> std::optional<Cx> {
        if (std::isfinite(v.real()) && std::isfinite(v.imag())) return v;
        return std::nullopt;
    };
    const double toRad = degrees() ? M_PI / 180.0 : 1.0;
    if (needsResolve(n)) {
        NodeP r = resolve(n, defs);
        if (!r) return std::nullopt;
        return toComplex(r, defs);
    }
    switch (n->kind) {
    case Node::Num: return Cx(n->num.toDouble(), 0);
    case Node::Pi: return Cx(M_PI, 0);
    case Node::Var: {
        auto it = defs.find(n->name);
        if (it != defs.end()) return Cx(it->second.exact ? it->second.r.toDouble() : it->second.d, 0);
        if (n->name == "i") return Cx(0, 1);
        return std::nullopt;
    }
    case Node::Neg: {
        auto a = toComplex(n->a, defs);
        if (!a) return std::nullopt;
        return -*a;
    }
    case Node::Deg: {
        auto a = toComplex(n->a, defs);
        if (!a) return std::nullopt;
        return degrees() ? *a : *a * (M_PI / 180.0);
    }
    case Node::Func: {
        auto a = toComplex(n->a, defs);
        if (!a) return std::nullopt;
        if (n->func == "abs") return Cx(std::abs(*a), 0);
        if (std::fabs(a->imag()) > 1e-12) return std::nullopt; // Funktionen nur für reelle Zahlen
        // reelles Argument (auch wenn es i enthält, z.B. sin(i·i)): als Zahl einsetzen
        Defs x;
        x["#"] = Value{false, Rational(0), a->real()};
        auto f = std::make_shared<Node>(*n);
        f->a = mkVar("#");
        auto d = toDouble(f, x);
        if (!d) return std::nullopt;
        return Cx(*d, 0);
    }
    default: break;
    }
    auto a = toComplex(n->a, defs), b = toComplex(n->b, defs);
    if (!a || !b) return std::nullopt;
    switch (n->kind) {
    case Node::Add: case Node::Sub: {
        const Cx c = n->kind == Node::Add ? *b : -*b;
        // Rundungsrauschen weg, wie bei approx()
        return ok(Cx(sum(a->real(), c.real(), EPS * (std::fabs(a->real()) + std::fabs(c.real()))),
                     sum(a->imag(), c.imag(), EPS * (std::fabs(a->imag()) + std::fabs(c.imag())))));
    }
    case Node::Mul: return ok(*a * *b);
    case Node::Div: if (std::abs(*b) == 0) return std::nullopt; return ok(*a / *b);
    case Node::Pow: {
        // ganze Hochzahlen exakt durch Multiplizieren (i^2 = -1 ohne Rundungsrauschen)
        if (std::fabs(b->imag()) < 1e-12 && std::fabs(b->real() - std::round(b->real())) < 1e-12 &&
            std::fabs(b->real()) <= 64) {
            long long k = (long long)std::round(b->real());
            Cx r(1, 0), base = k < 0 ? Cx(1, 0) / *a : *a;
            for (long long j = 0; j < std::llabs(k); ++j) r *= base;
            return ok(r);
        }
        return ok(std::pow(*a, *b));
    }
    case Node::Root: {
        if (std::fabs(a->imag()) > 1e-12 || a->real() < 1) return std::nullopt;
        if (std::fabs(b->imag()) < 1e-12 && b->real() < 0 && std::fabs(a->real() - 2) < 1e-12)
            return Cx(0, std::sqrt(-b->real())); // √-4 = 2i
        if (std::fabs(b->imag()) < 1e-12) {
            auto d = toDouble(n, defs);
            if (d) return Cx(*d, 0);
        }
        return ok(std::pow(*b, 1.0 / a->real()));
    }
    case Node::Polar: {
        if (std::fabs(a->imag()) > 1e-12 || std::fabs(b->imag()) > 1e-12) return std::nullopt;
        return ok(std::polar(a->real(), b->real() * toRad));
    }
    default: return std::nullopt;
    }
}

static bool hasNode(const NodeP &n, Node::Kind k, QChar var = QChar()) {
    if (!n) return false;
    if (n->kind == k && (var.isNull() || (n->var == var && n->name.size() == 1))) return true;
    if (k == Node::Var && n->kind == Node::Word && !var.isNull() && n->name.contains(var)) return true;
    return hasNode(n->a, k, var) || hasNode(n->b, k, var);
}

// ---------- Ausgabe ----------

static bool hasDivision(const QString &t) {
    return t.contains('/') || t.contains(':') || t.contains(QChar(0x00F7));
}

Style detectStyle(const QString &text) {
    Style st;
    st.fracParens = true;
    QString t = text.trimmed();
    st.spaced = t.contains(' ');
    for (int i = 1; i + 1 < t.size(); ++i)
        if (t[i] == ',' && t[i - 1].isDigit() && t[i + 1].isDigit()) st.comma = true;
    st.decimal = hasDecimal(t);
    st.division = hasDivision(t);
    return st;
}

// Bruch zu groß zum Lesen (3019239802614623/250000000000000) -> lieber gerundet zeigen
static bool uglyFraction(long long n, long long d) {
    long long an = n < 0 ? -n : n;
    return d > 999 || an > 99999;
}

static bool terminates(long long d) {
    while (d % 2 == 0) d /= 2;
    while (d % 5 == 0) d /= 5;
    return d == 1;
}

static QString decimalOrFraction(long long n, long long d, const Style &st) {
    long long q = d;
    int twos = 0, fives = 0;
    while (q % 2 == 0) { q /= 2; ++twos; }
    while (q % 5 == 0) { q /= 5; ++fives; }
    auto frac = [&] {
        if (!st.fracParens) return QString("%1/%2").arg(n).arg(d);
        return (n < 0 ? QString("-") : QString()) + QString("(%1)/(%2)").arg(n < 0 ? -n : n).arg(d);
    };
    if (q != 1) return uglyFraction(n, d) ? formatApprox(double(n) / double(d), st) : frac();
    int places = std::max(twos, fives);
    if (places > 12) return formatApprox(double(n) / double(d), st); // 0.1234567*0.7654321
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

static QString trimZeros(QString t) {
    if (t.contains('.')) {
        while (t.endsWith('0')) t.chop(1);
        if (t.endsWith('.')) t.chop(1);
    }
    return t == "-0" ? QString("0") : t;
}

// 6.022*10^(23): sehr große und sehr kleine Zahlen. Ausgeschrieben wären die hinteren
// Ziffern erfunden (602200000000000094371840) oder es bliebe nur 0 übrig.
static QString formatPower10(double v, const Style &st) {
    const QStringList me = QString::number(v, 'e', std::max(decimals(), 4)).split('e');
    QString m = trimZeros(me[0]);
    if (st.comma) m.replace('.', ',');
    const QString p = "10^(" + QString::number(me[1].toInt()) + ")";
    return m == "1" ? p : m == "-1" ? "-" + p : m + "*" + p;
}

// v mit so vielen gültigen Ziffern statt Nachkommastellen (nur für |v| < 1)
static QString formatSignificant(double v, int digits, const Style &st) {
    const double av = std::fabs(v);
    if (av < 1e-6) return formatPower10(v, st);
    const int places = int(-std::floor(std::log10(av))) - 1 + std::max(digits, 1);
    QString res = trimZeros(QString::number(v, 'f', places));
    if (st.comma) res.replace('.', ',');
    return res;
}

QString formatApprox(double v, const Style &st) {
    if (std::fabs(v) >= 1e15) return formatPower10(v, st);
    QString res = trimZeros(QString::number(v, 'f', decimals()));
    // 1/30000 ist nicht 0 und 0.000141 nicht 0.0001: lieber mehr Nachkommastellen zeigen
    if (v != 0 && std::fabs(v) < 1 && (res == "0" || (decimals() > 0 && std::fabs(res.toDouble() - v) > 0.1 * std::fabs(v))))
        return formatSignificant(v, decimals(), st);
    if (st.comma) res.replace('.', ',');
    return res;
}

Value exactValue(Rational r, const NodeP &n, const QString &text, const Defs &defs) {
    return Value{true, r, r.toDouble(), hasDecimal(text) || usesDecimalVar(n, defs)};
}

QString formatValue(const Value &v, const Style &st) {
    if (!v.exact) return formatApprox(v.d, st);
    return v.decimal && !terminates(v.r.d) ? formatApprox(v.r.toDouble(), st) : formatNumber(v.r, st);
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
        // Kommazahl-Koeffizient (3.87x statt 387x/100) oder riesiger Bruch -> als Zahl davor.
        // Mit Kommazahlen gerechnet: auch 3.75x statt 15x/4 und 0.3324x statt 123x/370,
        // nur kleine Brüche (x/2, 10x/3) bleiben genau.
        const bool fin = terminates(ad);
        bool decCoef = ad != 1 && ((ad % 10 == 0 && fin) || uglyFraction(an, ad) ||
                                   (st.decimal && (fin ? an != 1 || ad > 10 || !st.division : an > 99 || ad > 12)));
        const Rational coef(an, ad);
        if (numVars.isEmpty() && denVars.isEmpty()) {
            body = decCoef && !fin ? formatApprox(coef.toDouble(), st) : formatNumber(coef, st);
        } else if (decCoef || (ad == 1 && denVars.isEmpty())) {
            // vor einer Variablen gültige Ziffern behalten: x/30000 ist nicht 0x
            QString c = fin && ad < 1000000000000LL ? formatNumber(coef, st)
                      : an < ad ? formatSignificant(coef.toDouble(), decimals(), st)
                                : formatApprox(coef.toDouble(), st);
            QString num = c == "1" && !numVars.isEmpty() ? numVars : c + numVars;
            body = denVars.isEmpty() ? num
                 : st.fracParens     ? "(" + num + ")/(" + denVars + ")"
                                     : num + "/" + (factorCount(t.mono, false) > 1 ? "(" + denVars + ")" : denVars);
        } else {
            QString num = (an == 1 && !numVars.isEmpty()) ? numVars : QString::number(an) + numVars;
            QString den = (ad == 1 ? QString() : QString::number(ad)) + denVars;
            int dfac = (ad == 1 ? 0 : 1) + factorCount(t.mono, false);
            if (st.fracParens) body = "(" + num + ")/(" + den + ")";
            else body = num + "/" + (dfac > 1 ? "(" + den + ")" : den);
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

static bool degMode = true;
void setDegrees(bool on) { degMode = on; }
static int decDigits = 4;
void setDecimals(int n) { decDigits = std::clamp(n, 0, 12); }
int decimals() { return decDigits; }
bool degrees() { return degMode; }

const QStringList &functionNames() {
    static const QStringList names = {"arcsin", "arccos", "arctan", "asin", "acos", "atan", "sinh", "cosh",
                                      "tanh", "sqrt", "sin", "cos", "tan", "cot", "exp", "abs", "log", "ln", "lg"};
    return names;
}

bool looksLikeText(const QString &s, const Defs &defs) {
    QString t = s;
    for (const QString &f : functionNames()) t.replace(f, "(", Qt::CaseInsensitive);
    // Buchstabenfolgen, die ganz aus definierten Namen bestehen ("abc", "xll"), sind kein Text
    if (!defs.empty()) {
        QString u;
        int k = 0;
        while (k < t.size()) {
            if (!t[k].isLetter() || t[k] == PI) { u += t[k++]; continue; }
            int e = k;
            while (e < t.size() && (t[e].isLetterOrNumber()) && t[e] != PI) ++e;
            QString w = t.mid(k, e - k);
            bool allDef = true;
            for (const QString &p : splitWord(w, defs))
                if (!p[0].isDigit() && !defs.count(p)) allDef = false;
            u += allDef ? QString("(") : w;
            k = e;
        }
        t = u;
    }
    int run = 0;
    for (QChar c : t) {
        run = (c.isLetter() && c != PI) ? run + 1 : 0;
        if (run >= 3) return true;
    }
    return false;
}

QString closeBrackets(const QString &s) {
    QString stack;
    for (QChar c : s) {
        if (c == '(') stack += ')';
        else if (c == '[') stack += ']';
        else if ((c == ')' || c == ']') && !stack.isEmpty() && stack.back() == c) stack.chop(1);
    }
    QString t = s;
    while (!t.isEmpty() && t.back().isSpace()) t.chop(1);
    std::reverse(stack.begin(), stack.end());
    return t + stack;
}

std::optional<QString> evaluate(const QString &exprIn, const Defs &defs, const Style &st) {
    QString expr = closeBrackets(exprIn);
    if (expr.trimmed().isEmpty() || isPlainNumber(expr)) return std::nullopt;
    NodeP n = parse(expr);
    if (!n) return std::nullopt;
    auto p = toPoly(n, defs);
    if (p && p->isConstant()) {
        Rational v = p->constantValue();
        // mit Kommazahlen gerechnet und kein endlicher Dezimalbruch (1.23/3.7) -> gerundet
        if (!terminates(v.d) && (hasDecimal(expr) || usesDecimalVar(n, defs))) return formatApprox(v.toDouble(), st);
        QString res = formatNumber(v, st);
        auto bare = [](QString x) { x.remove(' '); x.remove('('); x.remove(')'); return x; };
        if (bare(res) != bare(expr)) return res;
        return formatApprox(v.toDouble(), st); // 10/3 -> 3.3333
    }
    // komplexe Zahl: i ist die imaginäre Einheit (solange nicht als Variable definiert)
    bool polar = hasNode(n, Node::Polar);
    bool imag = !defs.count("i") && hasNode(n, Node::Var, 'i');
    if (polar || imag) {
        bool onlyI = true; // außer i keine unbekannten Variablen
        if (p)
            for (auto &t : p->terms)
                for (auto &[v, e] : t.mono)
                    if (v != 'i') onlyI = false;
        if (onlyI) {
            if (auto c = toComplex(n, defs)) {
                QString cart = formatComplex(*c, st);
                auto bare = [](QString x) { x.remove(' '); x.remove('('); x.remove(')'); x.replace("*", "·"); return x; };
                // schon in der Form a+bi -> Polarform anbieten: 67+76i -> 101.3163∠48.6013
                if (!polar && bare(cart) == bare(expr)) return formatPolar(*c, st);
                return cart;
            }
        }
    }
    if (p) return std::nullopt; // Variablen ohne Wert: nicht helfen
    auto d = toDouble(n, defs);
    if (!d) return std::nullopt;
    QString res = formatApprox(*d, st);
    // "6.022*10^(23)=": steht schon ausgerechnet da
    auto bare = [](QString x) { x.remove(' '); x.remove('('); x.remove(')'); return x; };
    if (res.contains('^') && bare(res) == bare(expr)) return std::nullopt;
    return res;
}

QString formatComplex(std::complex<double> c, const Style &st) {
    // sehr kleine Zahlen (0.00001i) nicht wegrunden, nur was gegen den anderen Teil verschwindet
    const double eps = std::min(0.5 * std::pow(10.0, -decimals()), 1e-3 * std::abs(c));
    double re = std::fabs(c.real()) < eps ? 0 : c.real();
    double im = std::fabs(c.imag()) < eps ? 0 : c.imag();
    if (im == 0) return formatApprox(re, st);
    QString sp = st.spaced ? " " : "";
    QString imAbs = formatApprox(std::fabs(im), st);
    QString imPart = (imAbs == "1" ? QString() : imAbs) + "i";
    if (re == 0) return (im < 0 ? "-" : "") + imPart;
    return formatApprox(re, st) + sp + (im < 0 ? "-" : "+") + sp + imPart;
}

QString formatPolar(std::complex<double> c, const Style &st) {
    double ang = std::arg(c) / (degrees() ? M_PI / 180.0 : 1.0);
    return formatApprox(std::abs(c), st) + QString(QChar(0x2220)) + formatApprox(ang, st);
}

// Gültiger Name: ein Buchstabe oder eine Folge wie "xl", "rp1", die der Parser am Stück liest
static bool validName(const QString &name) {
    if (name.isEmpty() || !name[0].isLetter() || name[0] == PI) return false;
    if (name.size() == 1) return true;
    NodeP n = parse(name);
    return n && n->kind == Node::Word && n->name == name;
}

std::optional<std::pair<QString, Value>> definition(const QString &lineIn, const Defs &defs) {
    QString line = lineIn;
    int bar = line.indexOf('|');
    if (bar >= 0) line = line.left(bar);
    QStringList parts = line.split('=');
    if (parts.size() < 2) return std::nullopt;
    QString name = parts[0].trimmed();
    name.remove('&').remove(' '); // "&a = 5" / "a& = 5": globale Variable a
    if (!validName(name)) {
        // Name weiter hinten: "∛(15/13)=a=1.0489" definiert a. Nur ein noch nicht
        // definierter Name, sonst ist "3=a" eine Gleichung zum Prüfen.
        name.clear();
        for (int k = 1; k < parts.size() && name.isEmpty(); ++k) {
            QString t = parts[k].trimmed();
            if (validName(t) && !defs.count(t)) name = t;
        }
        if (name.isEmpty()) return std::nullopt;
    }
    // die erste Seite, die sich ausrechnen lässt, ist die genaueste: "w=2π50=314.1593"
    // speichert 100π und nicht die gerundete 314.1593
    for (int k = 0; k < parts.size(); ++k) {
        QString side = parts[k].trimmed();
        if (side.isEmpty()) continue;
        if (QString(side).remove('&').remove(' ') == name) continue;
        NodeP n = parse(side);
        if (!n) continue;
        Value v;
        auto p = toPoly(n, defs);
        if (p && p->isConstant()) {
            return std::make_pair(name, exactValue(p->constantValue(), n, side, defs));
        }
        if (p) continue; // Variablen ohne Wert
        auto d = toDouble(n, defs);
        if (!d) continue;
        v.exact = false;
        v.d = *d;
        return std::make_pair(name, v);
    }
    return std::nullopt;
}

bool isGlobalDefinition(const QString &line) {
    int eq = line.indexOf('=');
    return eq > 0 && line.left(eq).contains('&');
}

static std::optional<QString> simplifyAtoms(const NodeP &n, const Style &st);

std::optional<QString> simplify(const QString &text) {
    // Wörter (3+ Buchstaben am Stück) sind Text, keine Rechnung
    if (looksLikeText(text)) return std::nullopt;
    Style st = detectStyle(text);
    // an = < > ≤ ≥ ≠ teilen, die Zeichen merken (5<2+21+1+3 -> 5<27)
    QString t = text;
    t.replace("<=", QString(QChar(0x2264))).replace(">=", QString(QChar(0x2265))).replace("!=", QString(QChar(0x2260)));
    auto isRel = [](QChar c) {
        return c == '=' || c == '<' || c == '>' || c == QChar(0x2264) || c == QChar(0x2265) || c == QChar(0x2260);
    };
    QStringList sides, rels;
    QString cur;
    for (QChar c : t) {
        if (isRel(c)) { sides << cur; rels << QString(c); cur.clear(); }
        else cur += c;
    }
    sides << cur;
    QString out;
    for (int k = 0; k < sides.size(); ++k) {
        if (sides[k].trimmed().isEmpty()) return std::nullopt;
        NodeP sn = parse(sides[k]);
        if (!sn) return std::nullopt;
        QString side;
        if (auto p = toPoly(sn, {})) side = format(*p, st);
        else if (auto v = evaluate(sides[k], {}, st)) side = *v; // log(2) -> 0.301 (keine Unbekannte)
        else if (auto a = simplifyAtoms(sn, st)) side = *a;      // log(2)+x+x -> log(2)+2x
        else return std::nullopt;
        if (k > 0) out += st.spaced ? " " + rels[k - 1] + " " : rels[k - 1];
        out += side;
    }
    return out;
}

// ---------- Teile, die keine Polynome sind (1.03^n, log(5), π, √2) ----------

static bool isSum(const NodeP &n) { return n && (n->kind == Node::Add || n->kind == Node::Sub); }

// Syntaxbaum zurück in Text (zum Wiedereinsetzen der Platzhalter)
static QString nodeText(const NodeP &n, const Style &st) {
    if (!n) return {};
    auto wrapSum = [&](const NodeP &x) { QString t = nodeText(x, st); return isSum(x) || x->kind == Node::Neg ? "(" + t + ")" : t; };
    switch (n->kind) {
    case Node::Num: {
        QString t = formatNumber(n->num, st);
        return t.contains('/') || t.contains('^') ? "(" + t + ")" : t;
    }
    case Node::Var: return n->name.isEmpty() ? QString(n->var) : n->name;
    case Node::Word: return (n->func == "split" ? ":" : "") + n->name;
    case Node::Pi: return QString(PI);
    case Node::Add: return nodeText(n->a, st) + "+" + nodeText(n->b, st);
    case Node::Sub: return nodeText(n->a, st) + "-" + wrapSum(n->b);
    case Node::Mul: {
        // 2n statt 2*n
        QString l = wrapSum(n->a), r = wrapSum(n->b);
        bool implicit = n->a->kind == Node::Num && n->a->num.isInteger() && !r.isEmpty() && (r[0].isLetter() || r[0] == SQRT);
        return l + (implicit ? "" : "*") + r;
    }
    case Node::Div: return "(" + nodeText(n->a, st) + ")/(" + nodeText(n->b, st) + ")";
    case Node::Neg: return "-" + wrapSum(n->a);
    case Node::Pow: {
        bool plain = n->a->kind == Node::Var || n->a->kind == Node::Pi || n->a->kind == Node::Word ||
                     (n->a->kind == Node::Num && n->a->num.n >= 0 && !nodeText(n->a, st).contains('/'));
        QString b = nodeText(n->a, st);
        return (plain ? b : "(" + b + ")") + "^(" + nodeText(n->b, st) + ")";
    }
    case Node::Root: {
        QString idx = nodeText(n->a, st);
        QString sign = idx == "2" ? QString(SQRT) : idx == "3" ? QString(CBRT) : idx == "4" ? QString(QDRT)
                                                  : QString(SQRT) + "[" + idx + "]";
        return sign + "(" + nodeText(n->b, st) + ")";
    }
    case Node::Func: return n->func + "(" + nodeText(n->a, st) + ")";
    case Node::Deg: return wrapSum(n->a) + QString(QChar(0x00B0));
    case Node::Polar: return nodeText(n->a, st) + QString(QChar(0x2220)) + nodeText(n->b, st);
    }
    return {};
}

const ushort ATOM0 = 0xE000; // Platzhalter-Buchstaben (privater Unicode-Bereich)

struct Atoms {
    QStringList text;
    std::vector<NodeP> node;
};

// Alles, was sich nicht als Polynom rechnen lässt, durch einen Platzhalter ersetzen:
// 5000*1.03^(n) -> 5000·A  (A = "1.03^(n)"); gleiche Teile bekommen denselben Platzhalter
static NodeP atomize(const NodeP &n, Atoms &atoms, const Style &st) {
    if (!n || toPoly(n, {})) return n;
    switch (n->kind) {
    case Node::Add: case Node::Sub: case Node::Mul: case Node::Div: case Node::Neg: case Node::Pow: {
        if (n->kind == Node::Pow) {
            auto e = toPoly(n->b, {});
            if (!e || !e->isConstant() || !e->constantValue().isInteger()) break; // 1.03^n bleibt ganz
        }
        auto c = std::make_shared<Node>(*n);
        c->a = atomize(n->a, atoms, st);
        if (n->kind != Node::Neg) c->b = atomize(n->b, atoms, st);
        if (!c->a || (n->kind != Node::Neg && !c->b)) return nullptr;
        if (n->kind != Node::Pow && n->kind != Node::Div) return c;
        if (toPoly(c, {})) return c;
        // durch 0 teilen (auch 0^(-1)) geht nicht
        if (auto z = toPoly(n->kind == Node::Div ? c->b : c->a, {}); z && z->terms.empty()) return nullptr;
        break; // 10^(-19), (x)/(x+1): als Ganzes mitnehmen
    }
    default: break;
    }
    QString t = nodeText(n, st);
    int k = atoms.text.indexOf(t);
    if (k < 0) { k = atoms.text.size(); atoms.text << t; atoms.node.push_back(n); }
    if (k > 200) return nullptr;
    return mkVar(QString(QChar(ushort(ATOM0 + k))));
}

static bool isAtom(QChar c) { return c.unicode() >= ATOM0 && c.unicode() < ATOM0 + 256; }

// Platzhalter wieder durch ihren Text ersetzen, mit * und Klammern wo nötig
static QString restoreAtoms(const QString &s, const Atoms &atoms) {
    QString out;
    for (int i = 0; i < s.size(); ++i) {
        QChar c = s[i];
        if (!isAtom(c)) { out += c; continue; }
        QString t = atoms.text.value(c.unicode() - ATOM0);
        QChar prev = out.isEmpty() ? QChar() : out.back();
        // 2√(x), 2log(3) ohne *; aber 2*1.03^(n), n*log(1.03)
        bool digitPrev = prev.isDigit() || prev == '.';
        bool tDigit = !t.isEmpty() && (t[0].isDigit() || t[0] == '.' || t[0] == '(');
        if ((digitPrev && tDigit) || prev.isLetter() || prev == ')' || prev == PI || isAtom(prev)) out += '*';
        bool powNext = i + 1 < s.size() && s[i + 1] == '^';
        bool needParens = powNext || t.contains(QChar(0x2220));
        out += needParens ? "(" + t + ")" : t;
        if (i + 1 < s.size() && (s[i + 1].isLetterOrNumber() || isAtom(s[i + 1]) || s[i + 1] == '(')) out += '*';
    }
    return out;
}

// Hochzahlen von Platzhaltern vereinfachen: (√(x+7))^2 -> x+7, (1.03^n)^2 -> 1.03^(2n)
static Poly reduceAtoms(const Poly &p, Atoms &atoms, const Style &st) {
    Poly out;
    for (const Term &t : p.terms) {
        Poly acc = Poly::constant(t.coef);
        Mono rest;
        for (auto &[v, e] : t.mono) {
            if (isAtom(v) && e > 0) {
                NodeP an = atoms.node[v.unicode() - ATOM0];
                if (an->kind == Node::Root) {
                    auto idx = toPoly(an->a, {});
                    auto rad = toPoly(atomize(an->b, atoms, st), {});
                    if (idx && idx->isConstant() && idx->constantValue().isInteger() && rad) {
                        long long m = idx->constantValue().n;
                        if (m > 0 && e % m == 0) {
                            if (auto q = power(*rad, Poly::constant(Rational(e / m)))) {
                                acc = mul(acc, *q);
                                continue;
                            }
                        }
                    }
                }
                if (an->kind == Node::Pow && e > 1) {
                    // Hochzahl mal e, als Text zusammengefasst ("2n" statt "2*n")
                    NodeP ex = mk(Node::Mul, mkNum(Rational(e)), an->b);
                    if (auto ep = toPoly(atomize(ex, atoms, st), {})) {
                        NodeP exNode = parse(restoreAtoms(format(*ep, st), atoms));
                        if (exNode) ex = exNode;
                    }
                    NodeP np = mk(Node::Pow, an->a, ex);
                    if (auto q = toPoly(atomize(np, atoms, st), {})) {
                        acc = mul(acc, *q);
                        continue;
                    }
                }
            }
            rest[v] = e;
        }
        Poly mono;
        mono.terms.push_back({rest, Rational(1)});
        out = add(out, mul(acc, mono));
    }
    return out;
}

// Seite mit Teilen, die keine Polynome sind (log(2), √x, 1.03^n): diese als Platzhalter
// mitnehmen und den Rest zusammenfassen: log(2)+x+x -> log(2)+2x, 2log(x)+3log(x) -> 5log(x)
// Funktionen ohne Unbekannte mit ganzer Zahl als Wert ausrechnen: log(100) -> 2
static NodeP foldIntFuncs(const NodeP &n) {
    if (!n) return n;
    if (n->kind == Node::Func) {
        if (auto v = toDouble(n, {}); v && std::abs(*v) < 1e15 && std::abs(*v - std::round(*v)) < 1e-12)
            return mkNum(Rational((long long)std::llround(*v)));
        return n;
    }
    if (!n->a && !n->b) return n;
    auto c = std::make_shared<Node>(*n);
    c->a = foldIntFuncs(n->a);
    c->b = foldIntFuncs(n->b);
    return c;
}

static std::optional<QString> simplifyAtoms(const NodeP &n, const Style &st) {
    try {
        Atoms atoms;
        NodeP an = atomize(foldIntFuncs(n), atoms, st);
        if (!an) return std::nullopt;
        auto p = toPoly(an, {});
        if (!p) return std::nullopt;
        return restoreAtoms(format(reduceAtoms(*p, atoms, st), st), atoms);
    } catch (const std::exception &) {
        return std::nullopt;
    }
}

// Logarithmus einer Seite mit den Log-Regeln: log(3·2^x) -> log(3)+x·log(2), log(100) -> 2
static QString logText(const NodeP &n, const QString &fn, const Style &st) {
    switch (n->kind) {
    case Node::Mul: return logText(n->a, fn, st) + "+" + logText(n->b, fn, st);
    case Node::Div: return logText(n->a, fn, st) + "-(" + logText(n->b, fn, st) + ")";
    case Node::Pow: return "(" + nodeText(n->b, st) + ")*(" + logText(n->a, fn, st) + ")";
    case Node::Root: return "(" + logText(n->b, fn, st) + ")/(" + nodeText(n->a, st) + ")";
    default: break;
    }
    if (auto p = toPoly(n, {}); p && p->isConstant() && p->constantValue().n > 0) {
        Rational v = p->constantValue();
        if (v == Rational(1)) return "0";
        if (fn != "ln") {
            // Zehnerpotenz: log(1000) = 3, log(0.01) = -2
            Rational x = v;
            int k = 0;
            while (x.isInteger() && x.n % 10 == 0) { x = x / Rational(10); ++k; }
            while (!x.isInteger() && x.n == 1 && x.d % 10 == 0) { x = x * Rational(10); --k; }
            if (x == Rational(1)) return "(" + QString::number(k) + ")";
        }
    }
    if (fn == "ln" && n->kind == Node::Var && n->name == "e") return "1";
    return fn + "(" + nodeText(n, st) + ")";
}

// Bruch mit einer Summe im Nenner irgendwo in der Seite, z.B. 1+(x)/(x+1)
static bool hasSumDenominator(const NodeP &n) {
    if (!n) return false;
    switch (n->kind) {
    case Node::Div:
        if (auto d = toPoly(n->b, {}); !d || d->terms.size() > 1) return true;
        return hasSumDenominator(n->a);
    case Node::Add: case Node::Sub: case Node::Mul: case Node::Neg:
        return hasSumDenominator(n->a) || hasSumDenominator(n->b);
    default: return false;
    }
}

// Seite mal a. Brüche werden dabei gekürzt: (x+1)/(x-1) mal (x-1) -> x+1
static Poly mulSide(const NodeP &n, const Poly &a, Atoms &atoms, const Style &st) {
    auto poly = [&](const NodeP &x) {
        auto p = toPoly(atomize(x, atoms, st), {});
        if (!p) throw std::domain_error("Diese Gleichung kann ich nicht umformen");
        return *p;
    };
    if (hasSumDenominator(n)) {
        switch (n->kind) {
        case Node::Add: return add(mulSide(n->a, a, atoms, st), mulSide(n->b, a, atoms, st));
        case Node::Sub: return add(mulSide(n->a, a, atoms, st), neg(mulSide(n->b, a, atoms, st)));
        case Node::Neg: return neg(mulSide(n->a, a, atoms, st));
        case Node::Mul:
            if (hasSumDenominator(n->b)) return mul(poly(n->a), mulSide(n->b, a, atoms, st));
            return mul(mulSide(n->a, a, atoms, st), poly(n->b));
        case Node::Div:
            if (auto q = div(a, poly(n->b))) return mul(poly(n->a), *q);
            break;
        default: break;
        }
    }
    return mul(poly(n), a);
}

std::optional<QString> transform(const QString &equationIn, const QString &opText, QString *error, QString *note) {
    auto fail = [&](const QString &m) -> std::optional<QString> {
        if (error) *error = m;
        return std::nullopt;
    };

    // Ungleichung? (< > ≤ ≥, auch <= >=)
    QString equation = equationIn;
    equation.replace("<=", QString(QChar(0x2264))).replace(">=", QString(QChar(0x2265)));
    QString rel = "=";
    if (!equation.contains('=')) {
        for (QChar c : {QChar(0x2264), QChar(0x2265), QChar('<'), QChar('>')})
            if (equation.contains(c)) { rel = c; break; }
    }
    const bool ineq = rel != "=";
    QStringList sides = equation.split(rel);
    if (sides.size() < 2) return fail("Keine Gleichung gefunden");
    if (ineq && sides.size() > 2) return fail("Nur ein Ungleichheitszeichen pro Zeile");
    for (const QString &side : sides)
        if (looksLikeText(side)) return fail("Da steht Text in der Gleichung – Kommentare mit # abtrennen");
    Style st = detectStyle(equation);
    st.decimal = st.decimal || hasDecimal(opText);
    st.division = st.division || hasDivision(opText);
    auto joinSides = [&](const QStringList &out, const QString &r) {
        return out.join(st.spaced ? " " + r + " " : r);
    };

    QString op = opText.trimmed();
    if (op.isEmpty()) return fail("Nach | fehlt die Umformung, z.B. | -b");
    // | log, | ln, | lg: Logarithmus auf beiden Seiten, mit den Log-Regeln aufgelöst
    for (const char *f : {"log", "ln", "lg"}) {
        if (op.compare(f, Qt::CaseInsensitive) != 0) continue;
        const QString fn = QString(f);
        Atoms atoms;
        QStringList out;
        try {
            for (const QString &side : sides) {
                QString perr;
                NodeP sn = parse(side, &perr);
                if (!sn) return fail("Gleichung: " + perr);
                if (auto v = toDouble(sn, {}); v && *v <= 0) return fail("Logarithmus geht nur von positiven Zahlen");
                QString t = logText(sn, fn, st);
                NodeP ln = parse(t);
                std::optional<Poly> p = ln ? toPoly(atomize(ln, atoms, st), {}) : std::nullopt;
                out << (p ? format(reduceAtoms(*p, atoms, st), st) : t);
            }
        } catch (const std::exception &e) {
            return fail(QString::fromUtf8(e.what()));
        }
        return restoreAtoms(joinSides(out, rel), atoms); // log wächst: Zeichen bleibt
    }

    // | 10^ (oder | e^, | exp): Logarithmus rückgängig machen. lg(a)=0.0207 -> a=10^(0.0207),
    // 3lg(a)=0.06 -> a^(3)=10^(0.06); ln braucht e^, log/lg braucht 10^; 10^ wächst: Ungleichheitszeichen bleibt
    {
        QString o = op;
        o.remove(' ');
        while (o.endsWith("()")) o.chop(2);
        const bool ten = o == "10^", eul = o.compare("e^", Qt::CaseInsensitive) == 0 ||
                                           o.compare("exp", Qt::CaseInsensitive) == 0;
        if (ten || eul) {
            auto isLog = [&](const NodeP &n) {
                return n && n->kind == Node::Func && (ten ? (n->func == "log" || n->func == "lg") : n->func == "ln");
            };
            auto wrap = [&](const NodeP &n) {
                QString t = nodeText(n, st);
                bool plain = n->kind == Node::Var || n->kind == Node::Num || n->kind == Node::Func;
                return plain && !t.startsWith('-') ? t : "(" + t + ")";
            };
            QStringList out;
            for (const QString &side : sides) {
                QString perr;
                NodeP sn = parse(side, &perr);
                if (!sn) return fail("Gleichung: " + perr);
                if (isLog(sn)) { out << nodeText(sn->a, st); continue; }                // lg(a) -> a
                if (sn->kind == Node::Mul && isLog(sn->b) && toPoly(sn->a, {})) {        // 3lg(a) -> a^(3)
                    out << wrap(sn->b->a) + "^(" + nodeText(sn->a, st) + ")";
                    continue;
                }
                // e ist sonst eine Variable: exp(2) lässt sich ausrechnen, e^(2) nicht
                out << (ten ? "10^(" + side.trimmed() + ")" : "exp(" + side.trimmed() + ")");
            }
            return joinSides(out, rel);
        }
    }

    // "| √()" aus dem Zeichenmenü, "| sqrt", "| wurzel": Quadratwurzel
    for (const char *w : {"sqrt", "wurzel", "root"})
        if (op.startsWith(w, Qt::CaseInsensitive)) op = QString(SQRT) + op.mid(int(strlen(w)));
    if (op.startsWith(SQRT) || op.startsWith(CBRT) || op.startsWith(QDRT)) {
        op.remove(' ');
        while (op.endsWith("()")) op.chop(2);
        if (op.endsWith("[]")) op.chop(2);
    }
    QChar kind = op[0];
    QString arg = op.mid(1).trimmed();
    if (kind == QChar(0x2212) || kind == QChar(0x2013)) kind = '-';
    if (kind == QChar(0x00B7) || kind == QChar(0x00D7) || kind == QChar(0x22C5)) kind = '*';
    if (kind == ':' || kind == QChar(0x00F7)) kind = '/';
    if (kind == QChar(0x00B2) || kind == QChar(0x00B3)) {
        arg = kind == QChar(0x00B2) ? "2" : "3";
        kind = '^';
    }
    int rootIndex = 0;
    if (kind == SQRT || kind == CBRT || kind == QDRT) {
        rootIndex = kind == SQRT ? 2 : kind == CBRT ? 3 : 4;
        if (kind == SQRT && arg.startsWith('[')) {
            int close = arg.indexOf(']');
            bool okNum = false;
            if (close > 0) rootIndex = arg.mid(1, close - 1).trimmed().toInt(&okNum);
            if (!okNum || rootIndex < 2) return fail("Wurzel-Index: z.B. | √[3]");
            arg = arg.mid(close + 1).trimmed();
        }
        if (!arg.isEmpty()) return fail("Nach | √ kommt nichts mehr");
        kind = 'r';
    } else if (kind != '+' && kind != '-' && kind != '*' && kind != '/' && kind != '^') {
        return fail("Umformung muss mit + - * / : ^ √ oder log/ln beginnen");
    }

    Atoms atoms; // Teile wie 1.03^(n), die unverändert mitgenommen werden
    std::optional<Poly> a;
    if (kind != 'r') {
        QString perr;
        NodeP an = parse(arg, &perr);
        if (!an) return fail("Umformung: " + perr);
        a = toPoly(atomize(an, atoms, st), {});
        if (!a) return fail("Umformung lässt sich nicht exakt rechnen");
        // danach stünde nur noch 0=0 bzw. 1=1 da
        if (kind == '*' && a->terms.empty()) return fail("Mal 0 ist keine Umformung – die Gleichung geht verloren");
        if (kind == '^' && a->terms.empty()) return fail("Hoch 0 ist keine Umformung – die Gleichung geht verloren");
    }
    if (ineq && kind == '^' && a->isConstant() && a->constantValue().isInteger()) {
        const long long k = a->constantValue().n;
        if (k < 0) return fail("Kehrwert bei Ungleichungen: das Zeichen hängt vom Vorzeichen der Seiten ab");
        if (k % 2 == 0)
            for (const QString &side : sides) // -3<2, aber 9>4
                if (auto v = toDouble(parse(side), {}); v && *v < 0)
                    return fail("Quadrieren geht bei Ungleichungen nur, wenn beide Seiten positiv sind");
    }

    // Ungleichung mal/durch eine negative Zahl: Zeichen umdrehen
    QString outRel = rel;
    if (ineq && (kind == '*' || kind == '/')) {
        auto v = toDouble(parse(arg), {});
        if (!v) return fail("Ungleichung: ob " + arg + " positiv oder negativ ist, weiß ich nicht");
        if (*v == 0) return fail(kind == '*' ? "Mal 0 geht bei Ungleichungen nicht" : "Division durch 0");
        if (*v < 0) {
            const QChar r = rel[0];
            outRel = r == '<' ? ">" : r == '>' ? "<" : r == QChar(0x2264) ? QString(QChar(0x2265)) : QString(QChar(0x2264));
            if (note) *note = "Zeichen umgedreht: " + QString(kind == '*' ? "mal" : "durch") + " eine negative Zahl";
        }
    }

    const Defs none;
    QStringList outSides;
    try {
        for (const QString &side : sides) {
            QString perr;
            NodeP sn = parse(side, &perr);
            if (!sn) return fail("Gleichung: " + perr);
            auto p = toPoly(atomize(sn, atoms, st), none);
            if (!p) return fail("Diese Gleichung kann ich nicht umformen");
            Poly r;
            switch (kind.unicode()) {
            case '+': r = add(*p, *a); break;
            case '-': r = add(*p, neg(*a)); break;
            case '*': r = mulSide(sn, *a, atoms, st); break;
            case '^': {
                auto q = power(*p, *a);
                if (!q) return fail("Nur ganzzahlige Hochzahlen");
                r = *q;
                break;
            }
            case 'r': {
                auto q = root(*p, rootIndex);
                if (q) {
                    r = *q;
                } else {
                    QString inner = format(*p, st);
                    QString sign = rootIndex == 2 ? QString(SQRT)
                                 : rootIndex == 3 ? QString(CBRT)
                                 : rootIndex == 4 ? QString(QDRT)
                                 : QString(SQRT) + "[" + QString::number(rootIndex) + "]";
                    // √9y wäre (√9)·y: nur eine einzelne Zahl oder Variable ohne Klammer
                    bool simple = isPlainNumber(inner) ? !inner.startsWith('-') : inner.size() == 1 && !isAtom(inner[0]);
                    outSides << sign + (simple ? inner : "(" + inner + ")");
                    continue;
                }
                break;
            }
            case '/': {
                if (a->terms.empty()) return fail("Division durch 0");
                auto q = div(*p, *a);
                if (q) {
                    r = *q;
                } else {
                    outSides << "(" + format(*p, st) + ")/(" + format(*a, st) + ")";
                    continue;
                }
                break;
            }
            }
            outSides << format(reduceAtoms(r, atoms, st), st);
        }
    } catch (const std::exception &e) {
        return fail(QString::fromUtf8(e.what()));
    }
    return restoreAtoms(joinSides(outSides, outRel), atoms);
}

// ---------- Gleichung prüfen ----------

namespace {
struct NumSide {
    QString text;
    Cx v;
    bool exact = false;  // exakte rationale Zahl
    Rational r;
    double tol = 0;      // erlaubte Abweichung (gerundete Kommazahl)
};
}

static std::optional<NumSide> numSide(const QString &side, const Defs &defs) {
    NumSide s;
    s.text = side.trimmed();
    if (s.text.isEmpty() || looksLikeText(s.text, defs)) return std::nullopt;
    NodeP n = parse(closeBrackets(s.text));
    if (!n) return std::nullopt;
    auto p = toPoly(n, defs);
    if (p && p->isConstant()) {
        s.exact = true;
        s.r = p->constantValue();
        s.v = Cx(s.r.toDouble(), 0);
    } else {
        if (p) // Variablen ohne Wert (außer i als imaginäre Einheit)
            for (auto &t : p->terms)
                for (auto &[v, e] : t.mono)
                    if (v != 'i' || defs.count("i")) return std::nullopt;
        auto c = toComplex(n, defs);
        if (!c) {
            auto d = toDouble(n, defs);
            if (!d) return std::nullopt;
            c = Cx(*d, 0);
        }
        s.v = *c;
    }
    // gerundete Kommazahl: 1.4142 deckt [1.41415, 1.41425] ab
    if (isPlainNumber(s.text)) {
        int dot = std::max(s.text.indexOf('.'), s.text.indexOf(','));
        if (dot >= 0) s.tol = 0.5 * std::pow(10.0, -(s.text.size() - dot - 1));
    } else {
        // 1.6022*10^(-19): gerundet auf die letzte Nachkommastelle; 5*10^3 gilt als genau
        static const QRegularExpression re("^-?\\d+[.,](\\d+)\\s*[*\u00B7\u00D7]\\s*10\\^\\(?(-?\\d{1,3})\\)?$");
        if (auto m = re.match(s.text); m.hasMatch())
            s.tol = 0.5 * std::pow(10.0, m.captured(2).toInt() - m.captured(1).size());
    }
    return s;
}

std::optional<QString> equationError(const QStringList &sides, const Defs &defs) {
    std::vector<NumSide> nums;
    for (const QString &side : sides)
        if (auto s = numSide(side, defs)) nums.push_back(*s);
    Style st = detectStyle(sides.join('='));
    auto show = [&](const NumSide &s) {
        QString val = s.exact ? formatNumber(s.r, st)
                    : s.v.imag() != 0 ? formatComplex(s.v, st) : formatApprox(s.v.real(), st);
        auto bare = [](QString x) { x.remove(' '); x.remove('('); x.remove(')'); return x; };
        return bare(s.text) == bare(val) ? s.text : s.text + " (= " + val + ")";
    };
    for (size_t k = 1; k < nums.size(); ++k) {
        const NumSide &a = nums[k - 1], &b = nums[k];
        bool same;
        if (a.exact && b.exact && a.tol == 0 && b.tol == 0) {
            same = a.r == b.r;
        } else {
            double scale = std::max({1.0, std::abs(a.v), std::abs(b.v)});
            // zwei sehr kleine Zahlen: untereinander vergleichen (1.6*10^-19 ≠ 3.2*10^-19)
            if (const double m = std::max(std::abs(a.v), std::abs(b.v)); m < 1e-3 && std::abs(a.v) > 0 && std::abs(b.v) > 0)
                scale = m;
            double allowed = std::max(a.tol, b.tol) + 1e-9 * scale;
            if (!(a.exact && b.exact)) allowed = std::max(allowed, 2e-4 * scale); // gerundete Ergebnisse
            same = std::abs(a.v - b.v) <= allowed;
        }
        // genau so gerundet, wie es hier vorgeschlagen wird (0 Nachkommastellen: √12=3)
        auto rounded = [](const NumSide &x, const NumSide &r) {
            if (x.v.imag() != 0) return false;
            const QString want = x.exact && terminates(x.r.d) ? formatNumber(x.r, {}) : formatApprox(x.v.real(), {});
            auto bare = [](QString t) { return t.replace(',', '.').remove(' ').remove('(').remove(')'); };
            return bare(want) == bare(r.text);
        };
        if (!same && !rounded(a, b) && !rounded(b, a)) return show(a) + "  ≠  " + show(b);
    }
    return std::nullopt;
}

// ---------- Korrektur-Vorschläge ----------

// "schöne" Zahl: höchstens 3 Nachkommastellen
static std::optional<QString> niceNumber(double x, const Style &st) {
    if (!std::isfinite(x) || std::abs(x) > 1e9) return std::nullopt;
    double k = std::round(x * 1000.0);
    if (std::abs(x * 1000.0 - k) > 1e-6 * std::max(1.0, std::abs(x * 1000.0))) return std::nullopt;
    QString t = QString::number(k / 1000.0, 'f', 3);
    while (t.endsWith('0')) t.chop(1);
    if (t.endsWith('.')) t.chop(1);
    if (t == "-0") t = "0";
    if (st.comma) t.replace('.', ',');
    return t;
}

static std::optional<double> realValue(const QString &side, const Defs &defs) {
    auto s = numSide(side, defs);
    if (!s || std::abs(s->v.imag()) > 1e-12) return std::nullopt;
    return s->exact ? s->r.toDouble() : s->v.real();
}

std::vector<QString> corrections(const QString &left, const QString &right, const Defs &defs) {
    std::vector<QString> out;
    auto L = numSide(left, defs), R = numSide(right, defs);
    if (!L || !R || std::abs(L->v.imag()) > 1e-12 || std::abs(R->v.imag()) > 1e-12) return out;
    const double V = L->v.real(), T = R->v.real();
    Style st = detectStyle(left + "=" + right);
    const QString sp = st.spaced ? " " : "";
    const QString lt = left.trimmed();
    // Leerzeichen um das = wie gehabt
    int lead = 0;
    while (lead < left.size() && left[lead].isSpace()) ++lead;
    const QString lpad = left.left(lead), eqL = left.mid(lead + lt.size());
    auto line = [&](const QString &newLeft, const QString &newRight) {
        return lpad + newLeft + eqL + "=" + newRight;
    };
    auto push = [&](const QString &l, const QString &r) {
        QString c = line(l, r);
        if (std::find(out.begin(), out.end(), c) != out.end()) return;
        if (equationError({l, r}, defs)) return; // muss wirklich stimmen
        out.push_back(c);
    };
    const bool plain = isPlainNumber(lt);
    const QString mul = (left + right).contains(QChar(0x00B7)) ? QString(QChar(0x00B7)) : "*";
    // für · und : nur bei + - oben einklammern, für ^ alles außer Zahl/Klammer
    auto topLevel = [](const QString &e, const QString &ops) {
        int depth = 0;
        for (int i = 0; i < e.size(); ++i) {
            QChar c = e[i];
            if (c == '(' || c == '[') ++depth;
            else if (c == ')' || c == ']') --depth;
            else if (depth == 0 && i > 0 && ops.contains(c)) return true;
        }
        return e.startsWith('-');
    };
    auto factor = [&](const QString &e) { return topLevel(e, "+-\u2212") ? "(" + e + ")" : e; };
    auto base = [&](const QString &e) {
        if (isPlainNumber(e) && !e.startsWith('-')) return e;
        if (e.startsWith('(')) { // eine einzige Klammer um alles?
            int depth = 0, i = 0;
            for (; i < e.size(); ++i) {
                if (e[i] == '(') ++depth;
                else if (e[i] == ')' && --depth == 0) break;
            }
            if (i == e.size() - 1) return e;
        }
        return "(" + e + ")";
    };
    // 1) eine Zahl der Rechnung ändern (die hinterste zuerst)
    if (!plain) {
        struct Lit { int pos, len; double val; };
        std::vector<Lit> lits;
        for (int i = 0; i < left.size();) {
            QChar c = left[i];
            bool startOk = c.isDigit() && (i == 0 || !(left[i - 1].isLetterOrNumber() || left[i - 1] == '.' ||
                                                      left[i - 1] == ',' || left[i - 1] == '['));
            if (!startOk) { ++i; continue; }
            int j = i;
            while (j < left.size() && left[j].isDigit()) ++j;
            if (j + 1 < left.size() && (left[j] == '.' || left[j] == ',') && left[j + 1].isDigit()) {
                ++j;
                while (j < left.size() && left[j].isDigit()) ++j;
            }
            QString t = left.mid(i, j - i);
            t.replace(',', '.');
            lits.push_back({i, j - i, t.toDouble()});
            i = j;
        }
        if (lits.size() > 6) lits.erase(lits.begin(), lits.end() - 6);
        for (auto it = lits.rbegin(); it != lits.rend(); ++it) {
            const Lit lit = *it;
            auto textWith = [&](const QString &num) {
                QString n = num;
                if (n.startsWith('-') && lit.pos > 0) {
                    QChar b = left[lit.pos - 1];
                    if (!(b == '(' || b.isSpace())) n = "(" + n + ")";
                }
                return left.left(lit.pos) + n + left.mid(lit.pos + lit.len);
            };
            auto f = [&](double x) -> std::optional<double> {
                auto t = niceNumber(x, {});
                if (!t) return std::nullopt;
                return realValue(textWith(*t), defs);
            };
            std::optional<double> best;
            auto f1 = f(1), f2 = f(2), f3 = f(3);
            if (f1 && f2 && f3 && std::abs((*f2 - *f1) - (*f3 - *f2)) < 1e-9 * std::max(1.0, std::abs(*f3)) &&
                std::abs(*f2 - *f1) > 1e-12) {
                // linear in dieser Zahl: direkt ausrechnen
                double x = 1 + (T - *f1) / (*f2 - *f1);
                if (niceNumber(x, st)) best = x;
            } else {
                // sonst ganze Zahlen durchprobieren, die nächste zur alten gewinnt
                for (int x = -20; x <= 1000; ++x) {
                    if (best && std::abs(x - lit.val) >= std::abs(*best - lit.val)) {
                        if (x > lit.val) break;
                        continue;
                    }
                    auto v = f(x);
                    if (v && std::abs(*v - T) <= 1e-9 * std::max(1.0, std::abs(T))) best = x;
                }
            }
            if (!best || std::abs(*best - lit.val) < 1e-12) continue;
            if (auto t = niceNumber(*best, st)) push(textWith(*t).trimmed(), right);
        }
    }
    // Ergebnis-Seite so lassen, wie sie dasteht (mit Leerzeichen)
    const QString rt = right;
    auto add = [&](const QString &l) { push(l, rt); };

    // 2) ein Rechenschritt dazu
    const double d = T - V;
    auto plus = [&] {
        if (auto t = niceNumber(std::abs(d), st); t && std::abs(d) > 1e-12)
            add(lt + sp + (d > 0 ? "+" : "-") + sp + *t);
    };
    if (plain) {
        plus();
        if (auto t = niceNumber(T, st)) add(*t); // 3=4 -> 4=4
    } else {
        // das Ergebnis richtig: 3+1=5 -> 3+1=4
        QString val = L->exact ? formatNumber(L->r, st) : formatApprox(V, st);
        auto bare = [](QString x) { x.remove(' '); x.remove('('); x.remove(')'); return x; };
        if (bare(val) == bare(lt)) val = formatApprox(V, st); // 1/7=2 -> 1/7=0.1429, nicht 1/7=1/7
        push(lt, (rt.startsWith(' ') ? " " : "") + val);
        plus();
    }
    if (std::abs(V) > 1e-12) {
        double k = T / V;
        if (k > 1 && std::abs(k - std::round(k)) < 1e-9)
            add(factor(lt) + sp + mul + sp + QString::number(std::llround(k)));
        double q = V / T;
        if (std::abs(T) > 1e-12 && q > 1 && std::abs(q - std::round(q)) < 1e-9)
            add(factor(lt) + sp + ":" + sp + QString::number(std::llround(q)));
    }
    // Hochzahl: 2=1 -> 2^0=1, 3=9 -> 3^2=9
    if (std::abs(V) > 1e-12 && std::abs(std::abs(V) - 1) > 1e-12) {
        for (int k = 0; k <= 12; ++k) {
            if (k == 1) continue;
            double p = std::pow(V, k);
            if (std::abs(p - T) <= 1e-9 * std::max(1.0, std::abs(T))) {
                add(base(lt) + "^(" + QString::number(k) + ")");
                break;
            }
        }
    }
    // Wurzel: 9=3 -> √(9)=3, 8=2 -> √[3](8)=2
    if (V > 0 && T > 0) {
        for (int n = 2; n <= 5; ++n) {
            if (std::abs(std::pow(T, n) - V) <= 1e-9 * std::max(1.0, V)) {
                QString root = QString(QChar(0x221A)) + (n == 2 ? "" : "[" + QString::number(n) + "]");
                add(root + "(" + lt + ")");
                break;
            }
        }
    }
    return out;
}

} // namespace math
