#include "charmenu.h"
#include "ui.h"

#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollArea>
#include <QVBoxLayout>

const std::vector<CharEntry> &charEntries() {
    static const std::vector<CharEntry> list = {
        // Wurzeln & Brüche
        {"√", "√()", 1, "wurzel quadratwurzel sqrt root", "Wurzeln & Brüche"},
        {"∛", "∛()", 1, "dritte wurzel kubikwurzel cbrt", "Wurzeln & Brüche"},
        {"∜", "∜()", 1, "vierte wurzel", "Wurzeln & Brüche"},
        {"ⁿ√", "√[]()", 3, "n-te wurzel index nroot", "Wurzeln & Brüche"},
        {"a/b", "()/()", 4, "bruch fraction geteilt", "Wurzeln & Brüche"},
        {"xⁿ", "^()", 1, "hoch potenz exponent", "Wurzeln & Brüche"},
        {"x²", "^2", 0, "hoch zwei quadrat", "Wurzeln & Brüche"},
        {"x³", "^3", 0, "hoch drei kubik", "Wurzeln & Brüche"},
        {"@n", "@", 0, "zeile ergebnis referenz verweis at", "Wurzeln & Brüche"},
        // Funktionen
        {"sin", "sin()", 1, "sinus sin trigonometrie winkel", "Funktionen"},
        {"cos", "cos()", 1, "kosinus cosinus cos", "Funktionen"},
        {"tan", "tan()", 1, "tangens tan", "Funktionen"},
        {"sin⁻¹", "arcsin()", 1, "arcsin arkussinus asin umkehr", "Funktionen"},
        {"cos⁻¹", "arccos()", 1, "arccos arkuskosinus acos umkehr", "Funktionen"},
        {"tan⁻¹", "arctan()", 1, "arctan arkustangens atan umkehr", "Funktionen"},
        {"cot", "cot()", 1, "kotangens cot", "Funktionen"},
        {"ln", "ln()", 1, "ln natürlicher logarithmus", "Funktionen"},
        {"log", "log()", 1, "log lg zehnerlogarithmus logarithmus", "Funktionen"},
        {"eˣ", "exp()", 1, "exp e hoch exponentialfunktion", "Funktionen"},
        {"|x|", "abs()", 1, "abs betrag absolut", "Funktionen"},
        {"sinh", "sinh()", 1, "sinh hyperbel", "Funktionen"},
        {"cosh", "cosh()", 1, "cosh hyperbel", "Funktionen"},
        {"tanh", "tanh()", 1, "tanh hyperbel", "Funktionen"},
        // Operatoren
        {"·", "·", 0, "mal punkt multiplikation", "Rechenzeichen"},
        {"×", "×", 0, "mal kreuz", "Rechenzeichen"},
        {"÷", "÷", 0, "geteilt division", "Rechenzeichen"},
        {"±", "±", 0, "plusminus", "Rechenzeichen"},
        {"∓", "∓", 0, "minusplus", "Rechenzeichen"},
        {"≠", "≠", 0, "ungleich", "Rechenzeichen"},
        {"≈", "≈", 0, "ungefähr ca", "Rechenzeichen"},
        {"≤", "≤", 0, "kleiner gleich", "Rechenzeichen"},
        {"≥", "≥", 0, "größer gleich groesser", "Rechenzeichen"},
        {"≡", "≡", 0, "identisch kongruent", "Rechenzeichen"},
        {"∝", "∝", 0, "proportional", "Rechenzeichen"},
        {"∞", "∞", 0, "unendlich", "Rechenzeichen"},
        {"%", "%", 0, "prozent", "Rechenzeichen"},
        {"‰", "‰", 0, "promille", "Rechenzeichen"},
        {"°", "°", 0, "grad", "Rechenzeichen"},
        // Analysis
        {"∑", "∑", 0, "summe sigma", "Analysis"},
        {"∏", "∏", 0, "produkt", "Analysis"},
        {"∫", "∫", 0, "integral", "Analysis"},
        {"∂", "∂", 0, "partiell ableitung", "Analysis"},
        {"∇", "∇", 0, "nabla", "Analysis"},
        {"Δ", "Δ", 0, "delta differenz", "Analysis"},
        {"lim", "lim ", 0, "limes grenzwert", "Analysis"},
        {"′", "′", 0, "strich ableitung", "Analysis"},
        // Griechisch
        {"α", "α", 0, "alpha", "Griechisch"},
        {"β", "β", 0, "beta", "Griechisch"},
        {"γ", "γ", 0, "gamma", "Griechisch"},
        {"δ", "δ", 0, "delta klein", "Griechisch"},
        {"ε", "ε", 0, "epsilon", "Griechisch"},
        {"θ", "θ", 0, "theta", "Griechisch"},
        {"λ", "λ", 0, "lambda", "Griechisch"},
        {"μ", "μ", 0, "my mu mikro", "Griechisch"},
        {"π", "π", 0, "pi kreiszahl", "Griechisch"},
        {"ρ", "ρ", 0, "rho", "Griechisch"},
        {"σ", "σ", 0, "sigma klein", "Griechisch"},
        {"τ", "τ", 0, "tau", "Griechisch"},
        {"φ", "φ", 0, "phi", "Griechisch"},
        {"ω", "ω", 0, "omega klein", "Griechisch"},
        {"Ω", "Ω", 0, "omega ohm", "Griechisch"},
        {"Σ", "Σ", 0, "sigma groß", "Griechisch"},
        {"Φ", "Φ", 0, "phi groß", "Griechisch"},
        // Mengen
        {"∈", "∈", 0, "element in", "Mengen"},
        {"∉", "∉", 0, "nicht element", "Mengen"},
        {"⊂", "⊂", 0, "teilmenge", "Mengen"},
        {"⊆", "⊆", 0, "teilmenge gleich", "Mengen"},
        {"∪", "∪", 0, "vereinigung", "Mengen"},
        {"∩", "∩", 0, "schnitt schnittmenge", "Mengen"},
        {"∖", "∖", 0, "ohne differenz", "Mengen"},
        {"∅", "∅", 0, "leere menge", "Mengen"},
        {"ℕ", "ℕ", 0, "natürliche zahlen n", "Mengen"},
        {"ℤ", "ℤ", 0, "ganze zahlen z", "Mengen"},
        {"ℚ", "ℚ", 0, "rationale zahlen q", "Mengen"},
        {"ℝ", "ℝ", 0, "reelle zahlen r", "Mengen"},
        {"ℂ", "ℂ", 0, "komplexe zahlen c", "Mengen"},
        // Logik & Pfeile
        {"∧", "∧", 0, "und and", "Logik & Pfeile"},
        {"∨", "∨", 0, "oder or", "Logik & Pfeile"},
        {"¬", "¬", 0, "nicht not", "Logik & Pfeile"},
        {"∀", "∀", 0, "für alle", "Logik & Pfeile"},
        {"∃", "∃", 0, "es gibt existiert", "Logik & Pfeile"},
        {"⇒", "⇒", 0, "folgt implikation", "Logik & Pfeile"},
        {"⇔", "⇔", 0, "äquivalent genau dann", "Logik & Pfeile"},
        {"→", "→", 0, "pfeil rechts", "Logik & Pfeile"},
        {"←", "←", 0, "pfeil links", "Logik & Pfeile"},
        {"↔", "↔", 0, "pfeil beide", "Logik & Pfeile"},
        {"↦", "↦", 0, "abbildung maps", "Logik & Pfeile"},
        // Geometrie
        {"∠", "∠", 0, "winkel", "Geometrie"},
        {"⊥", "⊥", 0, "senkrecht orthogonal", "Geometrie"},
        {"∥", "∥", 0, "parallel", "Geometrie"},
        {"△", "△", 0, "dreieck", "Geometrie"},
        {"≅", "≅", 0, "kongruent", "Geometrie"},
        {"∼", "∼", 0, "ähnlich", "Geometrie"},
        // Indizes
        {"₀", "₀", 0, "index tief 0", "Hoch & Tief"},
        {"₁", "₁", 0, "index tief 1", "Hoch & Tief"},
        {"₂", "₂", 0, "index tief 2", "Hoch & Tief"},
        {"₃", "₃", 0, "index tief 3", "Hoch & Tief"},
        {"ₙ", "ₙ", 0, "index tief n", "Hoch & Tief"},
        {"²", "²", 0, "hoch 2 zeichen", "Hoch & Tief"},
        {"³", "³", 0, "hoch 3 zeichen", "Hoch & Tief"},
        {"⁻¹", "⁻¹", 0, "hoch minus eins invers", "Hoch & Tief"},
    };
    return list;
}

