// Farbthemen für Editor, Menüs und Dialoge
#pragma once

#include <QColor>
#include <QString>
#include <algorithm>
#include <cmath>
#include <vector>

// Hintergrundbild und Figur dazu (siehe decor.cpp)
enum class Decor { None, Synthwave, Space, Matrix, EightBit, Duck, Cat };

struct Theme {
    QString name;
    bool light;
    QColor bg, fg, mathFg, gutter, gutterCur, curLine, sel, cursor, statusBg, err, hint, accent;
    QColor gutterLine; // Trennlinie neben den Zeilennummern (ungültig = keine)
    QColor grid;       // Karo-Raster (ungültig = keins)
    QColor modeNormal, modeInsert, modeVisual, modeCmd;
    Decor decor = Decor::None;

    static QColor mix(const QColor &a, const QColor &b, double f) {
        return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * f, a.greenF() + (b.greenF() - a.greenF()) * f,
                                a.blueF() + (b.blueF() - a.blueF()) * f);
    }
    static double contrast(const QColor &a, const QColor &b) {
        auto lum = [](const QColor &c) {
            auto ch = [](double v) { return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); };
            return 0.2126 * ch(c.redF()) + 0.7152 * ch(c.greenF()) + 0.0722 * ch(c.blueF());
        };
        double x = lum(a), y = lum(b);
        return (std::max(x, y) + 0.05) / (std::min(x, y) + 0.05);
    }
    // am besten lesbare Schriftfarbe auf c
    QColor on(const QColor &c) const {
        QColor best = fg;
        for (const QColor &k : {bg, QColor("#ffffff")})
            if (contrast(k, c) > contrast(best, c)) best = k;
        return best;
    }
    QColor link() const { return modeNormal; }             // Akzent, der auch als Schrift lesbar ist
    QColor raised() const { return mix(statusBg, fg, 0.05); } // Tasten, Knöpfe
    QColor line() const { return mix(bg, fg, light ? 0.16 : 0.2); }

    // Rollbalken, Knöpfe und Eingabefelder, überall gleich
    QString baseSheet() const {
        return QString("QScrollBar:vertical{background:transparent;width:10px;margin:2px;}"
                       "QScrollBar::handle:vertical{background:%1;border-radius:3px;min-height:30px;}"
                       "QScrollBar::handle:vertical:hover{background:%2;}"
                       "QScrollBar::add-line,QScrollBar::sub-line{height:0;width:0;}"
                       "QScrollBar::add-page,QScrollBar::sub-page{background:transparent;}"
                       "QLineEdit{background:%3;color:%4;border:1px solid %1;border-radius:6px;padding:7px 9px;"
                       "selection-background-color:%5;selection-color:%6;}"
                       "QLineEdit:focus{border-color:%7;}")
            .arg(mix(bg, fg, 0.25).name(), hint.name(), statusBg.name(), fg.name(), accent.name(), on(accent).name(),
                 link().name());
    }
    QString menuSheet() const {
        return QString("QMainWindow{background:%1;} QMenuBar{background:%2;color:%3;padding:2px 4px;}"
                       "QMenuBar::item{padding:4px 10px;border-radius:5px;background:transparent;}"
                       "QMenuBar::item:selected{background:%4;color:%5;}"
                       "QMenu{background:%2;color:%3;border:1px solid %6;padding:5px;}"
                       "QMenu::item{padding:6px 22px 6px 26px;border-radius:5px;}"
                       "QMenu::item:selected{background:%4;color:%5;}"
                       "QMenu::separator{height:1px;background:%6;margin:5px 8px;}"
                       // kleine Rückfragen (Speichern?, Dateiname)
                       "QMessageBox,QInputDialog{background:%1;} QMessageBox QLabel,QInputDialog QLabel{color:%3;}"
                       "QMessageBox QPushButton,QInputDialog QPushButton{background:%7;color:%3;border:1px solid %6;"
                       "border-radius:6px;padding:6px 16px;min-width:70px;}"
                       "QMessageBox QPushButton:focus,QInputDialog QPushButton:focus{background:%4;color:%5;}")
                   .arg(bg.name(), statusBg.name(), fg.name(), accent.name(), on(accent).name(), line().name(),
                        raised().name()) +
               baseSheet();
    }
    QString dialogSheet() const {
        return QString("QDialog{background:%1;} QLabel{color:%2;} QTextBrowser{background:%1;color:%2;border:none;}"
                       "QScrollArea,QWidget#page{background:%1;border:none;}"
                       "QTabWidget::pane{border:none;} QTabWidget::tab-bar{left:4px;}"
                       "QTabBar::tab{background:transparent;color:%3;padding:7px 16px;margin:2px 4px 8px 0;border-radius:6px;}"
                       "QTabBar::tab:hover{background:%4;} QTabBar::tab:selected{background:%5;color:%6;}")
                   .arg(bg.name(), fg.name(), hint.name(), raised().name(), accent.name(), on(accent).name()) +
               baseSheet();
    }
};

