#include "decor.h"

#include <QImage>
#include <QPainterPath>
#include <QRandomGenerator>
#include <QStringList>
#include <algorithm>
#include <cmath>

namespace decor {
namespace {

QColor alpha(QColor c, double a) {
    c.setAlphaF(a);
    return c;
}

double horizon(const QRectF &a) { return std::round(a.top() + a.height() * 0.8); }

// ---------- Hintergründe ----------

void synthwave(QPainter &p, const Theme &t, const QRectF &a) {
    double hy = horizon(a);
    QLinearGradient sky(0, a.top(), 0, hy);
    sky.setColorAt(0, t.bg);
    sky.setColorAt(0.55, t.bg);
    sky.setColorAt(1, QColor("#4a1a5c"));
    p.fillRect(QRectF(a.left(), a.top(), a.width(), hy - a.top()), sky);
    p.fillRect(QRectF(a.left(), hy, a.width(), a.bottom() - hy), QColor("#150a2b"));
    // Bodengitter mit Fluchtpunkt
    p.setPen(QPen(alpha(QColor("#ff4fc3"), 0.30), 1));
    double cx = a.center().x(), depth = a.bottom() - hy;
    for (int k = -24; k <= 24; ++k)
        p.drawLine(QPointF(cx + k * a.width() * 0.035, hy), QPointF(cx + k * a.width() * 0.16, a.bottom()));
    for (double f = 0.06; f < 1; f *= 1.6) p.drawLine(QPointF(a.left(), hy + depth * f), QPointF(a.right(), hy + depth * f));
    p.setPen(QPen(alpha(QColor("#ff7ad9"), 0.75), 1.5));
    p.drawLine(QPointF(a.left(), hy), QPointF(a.right(), hy));
}

void space(QPainter &p, const Theme &, const QRectF &a) {
    struct Neb { double x, y, r; const char *c; double al; };
    for (const Neb &n : {Neb{0.25, 0.3, 0.45, "#5b3fa8", 0.22}, Neb{0.8, 0.65, 0.5, "#1f6f9c", 0.20}}) {
        QPointF c(a.left() + n.x * a.width(), a.top() + n.y * a.height());
        QRadialGradient g(c, n.r * a.width());
        g.setColorAt(0, alpha(QColor(n.c), n.al));
        g.setColorAt(1, alpha(QColor(n.c), 0));
        p.fillRect(a, g);
    }
    QRandomGenerator rnd(42);
    p.setPen(Qt::NoPen);
    const QColor cols[] = {QColor("#ffffff"), QColor("#bcd4ff"), QColor("#ffe2b0")};
    int n = int(a.width() * a.height() / 5200);
    for (int k = 0; k < n; ++k) {
        double x = a.left() + rnd.generateDouble() * a.width(), y = a.top() + rnd.generateDouble() * a.height();
        double r = 0.4 + 0.9 * std::pow(rnd.generateDouble(), 3);
        p.setBrush(alpha(cols[rnd.bounded(3)], 0.25 + 0.4 * rnd.generateDouble()));
        p.drawEllipse(QPointF(x, y), r, r);
    }
}

void matrix(QPainter &p, const Theme &t, const QRectF &a) {
    static const QString glyphs = QString::fromUtf8("0123456789πΣ√∫∞±≈Δλ=+x");
    QRandomGenerator rnd(1999);
    QFont f = p.font();
    f.setPixelSize(14);
    p.setFont(f);
    for (double x = a.left() + 4; x < a.right(); x += 22) {
        double y = a.top() + rnd.generateDouble() * a.height() * 0.7;
        int len = 6 + rnd.bounded(16);
        for (int k = 0; k < len; ++k, y += 17) {
            // nach unten heller, das letzte Zeichen leuchtet
            double al = k == len - 1 ? 0.42 : 0.04 + 0.16 * k / len;
            p.setPen(alpha(k == len - 1 ? t.fg : t.accent.lighter(150), al));
            p.drawText(QPointF(x, y), QString(glyphs[rnd.bounded(int(glyphs.size()))]));
        }
    }
}

constexpr double Block = 18;

void eightBit(QPainter &p, const Theme &, const QRectF &a) {
    p.setRenderHint(QPainter::Antialiasing, false);
    // LCD-Raster
    p.setPen(QPen(QColor(70, 90, 40, 14), 1));
    for (double x = a.left(); x < a.right(); x += 4) p.drawLine(QPointF(x, a.top()), QPointF(x, a.bottom()));
    for (double y = a.top(); y < a.bottom(); y += 4) p.drawLine(QPointF(a.left(), y), QPointF(a.right(), y));
    // gestapelte Klötzchen
    QRandomGenerator rnd(8);
    for (double x = a.left(); x < a.right(); x += Block) {
        int n = x > a.right() - 260 ? 1 : rnd.bounded(4);
        for (int k = 0; k < n; ++k) {
            QRectF b(x, a.bottom() - (k + 1) * Block, Block - 1, Block - 1);
            p.fillRect(b, QColor(rnd.bounded(2) ? "#a3b27a" : "#94a56b"));
            p.fillRect(b.adjusted(4, 4, -4, -4), QColor("#b4c08b"));
        }
    }
}

QPainterPath wave(const QRectF &a, double y, double amp, double len, double phase) {
    QPainterPath w(QPointF(a.left(), a.bottom()));
    for (double x = a.left(); x <= a.right() + 6; x += 6) w.lineTo(x, y + amp * std::sin(x / len + phase));
    w.lineTo(a.right(), a.bottom());
    w.closeSubpath();
    return w;
}

void bath(QPainter &p, const Theme &, const QRectF &a) {
    QRandomGenerator rnd(7);
    p.setPen(QPen(QColor(255, 255, 255, 190), 1.5));
    for (int k = 0; k < 26; ++k) {
        double r = 4 + rnd.generateDouble() * 16;
        QPointF c(a.left() + rnd.generateDouble() * a.width(), a.top() + rnd.generateDouble() * a.height() * 0.85);
        p.setBrush(QColor(255, 255, 255, 70));
        p.drawEllipse(c, r, r);
        p.drawArc(QRectF(c.x() - r * 0.6, c.y() - r * 0.6, r * 1.2, r * 1.2), 100 * 16, 60 * 16);
    }
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#c3e6f0"));
    p.drawPath(wave(a, a.bottom() - 46, 6, 46, 0.6));
}

void paws(QPainter &p, const Theme &, const QRectF &a) {
    // Pfotenspur quer über das Blatt
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#f7dcd5"));
    int k = 0;
    for (double x = a.left() + 70; x < a.right() - 200; x += 62, ++k) {
        double f = (x - a.left()) / a.width();
        double y = a.top() + a.height() * (0.25 + 0.55 * f + 0.06 * std::sin(f * 9)) + (k % 2 ? 17 : -17);
        p.save();
        p.translate(x, y);
        p.rotate(105);
        p.drawEllipse(QPointF(0, 4), 9, 7.5);
        for (int i = -1; i <= 2; ++i) p.drawEllipse(QPointF(i * 6.5 - 3.2, (i == 0 || i == 1) ? -9 : -5), 3, 4);
        p.restore();
    }
}

// ---------- Figuren (Zeichenfläche 100×100, Boden bei y=100) ----------

// Pupillen-Versatz: von der Figur zum Cursor
QPointF gaze(const QRectF &r, QPointF look, double amount) {
    QPointF d = look - QPointF(r.center().x(), r.top() + r.height() * 0.4);
    double n = std::hypot(d.x(), d.y());
    return n < 1 ? QPointF() : d / n * amount;
}

void eyeClosed(QPainter &p, QPointF c, double w, const QColor &col) {
    p.setPen(QPen(col, 2, Qt::SolidLine, Qt::RoundCap));
    p.setBrush(Qt::NoBrush);
    p.drawArc(QRectF(c.x() - w, c.y() - w, 2 * w, 2 * w), 200 * 16, 140 * 16);
    p.setPen(Qt::NoPen);
}

void snore(QPainter &p, QPointF at, const QColor &col) {
    p.setPen(col);
    for (int k = 0; k < 3; ++k) {
        QFont f = p.font();
        f.setPixelSize(7 + 3 * k);
        f.setBold(true);
        p.setFont(f);
        p.drawText(at + QPointF(7 * k, -8 * k), "z");
    }
    p.setPen(Qt::NoPen);
}

void sun(QPainter &p, const State &s, QPointF g) {
    // geht hinter dem Horizont unter: nur die obere Hälfte ist zu sehen
    QPainterPath disc;
    disc.addEllipse(QPointF(50, 72), 48, 48);
    QPainterPath bands;
    for (int k = 0; k < 4; ++k) bands.addRect(0, 74 + k * 7, 100, 1.5 + k);
    p.save();
    p.setClipRect(QRectF(0, 0, 100, 100));
    QLinearGradient grad(0, 24, 0, 100);
    grad.setColorAt(0, QColor("#ffd86b"));
    grad.setColorAt(0.5, QColor("#ff7f7a"));
    grad.setColorAt(1, QColor("#f0369f"));
    p.setBrush(grad);
    p.drawPath(disc.subtracted(bands));
    p.restore();
    double slip = s.error ? 9 : 0; // Brille rutscht vor Schreck
    if (s.error)
        for (double x : {36.0, 64.0}) {
            p.setBrush(Qt::white);
            p.drawEllipse(QPointF(x, 49), 7, 7);
            p.setBrush(QColor("#1a1033"));
            p.drawEllipse(QPointF(x, 49) + g * 3, 3, 3);
        }
    p.setBrush(QColor("#1a1033"));
    for (double x : {22.0, 53.0}) {
        QPainterPath lens(QPointF(x, 47 + slip));
        lens.lineTo(x + 25, 47 + slip);
        lens.quadTo(x + 25, 61 + slip, x + 13, 61 + slip);
        lens.quadTo(x, 61 + slip, x, 47 + slip);
        p.drawPath(lens);
    }
    p.drawRect(QRectF(16, 46 + slip, 68, 3));
    p.setPen(QPen(QColor(255, 255, 255, 130), 2, Qt::SolidLine, Qt::RoundCap));
    for (double x : {29.0, 60.0}) p.drawLine(QPointF(x, 57 + slip), QPointF(x + 5, 51 + slip));
    p.setPen(Qt::NoPen);
}

void planet(QPainter &p, const State &s, QPointF g) {
    auto ring = [&](bool front) {
        p.save();
        p.translate(52, 62);
        p.rotate(-18);
        p.setClipRect(front ? QRectF(-60, 0, 120, 40) : QRectF(-60, -40, 120, 40));
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor("#f2c879"), 5));
        p.drawEllipse(QPointF(0, 0), 45, 11);
        p.setPen(QPen(QColor("#b98a4e"), 1.5));
        p.drawEllipse(QPointF(0, 0), 40, 8.5);
        p.restore();
    };
    ring(false);
    QRadialGradient grad(QPointF(42, 50), 40);
    grad.setColorAt(0, QColor("#ff9e8a"));
    grad.setColorAt(1, QColor("#a8447e"));
    p.setPen(Qt::NoPen);
    p.setBrush(grad);
    p.drawEllipse(QPointF(52, 62), 28, 28);
    p.setBrush(QColor(120, 40, 90, 70));
    p.drawEllipse(QPointF(66, 78), 5, 4);
    p.drawEllipse(QPointF(38, 44), 4, 3);
    if (s.awake || s.error) {
        double r = s.error ? 6.5 : 5.5;
        for (double x : {43.0, 60.0}) {
            p.setBrush(Qt::white);
            p.drawEllipse(QPointF(x, 54), r, r);
            p.setBrush(QColor("#1b1030"));
            p.drawEllipse(QPointF(x, 54) + g * 2.5, 2.8, 2.8);
        }
    } else {
        for (double x : {43.0, 60.0}) eyeClosed(p, QPointF(x, 53), 5, QColor("#4a1840"));
        snore(p, QPointF(80, 34), QColor("#8d97c9"));
    }
    ring(true);
    // Rakete fliegt beim Tippen ein Stück weiter
    p.save();
    p.translate(14 + (s.step % 12) * 1.6, 28 - (s.step % 12) * 0.8);
    p.rotate(62);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#ff9b3d"));
    p.drawPolygon(QPolygonF({{-3, 9}, {3, 9}, {0, 18.0 + s.step % 3 * 2}}));
    p.setBrush(QColor("#e2574c"));
    p.drawPolygon(QPolygonF({{-8, 10}, {-3, 1}, {-3, 10}}));
    p.drawPolygon(QPolygonF({{8, 10}, {3, 1}, {3, 10}}));
    QPainterPath hull(QPointF(0, -14));
    hull.cubicTo(7, -6, 5, 4, 4, 10);
    hull.lineTo(-4, 10);
    hull.cubicTo(-5, 4, -7, -6, 0, -14);
    p.setBrush(QColor("#eef1fb"));
    p.drawPath(hull);
    p.setBrush(QColor("#4f8fd0"));
    p.drawEllipse(QPointF(0, -2), 2.4, 2.4);
    p.restore();
}