// ---------- Raster ----------

class CharGrid : public QWidget {
public:
    std::vector<const CharEntry *> shown;
    int sel = 0;
    std::function<void(const CharEntry *)> onPick;
    std::function<void()> onSelect; // andere Auswahl: Name unten zeigen
    const Theme *thm;
    static constexpr int cell = 50, cols = 10, headerH = 28;

    struct Cell { QRect r; int idx; };
    std::vector<Cell> cellList;
    std::vector<std::pair<int, QString>> headers; // y, Text

    CharGrid(QWidget *p, const Theme &t) : QWidget(p), thm(&t) { setMouseTracking(true); }

    void setFilter(const QString &q) {
        shown.clear();
        QString needle = q.trimmed().toLower();
        for (auto &e : charEntries())
            if (needle.isEmpty() || e.names.contains(needle) || e.show.contains(needle)) shown.push_back(&e);
        if (shown.empty())
            for (auto &e : charEntries())
                if (e.group.toLower().contains(needle)) shown.push_back(&e);
        sel = 0;
        relayout();
        changed();
    }

    void relayout() {
        cellList.clear();
        headers.clear();
        int y = 0, col = 0;
        QString group;
        for (int k = 0; k < int(shown.size()); ++k) {
            if (shown[k]->group != group) {
                if (col) { y += cell; col = 0; }
                group = shown[k]->group;
                headers.push_back({y, group});
                y += headerH;
            }
            cellList.push_back({QRect(col * cell, y, cell - 4, cell - 4), k});
            if (++col == cols) { col = 0; y += cell; }
        }
        if (col) y += cell;
        setFixedSize(cols * cell, std::max(y, cell));
    }

