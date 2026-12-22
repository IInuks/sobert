// Hintergrundbilder und Figuren der verspielten Farbthemen
#pragma once

#include "theme.h"
#include <QPainter>
#include <QPointF>
#include <QRectF>

namespace decor {

struct State {
    bool error = false;   // Zeile stimmt nicht: Figur meldet sich
    bool awake = false;   // Einfüge-/Auswahlmodus (im Normalmodus schläft die Figur)
    bool crowded = false; // Text reicht bis zur Figur: nur noch blass zeichnen
    bool quiet = false;   // Text über der Figur: keine Sprechblase
    int step = 0;         // Cursorspalte: Figur bewegt sich beim Tippen mit
    QPointF look;         // Cursorposition: dorthin schauen die Augen
};

void paintBackdrop(QPainter &p, const Theme &t, const QRectF &area);
// Platz der Figur unten rechts; leer, wenn das Thema keine hat oder das Fenster zu klein ist
QRectF figureRect(const Theme &t, const QRectF &area);
// nur die Figur, in ein beliebiges Quadrat (Startseite, Theme-Auswahl)
void paintFigureIn(QPainter &p, const Theme &t, const QRectF &r, const State &s);
void paintFigure(QPainter &p, const Theme &t, const QRectF &area, const State &s);

} // namespace decor