// Pixelbild: '#' = Farbe a, 'o' = Farbe b
void pixels(QPainter &p, const QStringList &rows, QPointF at, double px, const QColor &a, const QColor &b) {
    p.setRenderHint(QPainter::Antialiasing, false);
    for (int y = 0; y < rows.size(); ++y)
        for (int x = 0; x < rows[y].size(); ++x)
            if (rows[y][x] != '.')
                p.fillRect(QRectF(at.x() + x * px, at.y() + y * px, px, px), rows[y][x] == '#' ? a : b);
    p.setRenderHint(QPainter::Antialiasing, true);
}

void rabbit(QPainter &p, const Theme &t, const State &s) {
    bool open = s.awake || s.error;
    QStringList r = {"..##...##..", "..##...##..", "..##...##..", "..##...##..", "..#######..",
                     ".#########.", open ? ".##o###o##." : ".#########.", open ? ".##o###o##." : ".#oo###oo#.",
                     ".####o####.", "..#######..", ".#########.", "###########", "###########", ".###...###."};
    if (s.awake && s.step % 2) { // Ohr knickt beim Tippen um
        r[0] = "..##.......";
        r[1] = "..##.......";
        r[2] = "..##...###.";
    }
    pixels(p, r, QPointF(17, 16), 6, t.fg, t.bg);
    if (!open) snore(p, QPointF(82, 34), t.accent.lighter(150));
}

