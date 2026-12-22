// Mathe-Engine: Ausdrücke parsen (Syntaxbaum), exakt als Polynome mit
// rationalen Koeffizienten vereinfachen, sonst numerisch rechnen;
// Gleichungen umformen; Variablen-Definitionen (a=10).
#pragma once

#include <QString>
#include <QStringList>
#include <complex>
#include <map>
#include <memory>
#include <optional>
#include <vector>

namespace math {

struct Rational {
    long long n = 0, d = 1;
    Rational() = default;
    Rational(long long num, long long den = 1);
    bool isZero() const { return n == 0; }
    bool isInteger() const { return d == 1; }
    double toDouble() const { return double(n) / double(d); }
};

Rational operator+(Rational a, Rational b);
Rational operator-(Rational a, Rational b);
Rational operator*(Rational a, Rational b);
Rational operator/(Rational a, Rational b); // wirft bei Division durch 0
bool operator==(Rational a, Rational b);

// Variable -> Exponent (negativ = im Nenner)
using Mono = std::map<QChar, int>;

struct Term {
    Mono mono;
    Rational coef;
};

// Summe von Termen, Reihenfolge = Reihenfolge des ersten Auftretens
struct Poly {
    std::vector<Term> terms;
    static Poly constant(Rational r);
    static Poly variable(QChar v);
    bool isConstant() const;
    Rational constantValue() const;
};

// ---------- Syntaxbaum ----------

struct Node;
using NodeP = std::shared_ptr<Node>;
struct Node {
    // Polar: a∠b. Word: Buchstabenfolge "xl"/"rp1", wird erst beim Rechnen mit den
    // definierten Namen aufgelöst (xl definiert -> ein Name, sonst x·l)
    enum Kind { Num, Var, Pi, Add, Sub, Mul, Div, Neg, Pow, Root, Func, Deg, Polar, Word } kind;
    QString func;   // Func: sin, cos, …; Word: "split" bei ":xl" (immer einzelne Buchstaben)
    Rational num;   // Num
    QChar var;      // Var: einzelner Buchstabe (bei längeren Namen der erste)
    QString name;   // Var: ganzer Name ("a", "xl", "rp1"); Word: die Buchstabenfolge
    NodeP a, b;     // Operanden; Root: a = Index, b = Radikand
};

// Wert einer definierten Variablen
struct Value {
    bool exact = true;
    Rational r;
    double d = 0;
    bool decimal = false; // aus Kommazahlen berechnet: 0.3324 statt 123/370 zeigen
};
using Defs = std::map<QString, Value>; // Name ("a", "xl", "rp1") -> Wert

struct Style {
    bool spaced = false;    // "a + b = 7" statt "a+b=7"
    bool comma = false;     // Dezimalkomma statt Punkt
    bool fracParens = false; // Brüche als (a)/(b) ausgeben -> werden als echter Bruch gesetzt
    bool decimal = false;   // Eingabe enthält Kommazahlen -> auch Ergebnisse als Kommazahl
    bool division = false;  // Eingabe enthält / oder : -> x/2 darf neben Kommazahlen ein Bruch bleiben
};

NodeP parse(const QString &expr, QString *error = nullptr);
std::optional<Poly> toPoly(const NodeP &n, const Defs &defs);
std::optional<double> toDouble(const NodeP &n, const Defs &defs);

// exakter Wert r des Ausdrucks n (Text text), merkt sich, ob Kommazahlen drin waren
Value exactValue(Rational r, const NodeP &n, const QString &text, const Defs &defs);

QString format(const Poly &p, const Style &st);
QString formatNumber(Rational r, const Style &st);
QString formatApprox(double v, const Style &st); // 3.3333, 0.00003333, 6.022*10^(23)
QString formatValue(const Value &v, const Style &st); // Wert einer Variablen
Style detectStyle(const QString &text);
QString formatComplex(std::complex<double> c, const Style &st); // 67+76i
QString formatPolar(std::complex<double> c, const Style &st);   // 101.3163∠48.6013

// "1 + 1" -> "2", "a*2" -> "20" (mit a=10), "√2" -> "≈ 1.4142".
// Nur wenn sich nach Einsetzen eine Zahl ergibt.
std::optional<QString> evaluate(const QString &expr, const Defs &defs, const Style &st);

// Zeile "a = 10" (oder "b = 2a + 1" mit bekanntem a, "xl = 1+1") -> Definition
std::optional<std::pair<QString, Value>> definition(const QString &line, const Defs &defs);

// "&a=5" oder "a&=5": Definition einer globalen Variablen (gilt auch hinter //)
bool isGlobalDefinition(const QString &line);

// Winkel in Grad (true) oder Bogenmaß (false) für sin, cos, tan, arcsin, …
void setDegrees(bool on);
bool degrees();

// Nachkommastellen für gerundete Ergebnisse (Standard 4: √2 -> 1.4142)
void setDecimals(int n);
int decimals();

// bekannte Funktionen: sin cos tan arcsin arccos arctan ln log lg exp abs …
const QStringList &functionNames();

// Sieht das nach normalem Text aus (Wörter ab 3 Buchstaben, Funktionsnamen ausgenommen)?
// Definierte Namen (auch "abc") zählen nicht als Wort.
bool looksLikeText(const QString &s, const Defs &defs = {});

// Buchstabenfolge in Namen zerlegen: der längste definierte Name gewinnt, sonst ein
// Buchstabe ("axl" mit xl definiert -> a, xl); Ziffern bleiben Ziffernblöcke.
QStringList splitWord(const QString &word, const Defs &defs);

// fehlende schließende Klammern am Ende ergänzen: "√(9+7" -> "√(9+7)"
QString closeBrackets(const QString &s);

// Zusammenfassen ohne Einsetzen: "1+4+6=11" -> "11=11", "2a+3a+b" -> "5a+b"
std::optional<QString> simplify(const QString &text);

// Gleichung umformen: equation = "a+b=7", op = "-b" -> "a=7-b"
// Ungleichungen (< > ≤ ≥) gehen auch: mal/durch eine negative Zahl dreht das Zeichen um (note).
std::optional<QString> transform(const QString &equation, const QString &op,
                                 QString *error = nullptr, QString *note = nullptr);

// Stimmt die Gleichungskette? sides = Seiten zwischen den "=". Vergleicht nur Seiten,
// die sich zu einer Zahl ausrechnen lassen; gerundete Kommazahlen (1.4142) gelten
// als gleich, wenn sie richtig gerundet sind. Fehler -> Beschreibung "1+1 (= 2) ≠ 3".
std::optional<QString> equationError(const QStringList &sides, const Defs &defs);

// Falsche Gleichung "left=right": Vorschläge, wie sie richtig wäre (ganze neue
// "links=rechts"-Texte). Zuerst mit der Rechnung, die schon dasteht (eine Zahl anders:
// 2^3=16 -> 2^4=16), dann andere Wege (3=4 -> 3+1=4, 4=4, 2=1 -> 2^0=1).
std::vector<QString> corrections(const QString &left, const QString &right, const Defs &defs);

} // namespace math