    // Auswahl mit Pfeilen: links/rechts in der Liste, hoch/runter nach Position
    void move(int dx, int dy) {
        if (shown.empty()) return;
        if (dx) { sel = std::clamp(sel + dx, 0, int(shown.size()) - 1); }
        if (dy) {
            QRect cur = cellList[sel].r;
            int best = -1, bestDist = 1 << 30;
            for (auto &s : cellList) {
                int ddy = s.r.top() - cur.top();
                if ((dy > 0 && ddy <= 0) || (dy < 0 && ddy >= 0)) continue;
                int dist = std::abs(ddy) * 4 + std::abs(s.r.left() - cur.left());
                if (dist < bestDist) { bestDist = dist; best = s.idx; }
            }
            if (best >= 0) sel = best;
        }
        changed();
    }

    void changed() {
        update();
        if (onSelect) onSelect();
    }

    QRect selRect() const { return shown.empty() ? QRect() : cellList[sel].r; }

    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QFont hf = font();
        hf.setPointSizeF(font().pointSizeF() * 0.85);
        for (auto &[y, t] : headers) {
            p.setFont(hf);
            p.setPen(thm->link());
            p.drawText(QRect(2, y, width(), headerH), Qt::AlignVCenter, t);
        }
        QFont cf = font();
        cf.setPointSizeF(font().pointSizeF() * 1.25);
        for (auto &s : cellList) {
            bool on = s.idx == sel;
            p.setPen(on ? QPen(Qt::NoPen) : QPen(thm->line(), 1));
            p.setBrush(on ? thm->accent : thm->raised());
            p.drawRoundedRect(QRectF(s.r).adjusted(0.5, 0.5, -0.5, -0.5), 8, 8);
            // lange Namen (cos⁻¹) kleiner, damit Rand bleibt
            QFont f = cf;
            double tw = QFontMetricsF(cf).horizontalAdvance(shown[s.idx]->show), room = s.r.width() - 10;
            if (tw > room) f.setPointSizeF(cf.pointSizeF() * room / tw);
            p.setFont(f);
            p.setPen(on ? thm->on(thm->accent) : thm->fg);
            p.drawText(s.r, Qt::AlignCenter, shown[s.idx]->show);
        }
        if (shown.empty()) {
            p.setPen(thm->hint);
            p.drawText(rect(), Qt::AlignCenter, "Nichts gefunden");
        }
    }

    void mouseMoveEvent(QMouseEvent *e) override {
        for (auto &s : cellList)
            if (s.r.contains(e->position().toPoint()) && sel != s.idx) {
                sel = s.idx;
                changed();
            }
    }

    void mousePressEvent(QMouseEvent *e) override {
        for (auto &s : cellList)
            if (s.r.contains(e->position().toPoint()) && onPick) onPick(shown[s.idx]);
    }
};