void critter(QPainter &p, const Theme &t, const State &s) {
    QStringList r = {"..##....##..", "...######...", "..########..", ".##oo##oo##.", ".##oo##oo##.",
                     "############", "############", "#.########.#", "#.#......#.#", "...##..##..."};
    if (!s.awake && !s.error) {
        r[3] = ".##########.";
        snore(p, QPointF(84, 28), t.hint);
    } else if (s.step % 2) { // hüpft beim Tippen von einem Bein aufs andere
        r[0] = ".##......##.";
        r[4] = "###oo##oo###";
        r[7] = "..########..";
        r[8] = "..##....##..";
        r[9] = ".##......##.";
    }
    pixels(p, r, QPointF(14, 22), 6, QColor("#33421c"), t.bg);
}

void duck(QPainter &p, const State &s, QPointF g) {
    p.save();
    // schaukelt beim Tippen
    p.translate(50, 80);
    p.rotate(4 * std::sin(s.step * 0.9));
    p.translate(-50, -80);
    p.setBrush(QColor("#ffcf24"));
    QPainterPath body(QPointF(16, 72));
    body.cubicTo(18, 112, 84, 112, 92, 58);
    body.cubicTo(82, 66, 74, 66, 60, 63);
    body.cubicTo(40, 60, 24, 60, 16, 72);
    p.drawPath(body);
    p.drawEllipse(QPointF(35, 42), 23, 23);
    p.setBrush(QColor("#f2b200"));
    QPainterPath wing(QPointF(44, 74));
    wing.cubicTo(54, 96, 76, 88, 78, 70);
    wing.cubicTo(66, 76, 56, 70, 44, 74);
    p.drawPath(wing);
    p.setBrush(QColor("#f07818"));
    if (s.error) { // Schnabel auf
        p.drawPolygon(QPolygonF({{16, 42}, {-2, 38}, {15, 49}}));
        p.drawPolygon(QPolygonF({{15, 50}, {1, 58}, {19, 56}}));
    } else {
        QPainterPath beak(QPointF(16, 42));
        beak.cubicTo(8, 42, 2, 46, 0, 50);
        beak.cubicTo(6, 56, 14, 55, 18, 53);
        p.drawPath(beak);
    }
    if (s.awake || s.error) {
        p.setBrush(Qt::white);
        p.drawEllipse(QPointF(30, 38), 6, 6);
        p.setBrush(QColor("#1d2b33"));
        p.drawEllipse(QPointF(30, 38) + g * 2.2, 3.4, 3.4);
    } else {
        eyeClosed(p, QPointF(30, 37), 5, QColor("#6b4a00"));
        snore(p, QPointF(62, 32), QColor("#5d8797"));
    }
    p.restore();
}

