#include "mathlayout.h"

#include <QFontMetricsF>
#include <QPainterPath>

namespace layout {

namespace {

const QChar SQRT(0x221A), CBRT(0x221B), QDRT(0x221C);

// ---------- Zwischenbaum ----------

struct LNode;
using LP = std::shared_ptr<LNode>;
struct LNode {
    enum Kind { Text, Space, Op, Group, Frac, Root, Sup, Placeholder } kind = Text;
    enum Tok { None, Num, Word, Symbol } tok = None;
    QString text;                 // Text/Space/Op; Group: öffnende Klammer
    QChar close;                  // Group: schließende Klammer, falls vorhanden
    bool hidden = false;          // Group: Klammern nicht zeichnen
    std::vector<LP> kids;         // Group-Inhalt
    LP a, b;                      // Frac: Zähler/Nenner; Root: Index/Radikand; Sup: Basis/Exponent
    int s0 = -1, s1 = -1;         // Bereich im Text [s0, s1)
};

LP node(LNode::Kind k, int s0, int s1, const QString &t = {}) {
    auto n = std::make_shared<LNode>();
    n->kind = k;
    n->text = t;
    n->s0 = s0;
    n->s1 = s1;
    return n;
}

bool isRootChar(QChar c) { return c == SQRT || c == CBRT || c == QDRT; }

struct Builder {
    QString s;
    Options opt;
    int i = 0;

    LP atomToken() {
        QChar c = s[i];
        int st = i;
        if (c.isDigit()) {
            int j = i;
            while (j < s.size() && (s[j].isDigit() ||
                   ((s[j] == '.' || s[j] == ',') && j + 1 < s.size() && s[j + 1].isDigit() && j > i)))
                ++j;
            i = j;
            LP n = node(LNode::Text, st, i, s.mid(st, i - st));
            n->tok = LNode::Num;
            return n;
        }
        if (c.isLetter()) {
            int j = i;
            while (j < s.size() && s[j].isLetter()) ++j;
            i = j;
            LP n = node(LNode::Text, st, i, s.mid(st, i - st));
            n->tok = LNode::Word;
            return n;
        }
        return nullptr;
    }

    // Gruppe ab s[i] == open lesen
    LP readGroup(QChar open, QChar close) {
        int st = i;
        ++i;
        bool closed = false;
        auto kids = seq(close, &closed);
        LP g = node(LNode::Group, st, i);
        g->kids = std::move(kids);
        g->text = open;
        if (closed) g->close = close;
        return g;
    }

    LP item() {
        QChar c = s[i];
        int st = i;
        if (c == '(') return readGroup('(', ')');
        if (c == '[') return readGroup('[', ']');
        if (isRootChar(c)) {
            ++i;
            LP r = node(LNode::Root, st, i);
            if (c == CBRT) r->a = node(LNode::Text, -1, -1, "3");
            if (c == QDRT) r->a = node(LNode::Text, -1, -1, "4");
            if (c == SQRT && i < s.size() && s[i] == '[') {
                r->a = readGroup('[', ']');
                r->a->hidden = true;
            }
            if (i < s.size() && !s[i].isSpace()) {
                if (s[i] == '(') r->b = readGroup('(', ')');
                else if (isRootChar(s[i])) r->b = item();
                else r->b = atomToken();
            }
            if (!r->b) r->b = node(LNode::Placeholder, i, i);
            r->s1 = i;
            return r;
        }
        if (LP a = atomToken()) return a;
        if (c.isSpace()) {
            while (i < s.size() && s[i].isSpace()) ++i;
            return node(LNode::Space, st, i, s.mid(st, i - st));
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
                return node(LNode::Text, st, i, "-");
            }
        }
        ++i;
        if (QString("^/+-=*·×:<>≤≥≈≠±|−").contains(c)) return node(LNode::Op, st, i, c);
        LP n = node(LNode::Text, st, i, c);
        if (c.isLetter() || c.isSymbol()) n->tok = LNode::Symbol;
        return n;
    }

