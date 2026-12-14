#include "mathlayout.h"

#include <QFontMetricsF>
#include <QPainterPath>
#include <vector>

namespace layout {

namespace {

const QChar SQRT(0x221A), CBRT(0x221B), QDRT(0x221C);

// ---------- Zwischenbaum ----------

struct LNode;
using LP = std::shared_ptr<LNode>;
struct LNode {
    enum Kind { Text, Space, Op, Group, Frac, Root, Sup } kind = Text;
    enum Tok { None, Num, Word, Symbol } tok = None;
    QString text;                 // Text/Space/Op; Group: Klammerzeichen
    QChar close;                  // Group: schließende Klammer (oder 0 wenn offen)
    std::vector<LP> kids;         // Group-Inhalt
    LP a, b;                      // Frac: Zähler/Nenner; Root: Index/Radikand; Sup: Basis/Exponent
};

LP node(LNode::Kind k, const QString &t = {}) {
    auto n = std::make_shared<LNode>();
    n->kind = k;
    n->text = t;
    return n;
}

LP group(std::vector<LP> kids) {
    LP g = node(LNode::Group);
    g->kids = std::move(kids);
    return g;
}

bool isRootChar(QChar c) { return c == SQRT || c == CBRT || c == QDRT; }

struct Builder {
    QString s;
    int i = 0;

    LP atomToken() {
        QChar c = s[i];
        if (c.isDigit()) {
            int j = i;
            while (j < s.size() && (s[j].isDigit() ||
                   ((s[j] == '.' || s[j] == ',') && j + 1 < s.size() && s[j + 1].isDigit() && j > i)))
                ++j;
            LP n = node(LNode::Text, s.mid(i, j - i));
            n->tok = LNode::Num;
            i = j;
            return n;
        }
        if (c.isLetter()) {
            int j = i;
            while (j < s.size() && s[j].isLetter()) ++j;
            LP n = node(LNode::Text, s.mid(i, j - i));
            n->tok = LNode::Word;
            i = j;
            return n;
        }
        return nullptr;
    }

    // ein Element lesen (ohne Nachbearbeitung)
    LP item() {
        QChar c = s[i];
        if (c == '(' || c == '[') {
            QChar close = c == '(' ? ')' : ']';
            ++i;
            LP g = group(seq(close));
            g->text = c;
            if (i > 0 && s[i - 1] == close) g->close = close;
            return g;
        }
        if (isRootChar(c)) {
            ++i;
            LP r = node(LNode::Root);
            if (c == CBRT) r->a = node(LNode::Text, "3");
            if (c == QDRT) r->a = node(LNode::Text, "4");
            if (c == SQRT && i < s.size() && s[i] == '[') {
                ++i;
                r->a = group(seq(']'));
            }
            if (i < s.size() && !s[i].isSpace()) {
                LP rad = nullptr;
                if (s[i] == '(') {
                    ++i;
                    rad = group(seq(')'));
                } else if (isRootChar(s[i])) {
                    rad = item();
                } else {
                    rad = atomToken();
                }
                r->b = rad;
            }
            if (!r->b) r->b = node(LNode::Text, "");
            return r;
        }
        if (LP a = atomToken()) return a;
        if (c.isSpace()) {
            int j = i;
            while (j < s.size() && s[j].isSpace()) ++j;
            LP n = node(LNode::Space, s.mid(i, j - i));
            i = j;
            return n;
        }
        // Bindestrich zwischen Wörtern (Mathe-Notizen) bleibt Bindestrich
        if (c == '-') {
            auto run = [&](int from, int dir) {
                int n = 0;
                for (int j = from; j >= 0 && j < s.size() && s[j].isLetter(); j += dir) ++n;
                return n;
            };
            if (run(i - 1, -1) >= 3 && run(i + 1, 1) >= 3) {
                ++i;
                return node(LNode::Text, "-");
            }
        }
        ++i;
        if (c == '^' || c == '/') return node(LNode::Op, c);
        if (QString("+-=*·×:<>≤≥≈≠±|−").contains(c)) return node(LNode::Op, c);
        LP n = node(LNode::Text, c);
        if (c.isLetter() || c.isSymbol()) n->tok = LNode::Symbol;
        return n;
    }