void cat(QPainter &p, const State &s, QPointF g) {
    const QColor fur("#3b3542"), light("#5a5264"), pink("#f0a0a8");
    // Schwanz wedelt beim Tippen
    double sway = 9 * std::sin(s.step * 0.8);
    QPainterPath tail(QPointF(70, 94));
    tail.cubicTo(100, 96, 96, 66, 90 + sway, 50);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(fur, 8, Qt::SolidLine, Qt::RoundCap));
    p.drawPath(tail);
    p.setPen(Qt::NoPen);
    p.setBrush(fur);
    QPainterPath body(QPointF(22, 100));
    body.cubicTo(20, 50, 80, 50, 78, 100);
    p.drawPath(body);
    double e = s.error ? 7 : 0; // Ohren angelegt
    for (int m : {-1, 1}) {
        p.setBrush(fur);
        p.drawPolygon(QPolygonF({{50.0 + m * 28, 42}, {50 + m * (27 + e), 12 + e * 1.6}, {50.0 + m * 6, 26}}));
        p.setBrush(pink);
        p.drawPolygon(QPolygonF({{50.0 + m * 24, 34}, {50 + m * (24 + e * 0.7), 19 + e * 1.3}, {50.0 + m * 13, 27}}));
    }
    p.setBrush(fur);
    p.drawEllipse(QPointF(50, 46), 30, 25);
    if (s.awake || s.error) {
        for (double x : {38.0, 62.0}) {
            p.setBrush(QColor("#f6d24a"));
            p.drawEllipse(QPointF(x, 44), 7.5, s.error ? 8.5 : 7);
            p.setBrush(QColor("#17131c"));
            p.drawEllipse(QPointF(x, 44) + g * 3, s.error ? 1.8 : 3.4, 5);
        }
    } else {
        for (double x : {38.0, 62.0}) eyeClosed(p, QPointF(x, 43), 6, QColor("#cfc6d8"));
        snore(p, QPointF(80, 22), QColor("#a98f98"));
    }
    p.setBrush(pink);
    p.drawPolygon(QPolygonF({{47, 53}, {53, 53}, {50, 56.5}}));
    p.setPen(QPen(QColor("#cfc6d8"), 1, Qt::SolidLine, Qt::RoundCap));
    for (int m : {-1, 1})
        for (double d : {-3.0, 1.0, 5.0}) p.drawLine(QPointF(50 + m * 16, 55 + d * 0.5), QPointF(50 + m * 36, 53 + d * 1.6));
    p.setPen(Qt::NoPen);
    p.setBrush(light);
    p.drawEllipse(QPointF(40, 97), 8, 5);
    p.drawEllipse(QPointF(60, 97), 8, 5);
}

