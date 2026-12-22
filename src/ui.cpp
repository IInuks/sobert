#include "ui.h"
#include "decor.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <algorithm>
#include <cmath>

namespace ui {
namespace {

QFont scaled(QFont f, double k) {
    f.setPointSizeF(f.pointSizeF() * k);
    return f;
}

// Hintergrund einer Einstellungszeile, wenn sie dran ist
void rowBackground(QPainter &p, const QWidget *w, const Theme &t) {
    if (!w->hasFocus() && !w->underMouse()) return;
    QColor c = w->hasFocus() ? t.sel : t.raised();
    if (w->hasFocus()) c.setAlphaF(0.6);
    p.setPen(Qt::NoPen);
    p.setBrush(c);
    p.drawRoundedRect(QRectF(w->rect()).adjusted(0, 1, 0, -1), 8, 8);
}

int rowHeight(const QFont &f, bool detail) {
    double h = QFontMetricsF(f).height() + 14;
    if (detail) h += QFontMetricsF(scaled(f, 0.86)).height() + 1;
    return int(std::ceil(h));
}

void rowText(QPainter &p, const QWidget *w, const Theme &t, const QString &title, const QString &detail, double right) {
    QFontMetricsF fm(w->font());
    p.setFont(w->font());
    p.setPen(t.fg);
    double y = 7;
    p.drawText(QPointF(12, y + fm.ascent()), fm.elidedText(title, Qt::ElideRight, right - 12));
    if (detail.isEmpty()) return;
    QFont df = scaled(w->font(), 0.86);
    QFontMetricsF dm(df);
    p.setFont(df);
    p.setPen(t.hint);
    p.drawText(QPointF(12, y + fm.height() + 1 + dm.ascent()), dm.elidedText(detail, Qt::ElideRight, right - 12));
}

} // namespace

// ---------- Tastenhinweise ----------

double keyCapWidth(const QFont &f, const QString &key) {
    QFontMetricsF fm(f);
    return std::max(fm.horizontalAdvance(key) + 10, fm.height() + 2);
}

void drawKeyCap(QPainter &p, const Theme &t, const QRectF &r, const QString &key) {
    p.setPen(QPen(t.line(), 1));
    p.setBrush(t.raised());
    p.drawRoundedRect(r.adjusted(0.5, 0.5, -0.5, -0.5), 4, 4);
    p.setPen(t.fg);
    p.drawText(r, Qt::AlignCenter, key);
}

KeyHints::KeyHints(Items i, const Theme &t, QWidget *parent) : QWidget(parent), items(std::move(i)), thm(&t) {
    setFont(scaled(font(), 0.88));
    QSizePolicy sp(QSizePolicy::Preferred, QSizePolicy::Minimum);
    sp.setHeightForWidth(true);
    setSizePolicy(sp);
}

int KeyHints::place(int w, QPainter *p) const {
    QFontMetricsF fm(font());
    double x = 0, y = 0, capH = fm.height() + 4, rowH = capH + 5;
    for (auto &[key, label] : items) {
        double kw = keyCapWidth(font(), key), lw = fm.horizontalAdvance(label);
        if (x > 0 && x + kw + 5 + lw > w) { x = 0; y += rowH; }
        if (p) {
            drawKeyCap(*p, *thm, QRectF(x, y, kw, capH), key);
            p->setPen(thm->hint);
            p->drawText(QRectF(x + kw + 5, y, lw + 2, capH), Qt::AlignVCenter, label);
        }
        x += kw + 5 + lw + 14;
    }
    return int(std::ceil(y + capH));
}

void KeyHints::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setFont(font());
    place(width(), &p);
}

// ---------- Schalter ----------

