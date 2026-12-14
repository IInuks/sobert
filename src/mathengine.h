// Kleine Mathe-Engine: Ausdrücke parsen, als Polynome mit rationalen
// Koeffizienten vereinfachen, Gleichungen umformen.
#pragma once

#include <QString>
#include <map>
#include <optional>
#include <vector>

namespace math {

struct Rational {
    long long n = 0, d = 1;
    Rational() = default;
    Rational(long long num, long long den = 1);
    bool isZero() const { return n == 0; }
    bool isInteger() const { return d == 1; }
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
    bool isMonomial() const { return terms.size() <= 1; }
};

Poly add(const Poly &a, const Poly &b);
Poly neg(const Poly &a);
Poly mul(const Poly &a, const Poly &b);
std::optional<Poly> div(const Poly &a, const Poly &b);

struct Style {
    bool spaced = false;    // "a + b = 7" statt "a+b=7"
    bool comma = false;     // Dezimalkomma statt Punkt
};

// Parsen; std::nullopt bei Syntaxfehler oder Division durch 0
std::optional<Poly> parse(const QString &expr, QString *error = nullptr);
QString format(const Poly &p, const Style &st);
QString formatNumber(Rational r, const Style &st);
Style detectStyle(const QString &text);

// "1 + 1" -> "2"; nur wenn der Ausdruck ohne Variablen ist.
std::optional<QString> evaluate(const QString &expr, const Style &st);

// Gleichung umformen: equation = "a+b=7", op = "-b" -> "a=7-b"
std::optional<QString> transform(const QString &equation, const QString &op,
                                 QString *error = nullptr);

} // namespace math