QString errorText(Decor d) {
    switch (d) {
    case Decor::Synthwave: return "Uncool!";
    case Decor::Space: return "Houston, wir haben ein Problem!";
    case Decor::Matrix: return "Fehler in der Matrix!";
    case Decor::EightBit: return "GAME OVER";
    case Decor::Duck: return "Quak?!";
    case Decor::Cat: return "Miau?! Rechne nochmal.";
    default: return {};
    }
}

void bubble(QPainter &p, const Theme &t, const QRectF &fig, const QRectF &area, const QString &txt) {
    QFont f = p.font();
    f.setPointSizeF(std::max(7.0, f.pointSizeF() * 0.8));
    p.setFont(f);
    QFontMetricsF fm(f);
    double w = fm.horizontalAdvance(txt) + 20, h = fm.height() + 10;
    double right = std::min(area.right() - 10, fig.center().x() + w / 2);
    QRectF r(right - w, std::max(area.top() + 4, fig.top() - h - 4), w, h);
    QPainterPath b;
    b.addRoundedRect(r, 8, 8);
    QPainterPath tip;
    double cx = fig.center().x();
    tip.addPolygon(QPolygonF({{cx - 7, r.bottom() - 2}, {cx + 7, r.bottom() - 2}, {cx, r.bottom() + 9}, {cx - 7, r.bottom() - 2}}));
    p.setPen(QPen(t.err, 1.5));
    p.setBrush(t.statusBg);
    p.drawPath(b.united(tip));
    p.setPen(t.fg);
    p.drawText(r, Qt::AlignCenter, txt);
}

} // namespace

