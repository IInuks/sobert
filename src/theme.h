// Farbthemen für Editor, Menüs und Dialoge
#pragma once

#include <QColor>
#include <QString>
#include <vector>

struct Theme {
    QString name;
    bool light;
    QColor bg, fg, mathFg, gutter, gutterCur, curLine, sel, cursor, statusBg, err, hint, accent;
    QColor gutterLine; // Trennlinie neben den Zeilennummern (ungültig = keine)
    QColor grid;       // Karo-Raster (ungültig = keins)
    QColor modeNormal, modeInsert, modeVisual, modeCmd;

    QString menuSheet() const {
        QString panel = statusBg.name(), sel = accent.name(), t = fg.name();
        return QString("QMainWindow{background:%1;} QMenuBar{background:%2;color:%3;}"
                       "QMenuBar::item:selected{background:%4;color:%5;} QMenu{background:%2;color:%3;}"
                       "QMenu::item:selected{background:%4;color:%5;}")
            .arg(bg.name(), panel, t, sel, light ? "#ffffff" : t);
    }
    QString dialogSheet() const {
        return QString("QDialog{background:%1;} QCheckBox,QLabel#choice{color:%2;padding:6px;}"
                       "QCheckBox:focus,QLabel#choice:focus{background:%3;border-radius:4px;} QLabel{color:%4;}"
                       "QTextBrowser{background:%1;color:%2;border:none;}"
                       "QTabWidget::pane{border:none;} QTabBar::tab{background:%3;color:%2;padding:6px 14px;}"
                       "QTabBar::tab:selected{background:%5;color:%6;}")
            .arg(bg.name(), fg.name(), statusBg.name(), hint.name(), accent.name(), light ? "#ffffff" : fg.name());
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