    std::vector<LP> seq(QChar close, bool *closed = nullptr) {
        std::vector<LP> out;
        while (i < s.size()) {
            if (!close.isNull() && s[i] == close) {
                ++i;
                if (closed) *closed = true;
                break;
            }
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

    static bool isParenGroup(const LP &n) {
        return n->kind == LNode::Group && n->text == "(" && !n->close.isNull();
    }

    // Seite eines (a)/(b)-Bruchs: die Klammer muss direkt am / stehen, auch wenn
    // daraus schon eine Hochzahl, Wurzel oder ein Bruch geworden ist:
    // (a)^2/(b), (a)/(b)^2, √(2)/(3), (1)/(2)/(3)
    bool parenSide(const LP &n, bool left) const {
        if (isParenGroup(n)) return true;
        if (n->kind != LNode::Frac && n->kind != LNode::Sup && n->kind != LNode::Root) return false;
        if (n->s0 < 0 || n->s1 <= n->s0 || n->s1 > s.size()) return false;
        if (left && n->kind == LNode::Sup && isParenGroup(n->a)) return true; // (a)^2/(b)
        if (left || n->kind == LNode::Root) return s[n->s1 - 1] == ')';
        return s[n->s0] == '(';
    }

    bool fracOperand(const LP &n, bool left) const {
        if (!opt.allSlashFrac) return parenSide(n, left);
        if (!isAtom(n)) return false;
        if (n->kind == LNode::Text && n->tok == LNode::Word && n->text.size() > 2) return false;
        return true;
    }

    // Klammern um Zähler/Nenner/Exponent/Radikand unsichtbar machen
    static LP strip(const LP &n) {
        if (isParenGroup(n)) {
            auto g = std::make_shared<LNode>(*n);
            g->hidden = true;
            return g;
        }
        return n;
    }

    void post(std::vector<LP> &v) const {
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
                LP minus = node(LNode::Text, v[k + 1]->s0, v[k + 1]->s1, QString(QChar(0x2212)));
                exp = node(LNode::Group, v[k + 1]->s0, v[k + 2]->s1);
                exp->hidden = true;
                exp->kids = {minus, strip(v[k + 2])};
                used = 2;
            } else {
                continue;
            }
            LP sup = node(LNode::Sup, v[k - 1]->s0, v[k + used]->s1);
            sup->a = v[k - 1];
            sup->b = exp;
            v[k - 1] = sup;
            v.erase(v.begin() + k, v.begin() + k + 1 + used);
            --k;
        }

        // Brüche: (a)/(b) – mit Option auch a/b. Leerzeichen um / werden geschluckt.
        for (size_t k = 0; k < v.size(); ++k) {
            if (v[k]->kind != LNode::Op || v[k]->text != "/") continue;
            long l = long(k) - 1;
            while (l >= 0 && v[l]->kind == LNode::Space) --l;
            size_t r = k + 1;
            while (r < v.size() && v[r]->kind == LNode::Space) ++r;
            if (l < 0 || r >= v.size() || !fracOperand(v[l], true) || !fracOperand(v[r], false)) continue;
            LP f = node(LNode::Frac, v[l]->s0, v[r]->s1);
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
    int src = -1;
    void draw(QPainter &p, double x, double base) const override {
        p.setFont(f);
        p.drawText(QPointF(x, base), t);
    }
    void stops(double x, double base, std::vector<Stop> &out) const override {
        if (src < 0) return;
        QFontMetricsF fm(f);
        for (int k = 0; k <= t.size(); ++k)
            out.push_back({src + k, x + fm.horizontalAdvance(t.left(k)), base - fm.ascent(), base + fm.descent(),
                           k < t.size() ? fm.horizontalAdvance(t[k]) : 0.0, 2});
    }
};

struct PadBox : Box {
    BoxP inner;
    double left = 0;
    void draw(QPainter &p, double x, double base) const override { inner->draw(p, x + left, base); }
    void stops(double x, double base, std::vector<Stop> &out) const override { inner->stops(x + left, base, out); }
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
    void stops(double x, double base, std::vector<Stop> &out) const override {
        for (auto &k : kids) { k->stops(x, base, out); x += k->w; }
    }
};

// Leerer Platz in Bruch/Wurzel: gestricheltes Kästchen
struct PlaceholderBox : Box {
    int pos = -1;
    void draw(QPainter &p, double x, double base) const override {
        p.save();
        QPen pen = p.pen();
        QColor c = pen.color();
        c.setAlphaF(0.45);
        pen.setColor(c);
        pen.setStyle(Qt::DashLine);
        pen.setWidthF(1);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        p.drawRect(QRectF(x + w * 0.12, base - asc * 0.85, w * 0.76, (asc * 0.85 + desc * 0.6)));
        p.restore();
    }
    void stops(double x, double base, std::vector<Stop> &out) const override {
        if (pos >= 0) out.push_back({pos, x + w * 0.22, base - asc, base + desc, 0, 3});
    }
};

// Klammer, die mit dem Inhalt mitwächst
struct ParenBox : Box {
    QString t;
    QFont f;
    int src = -1;
    double natAsc = 0, natDesc = 0;
    void draw(QPainter &p, double x, double base) const override {
        p.save();
        p.setFont(f);
        double sy = std::max(1.0, (asc + desc) / (natAsc + natDesc));
        p.translate(x, base - asc);
        p.scale(1.0, sy);
        p.drawText(QPointF(0, natAsc), t);
        p.restore();
    }
    void stops(double x, double base, std::vector<Stop> &out) const override {
        if (src < 0) return;
        out.push_back({src, x, base - asc, base + desc, w, 2});
        out.push_back({src + 1, x + w, base - asc, base + desc, 0, 2});
    }
};

// Rand einer Struktur als Cursor-Stelle
void edgeStops(const Box &b, int s0, int s1, double x, double base, std::vector<Stop> &out) {
    if (s0 >= 0) out.push_back({s0, x, base - b.asc, base + b.desc, 0, 1});
    if (s1 >= 0) out.push_back({s1, x + b.w, base - b.asc, base + b.desc, 0, 1});
}

struct FracBox : Box {
    BoxP num, den;
    double axis = 0, gap = 0, pad = 0, line = 1;
    int s0 = -1, s1 = -1;
    double numX() const { return (w - num->w) / 2; }
    double denX() const { return (w - den->w) / 2; }
    void draw(QPainter &p, double x, double base) const override {
        double y = base - axis;
        p.save();
        QPen pen = p.pen();
        pen.setWidthF(line);
        p.setPen(pen);
        p.drawLine(QPointF(x + pad * 0.5, y), QPointF(x + w - pad * 0.5, y));
        p.restore();
        num->draw(p, x + numX(), y - gap - num->desc);
        den->draw(p, x + denX(), y + gap + den->asc + line);
    }
    void stops(double x, double base, std::vector<Stop> &out) const override {
        double y = base - axis;
        edgeStops(*this, s0, s1, x, base, out);
        num->stops(x + numX(), y - gap - num->desc, out);
        den->stops(x + denX(), y + gap + den->asc + line, out);
    }
};

struct SupBox : Box {
    BoxP base, exp;
    double raise = 0;
    int s0 = -1, s1 = -1;
    void draw(QPainter &p, double x, double b) const override {
        base->draw(p, x, b);
        exp->draw(p, x + base->w, b - raise);
    }
    void stops(double x, double b, std::vector<Stop> &out) const override {
        edgeStops(*this, -1, s1, x, b, out);
        base->stops(x, b, out);
        exp->stops(x + base->w, b - raise, out);
    }
};

struct RootBox : Box {
    BoxP index, rad;
    double em = 10, gap = 0, line = 1, idxOff = 0;
    int s0 = -1, s1 = -1;
    double yA(double base) const {
        double top = base - rad->asc - gap, bottom = base + rad->desc;
        return bottom - (bottom - top) * 0.42;
    }
    double radX(double x) const { return x + idxOff + em * 0.63; }
    void draw(QPainter &p, double x, double base) const override {
        double top = base - rad->asc - gap;
        double bottom = base + rad->desc;
        double x0 = x + idxOff;
        double ya = yA(base);
        QPainterPath path;
        path.moveTo(x0, ya + em * 0.04);
        path.lineTo(x0 + em * 0.12, ya - em * 0.04);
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
        if (index) index->draw(p, x0 + em * 0.26 - index->w, ya - em * 0.10);
        rad->draw(p, radX(x), base);
    }
    void stops(double x, double base, std::vector<Stop> &out) const override {
        edgeStops(*this, s0, s1, x, base, out);
        if (index) index->stops(x + idxOff + em * 0.26 - index->w, yA(base) - em * 0.10, out);
        rad->stops(radX(x), base, out);
    }
};

// Ergebnis doppelt unterstrichen
struct UnderlineBox : Box {
    BoxP inner;
    double gap = 2, line = 1, fontDesc = 0;
    double top() const { return inner->desc - fontDesc * 0.45 + gap; } // erste Linie unter der Grundlinie
    void draw(QPainter &p, double x, double base) const override {
        inner->draw(p, x, base);
        p.save();
        QPen pen = p.pen();
        pen.setWidthF(line);
        p.setPen(pen);
        double y1 = base + top(), y2 = y1 + gap + line;
        p.drawLine(QPointF(x, y1), QPointF(x + w, y1));
        p.drawLine(QPointF(x, y2), QPointF(x + w, y2));
        p.restore();
    }
    void stops(double x, double base, std::vector<Stop> &out) const override { inner->stops(x, base, out); }
};

// unsichtbare Zeichen (das ".." hinter dem Ergebnis): nur Cursor-Stellen
struct HiddenBox : Box {
    int src = -1, len = 0;
    void stops(double x, double base, std::vector<Stop> &out) const override {
        for (int k = 0; k <= len; ++k) out.push_back({src + k, x, base - asc, base + desc, 0, 1});
    }
    void draw(QPainter &, double, double) const override {}
};

struct Layouter {
    QFont base;

    QFont sized(double scale) const {
        QFont f = base;
        f.setPointSizeF(std::max(5.0, base.pointSizeF() * scale));
        return f;
    }

    std::shared_ptr<TextBox> textBox(const QString &t, double scale, int src) const {
        auto b = std::make_shared<TextBox>();
        b->f = sized(scale);
        QFontMetricsF fm(b->f);
        b->t = t;
        b->src = src;
        b->w = fm.horizontalAdvance(t);
        b->asc = fm.ascent();
        b->desc = fm.descent();
        return b;
    }

    BoxP padded(const BoxP &b, double padL, double padR) const {
        auto pb = std::make_shared<PadBox>();
        pb->inner = b;
        pb->left = padL;
        pb->w = padL + b->w + padR;
        pb->asc = b->asc;
        pb->desc = b->desc;
        return pb;
    }

    std::shared_ptr<RowBox> row(const std::vector<LP> &kids, double scale) const {
        auto r = std::make_shared<RowBox>();
        QFontMetricsF fm(sized(scale));
        r->asc = fm.ascent();
        r->desc = fm.descent();
        for (auto &k : kids) r->add(build(k, scale));
        return r;
    }

    BoxP paren(const QString &t, double scale, double asc, double desc, int src) const {
        auto b = std::make_shared<ParenBox>();
        b->f = sized(scale);
        QFontMetricsF fm(b->f);
        b->t = t;
        b->src = src;
        b->w = fm.horizontalAdvance(t);
        b->natAsc = fm.ascent();
        b->natDesc = fm.descent();
        b->asc = std::max(asc, b->natAsc);
        b->desc = std::max(desc, b->natDesc);
        return b;
    }

    BoxP placeholder(int pos, double scale) const {
        auto b = std::make_shared<PlaceholderBox>();
        QFontMetricsF fm(sized(scale));
        b->pos = pos;
        b->w = fm.horizontalAdvance('0') * 1.1;
        b->asc = fm.ascent() * 0.8;
        b->desc = fm.descent();
        return b;
    }

    BoxP build(const LP &n, double scale) const {
        QFontMetricsF fm(sized(scale));
        double em = fm.height();
        switch (n->kind) {
        case LNode::Text:
        case LNode::Space:
            return textBox(n->text, scale, n->s0);
        case LNode::Placeholder:
            return placeholder(n->s0, scale);
        case LNode::Op: {
            QString t = n->text;
            if (t == "-") t = QChar(0x2212);
            if (t == "*") t = QChar(0x00B7);
            double pad = (t == "^" || t == "/") ? 0 : em * 0.12;
            auto tb = textBox(t, scale, n->s0);
            return pad > 0 ? padded(tb, pad, pad) : BoxP(tb);
        }
        case LNode::Group: {
            if (n->hidden) {
                if (n->kids.empty()) return placeholder(n->text.isEmpty() ? n->s0 : n->s0 + 1, scale);
                return row(n->kids, scale);
            }
            auto inner = row(n->kids, scale);
            auto r = std::make_shared<RowBox>();
            r->add(paren(n->text, scale, inner->asc, inner->desc, n->s0));
            r->add(inner);
            if (!n->close.isNull()) r->add(paren(n->close, scale, inner->asc, inner->desc, n->s1 - 1));
            return r;
        }
        case LNode::Frac: {
            double s2 = scale * (scale >= 0.99 ? 0.92 : 0.85);
            auto f = std::make_shared<FracBox>();
            f->num = build(n->a, s2);
            f->den = build(n->b, s2);
            f->s0 = n->s0;
            f->s1 = n->s1;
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
            s->s0 = n->s0;
            s->s1 = n->s1;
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
            r->s0 = n->s0;
            r->s1 = n->s1;
            r->em = em;
            r->gap = em * 0.10;
            r->line = std::max(1.0, em * 0.055);
            r->idxOff = r->index ? std::max(0.0, r->index->w - em * 0.24) : 0;
            r->w = r->idxOff + em * 0.63 + r->rad->w + em * 0.10;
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
        return textBox(n->text, scale, n->s0);
    }
};

std::vector<LP> buildTree(const QString &line, const Options &opt) {
    Builder b;
    b.s = line;
    b.opt = opt;
    return b.seq(QChar());
}

// Inhaltsbereich eines Zählers/Nenners ohne unsichtbare Klammern, Ende inklusive
std::pair<int, int> content(const LP &n) {
    if (n->kind == LNode::Group && n->hidden && !n->text.isEmpty()) return {n->s0 + 1, n->s1 - 1};
    return {n->s0, n->s1};
}

void children(const LP &n, std::vector<LP> &out) {
    if (n->kind == LNode::Group) out.insert(out.end(), n->kids.begin(), n->kids.end());
    if (n->a) out.push_back(n->a);
    if (n->b) out.push_back(n->b);
}

std::optional<int> jumpIn(const std::vector<LP> &v, int pos, bool down) {
    for (auto &n : v) {
        if (n->s0 < 0 || pos < n->s0 || pos > n->s1) continue;
        std::vector<LP> kids;
        children(n, kids);
        if (auto r = jumpIn(kids, pos, down)) return r;
        if (n->kind == LNode::Frac) {
            auto [n0, n1] = content(n->a);
            auto [d0, d1] = content(n->b);
            if (down && pos >= n0 && pos <= n1) return d1;
            if (!down && pos >= d0 && pos <= d1) return n1;
        }
    }
    return std::nullopt;
}

// Cursor im Index einer Wurzel √[n](…) -> an den Anfang des Radikanden
std::optional<int> rootIndexExit(const LP &n, int pos) {
    if (n->kind != LNode::Root || !n->a || !n->b || n->a->s0 < 0 || n->b->s0 < 0) return std::nullopt;
    if (pos < n->a->s0 || pos > n->a->s1 || pos >= n->b->s0) return std::nullopt;
    if (pos == n->a->s0 && n->a->s0 == n->s0) return std::nullopt; // vor der Wurzel
    return content(n->b).first;
}

std::optional<int> endIn(const std::vector<LP> &v, int pos) {
    for (auto &n : v) {
        if (n->s0 < 0 || pos <= n->s0 || pos >= n->s1) continue;
        std::vector<LP> kids;
        children(n, kids);
        if (auto r = endIn(kids, pos)) return r;
        if (auto r = rootIndexExit(n, pos)) return r;
        if (n->kind == LNode::Frac || n->kind == LNode::Root || n->kind == LNode::Sup) return n->s1;
    }
    return std::nullopt;
}

std::optional<int> exitIn(const std::vector<LP> &v, int pos) {
    auto inside = [pos](const LP &part) {
        auto [a, b] = content(part);
        return part->s0 >= 0 && pos >= a && pos <= b;
    };
    for (auto &n : v) {
        if (n->s0 < 0 || pos < n->s0 || pos > n->s1) continue;
        std::vector<LP> kids;
        children(n, kids);
        if (auto r = exitIn(kids, pos); r && *r != pos) return r;
        if (n->s1 == pos) continue;
        if (auto r = rootIndexExit(n, pos)) return r;
        if (n->kind == LNode::Frac && (inside(n->a) || inside(n->b))) return n->s1;
        if (n->kind == LNode::Sup && inside(n->b)) return n->s1;
    }
    return std::nullopt;
}

} // namespace

bool hasResultMark(const QString &line) {
    if (!line.endsWith("..") || line.endsWith("...") || line.size() < 4) return false;
    QString body = line.left(line.size() - 2).trimmed();
    return body.contains('=') && !body.endsWith('=');
}

QString stripResultMark(const QString &line) {
    return hasResultMark(line) ? line.left(line.size() - 2) : line;
}

bool isMathy(const QString &line) {
    for (QChar c : line)
        if (c == '^' || c == '/' || isRootChar(c) || c == '*' || c == '-' || c == '=') return true;
    return false;
}

// Kommentar hinter # : schräg und gedämpft, Cursor-Stellen wie normaler Text
struct CommentBox : TextBox {
    void draw(QPainter &p, double x, double base) const override {
        p.save();
        QPen pen = p.pen();
        QColor c = pen.color();
        c.setAlphaF(c.alphaF() * 0.55);
        pen.setColor(c);
        p.setPen(pen);
        TextBox::draw(p, x, base);
        p.restore();
    }
};

static BoxP layoutCode(const QString &line, const QFont &font, const Options &opt);

int commentStart(const QString &line) { return line.indexOf('#'); }

QString codePart(const QString &line) {
    int c = commentStart(line);
    return c < 0 ? line : line.left(c);
}

BoxP layoutLine(const QString &line, const QFont &font, const Options &opt) {
    int c = commentStart(line);
    if (c < 0) return layoutCode(line, font, opt);
    auto row = std::make_shared<RowBox>();
    if (c > 0) row->add(layoutCode(line.left(c), font, opt));
    auto cb = std::make_shared<CommentBox>();
    cb->t = line.mid(c);
    cb->f = font;
    cb->f.setItalic(true);
    cb->src = c;
    QFontMetricsF fm(cb->f);
    cb->w = fm.horizontalAdvance(cb->t);
    cb->asc = fm.ascent();
    cb->desc = fm.descent();
    row->add(cb);
    return row;
}

static BoxP layoutCode(const QString &line, const QFont &font, const Options &opt) {
    Layouter L;
    L.base = font;
    if (hasResultMark(line)) {
        // alles nach dem letzten "=" doppelt unterstreichen, ".." verstecken
        QString body = line.left(line.size() - 2);
        std::vector<LP> kids = buildTree(body, opt);
        size_t from = 0;
        for (size_t k = 0; k < kids.size(); ++k)
            if (kids[k]->kind == LNode::Op && kids[k]->text == "=") from = k + 1;
        auto r = L.row({kids.begin(), kids.begin() + long(from)}, 1.0);
        while (from < kids.size() && kids[from]->kind == LNode::Space) r->add(L.build(kids[from++], 1.0));
        std::vector<LP> rest(kids.begin() + long(from), kids.end());
        if (!rest.empty()) {
            auto u = std::make_shared<UnderlineBox>();
            u->inner = L.row(rest, 1.0);
            QFontMetricsF fm(font);
            u->line = std::max(1.0, fm.height() * 0.05);
            u->gap = std::max(1.5, fm.height() * 0.07);
            u->fontDesc = fm.descent();
            u->w = u->inner->w;
            u->asc = u->inner->asc;
            u->desc = std::max(u->inner->desc, u->top() + u->gap + 2 * u->line + 1);
            r->add(u);
        }
        auto h = std::make_shared<HiddenBox>();
        h->src = body.size();
        h->len = 2;
        h->asc = r->asc;
        h->desc = 0;
        r->add(h);
        return r;
    }
    if (!isMathy(line)) return L.textBox(line, 1.0, 0);
    return L.row(buildTree(line, opt), 1.0);
}

std::vector<Stop> caretStops(const BoxP &b) {
    std::vector<Stop> out;
    if (b) b->stops(0, 0, out);
    return out;
}

std::optional<int> fracJump(const QString &line, int pos, bool down, const Options &opt) {
    return jumpIn(buildTree(line, opt), pos, down);
}

std::optional<int> structureEnd(const QString &line, int pos, const Options &opt) {
    return endIn(buildTree(line, opt), pos);
}

std::optional<int> spaceExit(const QString &line, int pos, const Options &opt) {
    return exitIn(buildTree(line, opt), pos);
}

} // namespace layout