void paintBackdrop(QPainter &p, const Theme &t, const QRectF &area) {
    if (t.decor == Decor::None || area.isEmpty()) return;
    // nur neu malen, wenn sich Thema, Größe oder Schrift ändert
    static QImage cache;
    static QString cacheKey;
    double dpr = p.device()->devicePixelRatioF();
    QString key = QString("%1|%2x%3|%4|%5").arg(int(t.decor)).arg(area.width()).arg(area.height()).arg(dpr).arg(p.font().family());
    if (key != cacheKey) {
        cache = QImage((area.size() * dpr).toSize(), QImage::Format_ARGB32_Premultiplied);
        cache.setDevicePixelRatio(dpr);
        cache.fill(t.bg);
        QPainter q(&cache);
        q.setRenderHint(QPainter::Antialiasing);
        q.setFont(p.font());
        QRectF a(QPointF(0, 0), area.size());
        switch (t.decor) {
        case Decor::Synthwave: synthwave(q, t, a); break;
        case Decor::Space: space(q, t, a); break;
        case Decor::Matrix: matrix(q, t, a); break;
        case Decor::EightBit: eightBit(q, t, a); break;
        case Decor::Duck: bath(q, t, a); break;
        case Decor::Cat: paws(q, t, a); break;
        default: break;
        }
        cacheKey = key;
    }
    p.drawImage(area.topLeft(), cache);
}

QRectF figureRect(const Theme &t, const QRectF &area) {
    if (t.decor == Decor::None || area.width() < 380 || area.height() < 200) return {};
    double s = std::clamp(std::min(area.width() * 0.24, area.height() * 0.36), 80.0, 180.0);
    double bottom = area.bottom();
    if (t.decor == Decor::Synthwave) bottom = horizon(area);
    if (t.decor == Decor::Space) bottom -= 14;
    if (t.decor == Decor::Matrix) bottom -= 6;
    if (t.decor == Decor::EightBit) bottom -= Block - s * 0.18; // Füße auf den Klötzchen
    if (t.decor == Decor::Duck) bottom -= 12;
    return QRectF(area.right() - s - 28, bottom - s, s, s);
}

void paintFigureIn(QPainter &p, const Theme &t, const QRectF &r, const State &s) {
    if (t.decor == Decor::None || r.isEmpty()) return;
    QPointF g = gaze(r, s.look, 1);
    p.save();
    p.translate(r.topLeft());
    p.scale(r.width() / 100, r.height() / 100);
    p.setPen(Qt::NoPen);
    switch (t.decor) {
    case Decor::Synthwave: sun(p, s, g); break;
    case Decor::Space: planet(p, s, g); break;
    case Decor::Matrix: rabbit(p, t, s); break;
    case Decor::EightBit: critter(p, t, s); break;
    case Decor::Duck: duck(p, s, g); break;
    case Decor::Cat: cat(p, s, g); break;
    default: break;
    }
    p.restore();
}

void paintFigure(QPainter &p, const Theme &t, const QRectF &area, const State &s) {
    QRectF r = figureRect(t, area);
    if (r.isEmpty()) return;
    if (s.crowded) {
        // als Ganzes blass machen, sonst scheinen überlappende Teile durch
        double dpr = p.device()->devicePixelRatioF();
        QImage layer((area.size() * dpr).toSize(), QImage::Format_ARGB32_Premultiplied);
        layer.setDevicePixelRatio(dpr);
        layer.fill(Qt::transparent);
        QPainter q(&layer);
        q.setRenderHint(QPainter::Antialiasing);
        q.setFont(p.font());
        State solo = s;
        solo.crowded = solo.error = false;
        solo.look -= area.topLeft();
        paintFigure(q, t, QRectF(QPointF(0, 0), area.size()), solo);
        q.end();
        p.save();
        p.setOpacity(0.18);
        p.drawImage(area.topLeft(), layer);
        p.restore();
        return;
    }
    p.save();
    p.setClipRect(area);
    paintFigureIn(p, t, r, s);
    if (t.decor == Decor::Duck) { // vordere Welle: Ente sitzt im Wasser
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(159, 212, 229, 215));
        p.drawPath(wave(area, area.bottom() - 24, 5, 34, 2.2));
    }
    if (s.error && !s.quiet) bubble(p, t, r, area, errorText(t.decor));
    p.restore();
}

} // namespace decor
