// Schöne Darstellung einer Zeile: echte Brüche (oben/unten), Wurzelzeichen
// mit Index, Hochzahlen. Nur Anzeige – die Datei bleibt normaler Text.
// Jede gezeichnete Stelle kennt ihre Position im Text, damit der Cursor
// auch in der gesetzten Zeile stehen kann.
#pragma once

#include <QFont>
#include <QPainter>
#include <QString>
#include <memory>
#include <optional>
#include <vector>

namespace layout {

struct Options {
    bool allSlashFrac = false; // jedes a/b als Bruch (sonst nur (a)/(b))
};

// Mögliche Cursor-Stelle (Koordinaten relativ zu Zeilenanfang/Grundlinie)
struct Stop {
    int pos;           // Position im Text
    double x, top, bottom;
    double charW;      // Breite des Zeichens ab pos (0 = keins sichtbar)
    int prio;          // 3 Platzhalter, 2 Text, 1 Rand einer Struktur
};

struct Box {
    double w = 0, asc = 0, desc = 0;
    virtual ~Box() = default;
    virtual void draw(QPainter &p, double x, double base) const = 0;
    virtual void stops(double, double, std::vector<Stop> &) const {}
};
using BoxP = std::shared_ptr<Box>;

BoxP layoutLine(const QString &line, const QFont &font, const Options &opt);

// Kommentar mit #: Stelle des # (oder -1) und der Teil davor, der gerechnet wird
int commentStart(const QString &line);
QString codePart(const QString &line);

// alle Cursor-Stellen der gesetzten Zeile
std::vector<Stop> caretStops(const BoxP &b);

// Enthält die Zeile etwas, das anders als Rohtext aussieht?
bool isMathy(const QString &line);

// Cursor im Zähler -> Ende des Nenners (down) bzw. umgekehrt
std::optional<int> fracJump(const QString &line, int pos, bool down, const Options &opt);

// Cursor in Bruch/Wurzel/Hochzahl -> Position direkt dahinter
std::optional<int> structureEnd(const QString &line, int pos, const Options &opt);

// Cursor in Zähler/Nenner eines Bruchs oder in einer Hochzahl -> Position dahinter
// (für die Leertaste; nichts, wenn der Cursor schon am Ende steht)
std::optional<int> spaceExit(const QString &line, int pos, const Options &opt);

// Zeile endet auf ".." hinter einem Ergebnis (x = 12..) -> doppelt unterstrichen
bool hasResultMark(const QString &line);
QString stripResultMark(const QString &line);

} // namespace layout