// ---------- Dialog ----------

CharMenu::CharMenu(QWidget *parent, const Theme &t) : QDialog(parent) {
    setWindowTitle("Sonderzeichen");
    setStyleSheet(t.dialogSheet() + "QLabel#info{color:" + t.hint.name() + ";}");
    auto *lay = new QVBoxLayout(this);
    search = new QLineEdit(this);
    search->setPlaceholderText("Suchen: wurzel, pi, ungleich, bruch …");
    lay->addWidget(search);

    auto *scroll = new QScrollArea(this);
    grid = new CharGrid(scroll, t);
    scroll->setWidget(grid);
    scroll->setWidgetResizable(false);
    scroll->setMinimumSize(CharGrid::cols * CharGrid::cell + 18, 400);
    scroll->setFocusPolicy(Qt::NoFocus);
    scroll->viewport()->setAutoFillBackground(false);
    grid->setAutoFillBackground(false);
    lay->addWidget(scroll);

    info = new QLabel(this);
    info->setObjectName("info");
    lay->addWidget(info);
    lay->addWidget(new ui::KeyHints({{"abc", "suchen"}, {"← ↑ ↓ →", "wählen"}, {"Tab", "einfügen"}, {"Esc", "schließen"}}, t, this));
    grid->onSelect = [this] {
        info->setText(grid->shown.empty() ? QString() : grid->shown[grid->sel]->show + "   " + grid->shown[grid->sel]->names);
    };

    grid->onPick = [this](const CharEntry *e) { pick(e); };
    grid->setFilter({});
    connect(search, &QLineEdit::textChanged, this, [this, scroll](const QString &q) {
        grid->setFilter(q);
        scroll->ensureVisible(0, 0);
    });
    search->installEventFilter(this);
    search->setFocus();

    // Auswahl im Sichtbereich halten
    auto keep = [this, scroll] {
        QRect r = grid->selRect();
        scroll->ensureVisible(r.center().x(), r.center().y(), 10, r.height());
    };
    connect(search, &QLineEdit::textEdited, this, keep);
    keepVisible = keep;
}

bool CharMenu::eventFilter(QObject *o, QEvent *e) {
    if (o == search && e->type() == QEvent::KeyPress) {
        auto *k = static_cast<QKeyEvent *>(e);
        bool ctrl = k->modifiers() & Qt::ControlModifier;
        switch (k->key()) {
        case Qt::Key_Left: grid->move(-1, 0); break;
        case Qt::Key_Right: grid->move(1, 0); break;
        case Qt::Key_Backtab: grid->move(-1, 0); break;
        case Qt::Key_Up: grid->move(0, -1); break;
        case Qt::Key_Down: grid->move(0, 1); break;
        case Qt::Key_N: if (!ctrl) return false; grid->move(1, 0); break;
        case Qt::Key_P: if (!ctrl) return false; grid->move(-1, 0); break;
        case Qt::Key_J: if (!ctrl) return false; grid->move(0, 1); break;
        case Qt::Key_K: if (!ctrl) return false; grid->move(0, -1); break;
        case Qt::Key_Return: case Qt::Key_Enter: case Qt::Key_Tab:
            if (!grid->shown.empty()) pick(grid->shown[grid->sel]);
            return true;
        default: return false;
        }
        if (keepVisible) keepVisible();
        return true;
    }
    return QDialog::eventFilter(o, e);
}

void CharMenu::pick(const CharEntry *e) {
    result = e;
    QDialog::accept();
}