    std::vector<LP> seq(QChar close) {
        std::vector<LP> out;
        while (i < s.size()) {
            if (!close.isNull() && s[i] == close) { ++i; break; }
            out.push_back(item());
        }
        post(out);
        return out;
    }

    static bool isAtom(const LP &n) {
        if (!n) return false;
        switch (n->kind) {
        case LNode::Group: case LNode::Frac: case LNode::Root: case LNode::Sup: return true;
        case LNode::Text: return n->tok != LNode::None;
        default: return false;
        }
    }

    static bool fracOperand(const LP &n) {
        if (!isAtom(n)) return false;
        if (n->kind == LNode::Text && n->tok == LNode::Word && n->text.size() > 2) return false;
        return true;
    }

    // Klammern um Zähler/Nenner/Exponent/Radikand weglassen
    static LP strip(const LP &n) {
        if (n->kind == LNode::Group && n->text == "(" && !n->close.isNull()) {
            LP g = group(n->kids);
            g->text.clear(); // unsichtbare Klammern
            return g;
        }
        return n;
    }

    static void post(std::vector<LP> &v) {
        // Radikand ohne Klammern
        for (auto &n : v)
            if (n->kind == LNode::Root && n->b) n->b = strip(n->b);

        // Hochzahlen: x^2, (a+b)^(n-1), x^-1
        for (size_t k = 1; k + 1 < v.size(); ++k) {
            if (v[k]->kind != LNode::Op || v[k]->text != "^" || !isAtom(v[k - 1])) continue;
            LP exp;
            size_t used = 1;
            if (isAtom(v[k + 1])) {
                exp = strip(v[k + 1]);
            } else if (v[k + 1]->kind == LNode::Op && (v[k + 1]->text == "-" || v[k + 1]->text == "−") &&
                       k + 2 < v.size() && isAtom(v[k + 2])) {
                exp = group({node(LNode::Text, QString(QChar(0x2212))), strip(v[k + 2])});
                used = 2;
            } else {
                continue;
            }
            LP sup = node(LNode::Sup);
            sup->a = v[k - 1];
            sup->b = exp;
            v[k - 1] = sup;
            v.erase(v.begin() + k, v.begin() + k + 1 + used);
            --k;
        }

        // Brüche: a/b, (a+b)/(c-d), 3/4 — Leerzeichen um / werden geschluckt
        for (size_t k = 0; k < v.size(); ++k) {
            if (v[k]->kind != LNode::Op || v[k]->text != "/") continue;
            long l = long(k) - 1;
            while (l >= 0 && v[l]->kind == LNode::Space) --l;
            size_t r = k + 1;
            while (r < v.size() && v[r]->kind == LNode::Space) ++r;
            if (l < 0 || r >= v.size() || !fracOperand(v[l]) || !fracOperand(v[r])) continue;
            LP f = node(LNode::Frac);
            f->a = strip(v[l]);
            f->b = strip(v[r]);
            v[l] = f;
            v.erase(v.begin() + l + 1, v.begin() + r + 1);
            k = size_t(l);
        }
    }
};

// ---------- Boxen ----------

struct TextBox : Box {
    QString t;
    QFont f;
    void draw(QPainter &p, double x, double base) const override {
        p.setFont(f);
        p.drawText(QPointF(x, base), t);
    }
};

struct PadBox : Box {
    BoxP inner;
    double left = 0;
    void draw(QPainter &p, double x, double base) const override { inner->draw(p, x + left, base); }
};

struct RowBox : Box {
    std::vector<BoxP> kids;
    void add(const BoxP &b) {
        kids.push_back(b);
        w += b->w;
        asc = std::max(asc, b->asc);
        desc = std::max(desc, b->desc);
    }
    void draw(QPainter &p, double x, double base) const override {
        for (auto &k : kids) { k->draw(p, x, base); x += k->w; }
    }
};

// Klammer, die mit dem Inhalt mitwächst
struct ParenBox : Box {
    QString t;
    QFont f;
    double natAsc = 0, natDesc = 0;
    void draw(QPainter &p, double x, double base) const override {
        p.save();
        p.setFont(f);
        double natH = natAsc + natDesc, h = asc + desc;
        double sy = std::max(1.0, h / natH);
        // so skalieren, dass die Klammer von base-asc bis base+desc reicht
        p.translate(x, base - asc);
        p.scale(1.0, sy);
        p.drawText(QPointF(0, natAsc), t);
        p.restore();
    }
};

struct FracBox : Box {
    BoxP num, den;
    double axis = 0, gap = 0, pad = 0, line = 1;
    void draw(QPainter &p, double x, double base) const override {
        double y = base - axis;
        p.save();
        QPen pen = p.pen();
        pen.setWidthF(line);
        p.setPen(pen);
        p.drawLine(QPointF(x + pad * 0.5, y), QPointF(x + w - pad * 0.5, y));
        p.restore();
        num->draw(p, x + (w - num->w) / 2, y - gap - num->desc);
        den->draw(p, x + (w - den->w) / 2, y + gap + den->asc + line);
    }
};

struct SupBox : Box {
    BoxP base, exp;
    double raise = 0;
    void draw(QPainter &p, double x, double b) const override {
        base->draw(p, x, b);
        exp->draw(p, x + base->w, b - raise);
    }
};

struct RootBox : Box {
    BoxP index, rad;
    double em = 10, gap = 0, line = 1, idxOff = 0;
    void draw(QPainter &p, double x, double base) const override {
        double top = base - rad->asc - gap;
        double bottom = base + rad->desc;
        double x0 = x + idxOff;
        double yA = bottom - (bottom - top) * 0.42;
        QPainterPath path;
        path.moveTo(x0, yA + em * 0.04);
        path.lineTo(x0 + em * 0.12, yA - em * 0.04);
        path.lineTo(x0 + em * 0.30, bottom);
        path.lineTo(x0 + em * 0.55, top);
        path.lineTo(x + w - em * 0.05, top);
        p.save();
        QPen pen = p.pen();
        pen.setWidthF(line);
        pen.setJoinStyle(Qt::RoundJoin);
        pen.setCapStyle(Qt::RoundCap);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        p.drawPath(path);
        p.restore();
        if (index) index->draw(p, x0 + em * 0.26 - index->w, yA - em * 0.10);
        rad->draw(p, x0 + em * 0.55 + em * 0.08, base);
    }
};

struct Layouter {
    QFont base;