SwitchRow::SwitchRow(const QString &title, const QString &d, const Theme *const *t, QWidget *parent)
    : QCheckBox(title, parent), detail(d), thm(t) {
    setAccessibleDescription(d);
    setCursor(Qt::PointingHandCursor);
    setAttribute(Qt::WA_Hover);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

QSize SwitchRow::sizeHint() const { return {520, rowHeight(font(), !detail.isEmpty())}; }

void SwitchRow::paintEvent(QPaintEvent *) {
    const Theme &t = **thm;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    rowBackground(p, this, t);
    const double w = 36, h = 20;
    QRectF s(width() - w - 14, (height() - h) / 2.0, w, h);
    rowText(p, this, t, text(), detail, s.left() - 12);
    bool on = isChecked();
    QColor track = on ? t.accent : Theme::mix(t.bg, t.fg, 0.16);
    p.setPen(QPen(on ? t.accent : Theme::mix(t.bg, t.fg, 0.42), 1));
    p.setBrush(track);
    p.drawRoundedRect(s.adjusted(0.5, 0.5, -0.5, -0.5), h / 2, h / 2);
    p.setPen(Qt::NoPen);
    p.setBrush(on ? t.on(t.accent) : t.hint);
    p.drawEllipse(QPointF(on ? s.right() - h / 2 : s.left() + h / 2, s.center().y()), h / 2 - 4, h / 2 - 4);
}

// ---------- Wert mit Pfeilen ----------

StepRow::StepRow(const QString &ti, const Theme *const *t, QWidget *parent) : QWidget(parent), title(ti), thm(t) {
    setAccessibleName(ti);
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_Hover);
    setCursor(Qt::PointingHandCursor);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

QSize StepRow::sizeHint() const { return {520, rowHeight(font(), true)}; }

void StepRow::paintEvent(QPaintEvent *) {
    const Theme &t = **thm;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    rowBackground(p, this, t);
    QRectF r(width() - 104, 0, 90, height());
    rowText(p, this, t, title, detail ? detail() : QString(), r.left() - 12);
    p.setFont(font());
    p.setPen(t.fg);
    p.drawText(r, Qt::AlignCenter, value ? value() : QString());
    p.setPen(t.link());
    p.drawText(r, Qt::AlignVCenter | Qt::AlignLeft, "◀");
    p.drawText(r, Qt::AlignVCenter | Qt::AlignRight, "▶");
}

void StepRow::keyPressEvent(QKeyEvent *e) {
    switch (e->key()) {
    case Qt::Key_Left: case Qt::Key_H: onStep(-1); update(); return;
    case Qt::Key_Right: case Qt::Key_L: case Qt::Key_Space: onStep(1); update(); return;
    default: e->ignore();
    }
}

void StepRow::mousePressEvent(QMouseEvent *e) {
    if (e->position().x() < width() - 112) return;
    onStep(e->position().x() < width() - 59 ? -1 : 1);
    update();
}

// ---------- Farbthemen ----------

static constexpr int Cols = 6;
static constexpr double Gap = 8;

ThemePicker::ThemePicker(const Theme *const *t, QWidget *parent) : QWidget(parent), thm(t) {
    setAccessibleName("Farbthema");
    setFocusPolicy(Qt::StrongFocus);
    setCursor(Qt::PointingHandCursor);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

static double tileHeight(const QFont &f) { return 54 + QFontMetricsF(f).height() + 4; }

QSize ThemePicker::sizeHint() const {
    int rows = (int(themes().size()) + Cols - 1) / Cols;
    return {520, int(std::ceil(rows * (tileHeight(font()) + Gap) + 8))};
}

QRectF ThemePicker::tile(int k) const {
    double w = (width() - 16 - (Cols - 1) * Gap) / Cols, h = tileHeight(font());
    return QRectF(8 + (k % Cols) * (w + Gap), 6 + (k / Cols) * (h + Gap), w, h);
}

void ThemePicker::paintEvent(QPaintEvent *) {
    const Theme &cur = **thm;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    QFont small = scaled(font(), 0.84), math = scaled(font(), 1.15);
    for (int k = 0; k < int(themes().size()); ++k) {
        const Theme &t = themes()[k];
        bool on = t.name == cur.name;
        QRectF r = tile(k), card(r.left(), r.top(), r.width(), 54);
        p.setPen(QPen(on ? cur.link() : cur.line(), on ? 2.5 : 1));
        p.setBrush(t.bg);
        p.drawRoundedRect(card, 8, 8);
        p.setFont(math);
        p.setPen(t.mathFg);
        p.drawText(QPointF(card.left() + 10, card.top() + 25), "x²");
        p.setPen(Qt::NoPen);
        double dx = card.left() + 13;
        for (const QColor &c : {t.modeNormal, t.modeInsert, t.modeVisual}) {
            p.setBrush(c);
            p.drawEllipse(QPointF(dx, card.bottom() - 12), 3.5, 3.5);
            dx += 11;
        }
        if (t.decor != Decor::None) {
            decor::State s;
            s.awake = on;
            s.look = card.topLeft();
            decor::paintFigureIn(p, t, QRectF(card.right() - 42, card.bottom() - 42, 36, 36), s);
        }
        p.setFont(small);
        p.setPen(on ? cur.fg : cur.hint);
        p.drawText(QRectF(r.left(), card.bottom() + 3, r.width(), r.bottom() - card.bottom()), Qt::AlignHCenter | Qt::AlignTop, t.name);
    }
    if (hasFocus()) {
        p.setPen(QPen(cur.link(), 1, Qt::DotLine));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 8, 8);
    }
}

void ThemePicker::keyPressEvent(QKeyEvent *e) {
    int n = int(themes().size()), k = themeIndex((*thm)->name);
    switch (e->key()) {
    case Qt::Key_Left: case Qt::Key_H: onPick((k + n - 1) % n); return;
    case Qt::Key_Right: case Qt::Key_L: case Qt::Key_Space: onPick((k + 1) % n); return;
    default: e->ignore();
    }
}

void ThemePicker::mousePressEvent(QMouseEvent *e) {
    for (int k = 0; k < int(themes().size()); ++k)
        if (tile(k).contains(e->position())) { onPick(k); return; }
}

} // namespace ui