inline const std::vector<Theme> &themes() {
    static const std::vector<Theme> t = {
        {"Dunkel", false, QColor("#1e1f24"), QColor("#d7dae0"), QColor("#e2e6ee"), QColor("#5c6370"), QColor("#e5c07b"),
         QColor("#25272e"), QColor("#3e4a5e"), QColor("#e6e6e6"), QColor("#2a2d34"), QColor("#e06c75"), QColor("#7f8794"),
         QColor("#3d5a80"), QColor(), QColor(),
         QColor("#61afef"), QColor("#98c379"), QColor("#c678dd"), QColor("#e5c07b")},
        {"Weiß", true, QColor("#ffffff"), QColor("#1b1b1b"), QColor("#000000"), QColor("#a0a0a0"), QColor("#1b1b1b"),
         QColor("#ffffff"), QColor("#cfe2ff"), QColor("#1b1b1b"), QColor("#f2f2f2"), QColor("#c0392b"), QColor("#808080"),
         QColor("#2f6fdf"), QColor("#e4e4e4"), QColor(),
         QColor("#2f6fdf"), QColor("#2e8b3d"), QColor("#8e44ad"), QColor("#b7791f")},
        {"Karopapier", true, QColor("#fcfbf6"), QColor("#1f2a44"), QColor("#14203a"), QColor("#9aa3b5"), QColor("#c0392b"),
         QColor("#f3f1e6"), QColor("#cfe0f5"), QColor("#1f2a44"), QColor("#ecebe2"), QColor("#c0392b"), QColor("#7d8597"),
         QColor("#3b6ea8"), QColor("#e39a9a"), QColor("#dde6f0"),
         QColor("#3b6ea8"), QColor("#2e8b3d"), QColor("#8e44ad"), QColor("#b7791f")},
        {"Tafel", false, QColor("#28392f"), QColor("#eef0e6"), QColor("#f6f7ef"), QColor("#7f9a88"), QColor("#f2e3a0"),
         QColor("#2f4337"), QColor("#4a6455"), QColor("#f6f7ef"), QColor("#213028"), QColor("#f2a0a0"), QColor("#9fb5a6"),
         QColor("#4f7a62"), QColor("#3c5446"), QColor(),
         QColor("#a8d0f0"), QColor("#c8e6a0"), QColor("#e0b8f0"), QColor("#f2e3a0")},
        {"Nord", false, QColor("#2e3440"), QColor("#d8dee9"), QColor("#eceff4"), QColor("#616e88"), QColor("#ebcb8b"),
         QColor("#353c4a"), QColor("#434c5e"), QColor("#eceff4"), QColor("#3b4252"), QColor("#bf616a"), QColor("#8892a6"),
         QColor("#5e81ac"), QColor(), QColor(),
         QColor("#88c0d0"), QColor("#a3be8c"), QColor("#b48ead"), QColor("#ebcb8b")},
        {"Sepia", true, QColor("#f6efe0"), QColor("#4a3b2a"), QColor("#3a2c1c"), QColor("#b0a08a"), QColor("#8a5a2b"),
         QColor("#efe6d2"), QColor("#e3d3b0"), QColor("#4a3b2a"), QColor("#ebe1cc"), QColor("#a8432f"), QColor("#8f7f69"),
         QColor("#8a5a2b"), QColor("#e2d6bd"), QColor(),
         QColor("#5b7fa6"), QColor("#5f8a3a"), QColor("#8e5a8a"), QColor("#a8742b")},
        {"Synthwave", false, QColor("#1a1033"), QColor("#f3e6ff"), QColor("#ffffff"), QColor("#7d62a8"), QColor("#ffd86b"),
         QColor("#2a1a4d"), QColor("#5a2f86"), QColor("#36f9f6"), QColor("#26164a"), QColor("#ff6b81"), QColor("#a992cf"),
         QColor("#c23a96"), QColor(), QColor(),
         QColor("#36f9f6"), QColor("#ff7ad9"), QColor("#b893ff"), QColor("#ffd86b"), Decor::Synthwave},
        {"Weltraum", false, QColor("#0b0e20"), QColor("#dfe5fa"), QColor("#f2f5ff"), QColor("#5a648f"), QColor("#ffd48a"),
         QColor("#171c38"), QColor("#2f3d74"), QColor("#ffffff"), QColor("#151a33"), QColor("#ff7a6b"), QColor("#8d97c9"),
         QColor("#4a63b8"), QColor(), QColor(),
         QColor("#7fb2ff"), QColor("#8fe0b0"), QColor("#d49bff"), QColor("#ffd48a"), Decor::Space},
        {"Matrix", false, QColor("#050b07"), QColor("#7dfc9a"), QColor("#a8ffbd"), QColor("#2f7a45"), QColor("#d6ffe0"),
         QColor("#0c1c11"), QColor("#14502a"), QColor("#d6ffe0"), QColor("#0a160d"), QColor("#ff5f56"), QColor("#4fae69"),
         QColor("#1c7a3c"), QColor(), QColor(),
         QColor("#3dff74"), QColor("#b6ff5c"), QColor("#5cffd6"), QColor("#f2ff7a"), Decor::Matrix},
        {"8-Bit", true, QColor("#c5cf9f"), QColor("#1f2a10"), QColor("#161f0a"), QColor("#6c7c49"), QColor("#1f2a10"),
         QColor("#b7c28e"), QColor("#9bab70"), QColor("#1f2a10"), QColor("#aebb84"), QColor("#8c1d18"), QColor("#56653a"),
         QColor("#4a5f2a"), QColor(), QColor(),
         QColor("#33421c"), QColor("#3f6212"), QColor("#5b4a1a"), QColor("#6b3f12"), Decor::EightBit},
        {"Badeente", true, QColor("#e6f5f9"), QColor("#17343f"), QColor("#0e2831"), QColor("#6b97a6"), QColor("#c25e00"),
         QColor("#d6edf3"), QColor("#ffe08a"), QColor("#17343f"), QColor("#cfe8ef"), QColor("#c62f2f"), QColor("#557a87"),
         QColor("#b85600"), QColor(), QColor(),
         QColor("#1f7a99"), QColor("#3d8b2f"), QColor("#9a4fa8"), QColor("#b85600"), Decor::Duck},
        {"Katze", true, QColor("#fff5f0"), QColor("#3b3542"), QColor("#2a2530"), QColor("#ad8a84"), QColor("#c2506a"),
         QColor("#ffebe4"), QColor("#ffd0c9"), QColor("#3b3542"), QColor("#fbe3dc"), QColor("#c22f45"), QColor("#8f747a"),
         QColor("#b8476a"), QColor("#f3d3cb"), QColor(),
         QColor("#6a5acd"), QColor("#3f8a4f"), QColor("#b8476a"), QColor("#a8681c"), Decor::Cat},
    };
    return t;
}

inline const Theme &themeByName(const QString &n) {
    for (auto &t : themes())
        if (t.name.compare(n, Qt::CaseInsensitive) == 0) return t;
    return themes().front();
}

inline int themeIndex(const QString &n) {
    for (size_t k = 0; k < themes().size(); ++k)
        if (themes()[k].name.compare(n, Qt::CaseInsensitive) == 0) return int(k);
    return 0;
}
