// Gemeinsame Bausteine der Oberfläche: Tastenhinweise, Schalter, Theme-Auswahl
#pragma once

#include "theme.h"

#include <QCheckBox>
#include <QWidget>
#include <functional>
#include <utility>
#include <vector>

class QPainter;

namespace ui {

// Taste als kleines Kästchen; gibt die Breite zurück
double keyCapWidth(const QFont &f, const QString &key);
void drawKeyCap(QPainter &p, const Theme &t, const QRectF &r, const QString &key);

// Zeile(n) aus "Taste Bedeutung", bricht bei wenig Platz um
class KeyHints : public QWidget {
public:
    using Items = std::vector<std::pair<QString, QString>>;
    KeyHints(Items items, const Theme &t, QWidget *parent);
    void setTheme(const Theme &t) { thm = &t; update(); }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int w) const override { return place(w, nullptr); }
    QSize sizeHint() const override { return {420, heightForWidth(std::max(420, width()))}; }
    QSize minimumSizeHint() const override { return {200, 0}; }

protected:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override { setMinimumHeight(heightForWidth(width())); }

private:
    Items items;
    const Theme *thm;
    int place(int w, QPainter *p) const;
};

// Einstellung mit Titel, Erklärung und Schalter rechts
class SwitchRow : public QCheckBox {
public:
    SwitchRow(const QString &title, const QString &detail, const Theme *const *t, QWidget *parent);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override { return {200, sizeHint().height()}; }

protected:
    void paintEvent(QPaintEvent *) override;
    bool hitButton(const QPoint &p) const override { return rect().contains(p); }

private:
    QString detail;
    const Theme *const *thm;
};

// Einstellung mit Wert: ← → / h l / Leertaste / Klick auf die Pfeile
class StepRow : public QWidget {
public:
    std::function<void(int dir)> onStep;
    std::function<QString()> value, detail;
    StepRow(const QString &title, const Theme *const *t, QWidget *parent);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *) override;
    void keyPressEvent(QKeyEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;

private:
    QString title;
    const Theme *const *thm;
};

// alle Farbthemen als kleine Vorschau-Kacheln
class ThemePicker : public QWidget {
public:
    std::function<void(int index)> onPick;
    ThemePicker(const Theme *const *t, QWidget *parent);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *) override;
    void keyPressEvent(QKeyEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;

private:
    const Theme *const *thm;
    QRectF tile(int k) const;
};

} // namespace ui