    QFont sized(double scale) const {
        QFont f = base;
        f.setPointSizeF(std::max(5.0, base.pointSizeF() * scale));
        return f;
    }

    BoxP text(const QString &t, double scale, double padL = 0, double padR = 0) const {
        auto b = std::make_shared<TextBox>();
        b->f = sized(scale);
        QFontMetricsF fm(b->f);
        b->t = t;
        b->w = fm.horizontalAdvance(t);
        b->asc = fm.ascent();
        b->desc = fm.descent();
        if (padL <= 0 && padR <= 0) return b;
        auto pb = std::make_shared<PadBox>();
        pb->inner = b;
        pb->left = padL;
        pb->w = padL + b->w + padR;
        pb->asc = b->asc;
        pb->desc = b->desc;
        return pb;
    }

    BoxP row(const std::vector<LP> &kids, double scale) const {
        auto r = std::make_shared<RowBox>();
        QFontMetricsF fm(sized(scale));
        r->asc = fm.ascent();
        r->desc = fm.descent();
        for (auto &k : kids) r->add(build(k, scale));
        return r;
    }

    BoxP paren(const QString &t, double scale, double asc, double desc) const {
        auto b = std::make_shared<ParenBox>();
        b->f = sized(scale);
        QFontMetricsF fm(b->f);
        b->t = t;
        b->w = fm.horizontalAdvance(t);
        b->natAsc = fm.ascent();
        b->natDesc = fm.descent();
        b->asc = std::max(asc, b->natAsc);
        b->desc = std::max(desc, b->natDesc);
        return b;
    }

