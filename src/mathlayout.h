// Schöne Darstellung einer Zeile: echte Brüche (oben/unten), Wurzelzeichen
// mit Index, Hochzahlen. Nur Anzeige – die Datei bleibt normaler Text.
#pragma once

#include <QFont>
#include <QPainter>
#include <QString>
#include <memory>

namespace layout {

struct Box {
    double w = 0, asc = 0, desc = 0;
    virtual ~Box() = default;
    virtual void draw(QPainter &p, double x, double base) const = 0;
};
using BoxP = std::shared_ptr<Box>;

// Ganze Zeile setzen. Zeilen ohne Mathe bleiben einfacher Text.
BoxP layoutLine(const QString &line, const QFont &font);

// Enthält die Zeile etwas, das anders als Rohtext aussieht?
bool isMathy(const QString &line);

} // namespace layout