    BoxP build(const LP &n, double scale) const {
        QFontMetricsF fm(sized(scale));
        double em = fm.height();
        switch (n->kind) {
        case LNode::Text:
        case LNode::Space:
            return text(n->text, scale);
        case LNode::Op: {
            QString t = n->text;
            if (t == "-") t = QChar(0x2212);
            if (t == "*") t = QChar(0x00B7);
            double pad = (t == "^" || t == "/") ? 0 : em * 0.12;
            return text(t, scale, pad, pad);
        }
        case LNode::Group: {
            BoxP inner = row(n->kids, scale);
            if (n->text.isEmpty()) return inner;
            auto r = std::make_shared<RowBox>();
            r->add(paren(n->text, scale, inner->asc, inner->desc));
            r->add(inner);
            if (!n->close.isNull()) r->add(paren(n->close, scale, inner->asc, inner->desc));
            return r;
        }
        case LNode::Frac: {
            double s2 = scale * (scale >= 0.99 ? 0.92 : 0.85);
            auto f = std::make_shared<FracBox>();
            f->num = build(n->a, s2);
            f->den = build(n->b, s2);
            f->axis = fm.strikeOutPos();
            f->gap = em * 0.10;
            f->pad = em * 0.30;
            f->line = std::max(1.0, em * 0.055);
            f->w = std::max(f->num->w, f->den->w) + f->pad;
            f->asc = f->axis + f->gap + f->num->asc + f->num->desc;
            f->desc = f->gap + f->line + f->den->asc + f->den->desc - f->axis;
            return f;
        }
        case LNode::Sup: {
            auto s = std::make_shared<SupBox>();
            s->base = build(n->a, scale);
            s->exp = build(n->b, scale * 0.68);
            s->raise = std::max(fm.ascent() * 0.42, s->base->asc - s->exp->asc * 0.6);
            s->w = s->base->w + s->exp->w + em * 0.04;
            s->asc = std::max(s->base->asc, s->raise + s->exp->asc);
            s->desc = std::max(s->base->desc, s->exp->desc - s->raise);
            return s;
        }
        case LNode::Root: {
            auto r = std::make_shared<RootBox>();
            r->rad = build(n->b, scale);
            if (r->rad->w < em * 0.3) r->rad->w = em * 0.3;
            if (n->a) r->index = build(n->a, scale * 0.55);
            r->em = em;
            r->gap = em * 0.10;
            r->line = std::max(1.0, em * 0.055);
            r->idxOff = r->index ? std::max(0.0, r->index->w - em * 0.24) : 0;
            r->w = r->idxOff + em * 0.55 + em * 0.08 + r->rad->w + em * 0.10;
            r->asc = r->rad->asc + r->gap + r->line;
            if (r->index) {
                double bottom = r->rad->desc, top = -(r->rad->asc + r->gap);
                double yA = bottom - (bottom - top) * 0.42;
                r->asc = std::max(r->asc, -(yA - em * 0.10) + r->index->asc);
            }
            r->desc = r->rad->desc + r->line;
            return r;
        }
        }
        return text(n->text, scale);
    }
};

} // namespace

bool isMathy(const QString &line) {
    for (QChar c : line)
        if (c == '^' || c == '/' || isRootChar(c) || c == '*' || c == '-' || c == '=') return true;
    return false;
}

BoxP layoutLine(const QString &line, const QFont &font) {
    Layouter L;
    L.base = font;
    if (!isMathy(line)) return L.text(line, 1.0);
    Builder b;
    b.s = line;
    std::vector<LP> items = b.seq(QChar());
    return L.row(items, 1.0);
}

} // namespace layout
