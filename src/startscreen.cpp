#include "startscreen.h"
#include "decor.h"
#include "ui.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLocale>
#include <QPainter>
#include <QPushButton>
#include <QSettings>
#include <QStyledItemDelegate>
#include <QVBoxLayout>

namespace {

enum Role { PathRole = Qt::UserRole, DetailRole, DirRole, NumRole };

QString homeShort(QString p) {
    QString h = QDir::homePath();
    if (p == h) return "~";
    if (p.startsWith(h + "/")) p = "~" + p.mid(h.size());
    return p;
}

QString when(const QDateTime &t) {
    QDate today = QDate::currentDate();
    if (t.date() == today) return "heute " + t.toString("HH:mm");
    if (t.date() == today.addDays(-1)) return "gestern " + t.toString("HH:mm");
    QLocale de(QLocale::German);
    if (t.date().year() == today.year()) return de.toString(t, "d. MMM, HH:mm");
    return de.toString(t, "d. MMM yyyy");
}

// Sieht nach Text aus? (keine Nullbytes am Anfang, nicht zu groß)
bool isTextFile(const QFileInfo &fi) {
    if (fi.size() > 4 * 1024 * 1024 || fi.isExecutable()) return false;
    static const QStringList bin = {"png", "jpg", "jpeg", "gif", "webp", "pdf", "zip", "gz", "xz", "tar", "so",
                                    "o", "a", "mp3", "mp4", "mkv", "ogg", "wav", "iso", "img", "deb", "pkg"};
    if (bin.contains(fi.suffix().toLower())) return false;
    QFile f(fi.absoluteFilePath());
    if (!f.open(QIODevice::ReadOnly)) return false;
    return !f.read(1024).contains('\0');
}

// Ordner bzw. Blatt mit Eselsohr
void drawIcon(QPainter &p, const Theme &t, const QRectF &r, bool dir) {
    p.setPen(QPen(dir ? t.link() : t.hint, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    QColor fill = dir ? t.link() : t.hint;
    fill.setAlphaF(0.18);
    p.setBrush(fill);
    double x = r.left(), y = r.top();
    if (dir)
        p.drawPolygon(QPolygonF({{x + 2, y + 5}, {x + 8, y + 5}, {x + 10.5, y + 8}, {x + 20, y + 8}, {x + 20, y + 18}, {x + 2, y + 18}}));
    else {
        p.drawPolygon(QPolygonF({{x + 5, y + 2}, {x + 13, y + 2}, {x + 18, y + 7}, {x + 18, y + 20}, {x + 5, y + 20}}));
        p.drawPolyline(QPolygonF({{x + 13, y + 2}, {x + 13, y + 7}, {x + 18, y + 7}}));
    }
}

class ItemDelegate : public QStyledItemDelegate {
public:
    const Theme *const *thm;
    explicit ItemDelegate(const Theme *const *t, QObject *p) : QStyledItemDelegate(p), thm(t) {}

    QSize sizeHint(const QStyleOptionViewItem &opt, const QModelIndex &) const override {
        QFontMetrics fm(opt.font);
        return QSize(200, int(fm.height() * 2.1 + 20));
    }
    void paint(QPainter *p, const QStyleOptionViewItem &opt, const QModelIndex &idx) const override {
        const Theme &t = **thm;
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        QRectF r = QRectF(opt.rect).adjusted(0, 2, -2, -2);
        bool sel = opt.state & QStyle::State_Selected;
        bool focus = sel && (opt.state & QStyle::State_Active) &&
                     static_cast<const QWidget *>(opt.widget)->hasFocus();
        if (sel) {
            QColor bg = t.sel;
            if (!focus) bg.setAlphaF(0.45);
            p->setPen(Qt::NoPen);
            p->setBrush(bg);
            p->drawRoundedRect(r, 6, 6);
        }
        QFont f = opt.font, nf = f, df = f;
        nf.setPointSizeF(f.pointSizeF() * 1.05);
        df.setPointSizeF(f.pointSizeF() * 0.86);
        QFontMetricsF fm(nf), dm(df);
        bool enabled = idx.flags() & Qt::ItemIsEnabled, isDir = idx.data(DirRole).toBool();
        // links: Zifferntaste (zuletzt bearbeitet) oder Symbol
        QRectF icon(r.left() + 10, r.center().y() - 11, 22, 22);
        QString num = idx.data(NumRole).toString();
        if (!num.isEmpty()) {
            p->setFont(df);
            ui::drawKeyCap(*p, t, icon, num);
        } else if (enabled) {
            drawIcon(*p, t, icon, isDir);
        }
        double x = enabled ? icon.right() + 12 : r.left() + 12, w = r.right() - x - 8;
        double y = r.center().y() - (fm.height() + dm.height()) / 2;
        p->setFont(nf);
        p->setPen(isDir ? t.link() : t.fg);
        p->drawText(QPointF(x, y + fm.ascent()), fm.elidedText(idx.data(Qt::DisplayRole).toString(), Qt::ElideMiddle, w));
        p->setFont(df);
        p->setPen(sel && focus ? Theme::mix(t.hint, t.fg, 0.5) : t.hint);
        p->drawText(QPointF(x, y + fm.height() + dm.ascent()), dm.elidedText(idx.data(DetailRole).toString(), Qt::ElideMiddle, w));
        p->restore();
    }
};

} // namespace

// ---------- zuletzt bearbeitet ----------

QStringList StartScreen::recentFiles() {
    QStringList out;
    for (const QString &p : QSettings().value("recent").toStringList())
        if (QFileInfo(p).isFile()) out << p;
    return out;
}

void StartScreen::addRecent(const QString &path) {
    QString p = QFileInfo(path).absoluteFilePath();
    QStringList l = QSettings().value("recent").toStringList();
    l.removeAll(p);
    l.prepend(p);
    while (l.size() > 20) l.removeLast();
    QSettings().setValue("recent", l);
}

void StartScreen::removeRecent(const QString &path) {
    QStringList l = QSettings().value("recent").toStringList();
    l.removeAll(path);
    QSettings().setValue("recent", l);
}

// ---------- Arbeitsordner (wie in VS Code) ----------

QString StartScreen::workspace() {
    QString d = QSettings().value("workspace").toString();
    return !d.isEmpty() && QFileInfo(d).isDir() ? d : QString();
}

void StartScreen::setWorkspace(const QString &dir) {
    QString d = dir.isEmpty() ? QString() : QDir(dir).absolutePath();
    QSettings().setValue("workspace", d);
    if (!d.isEmpty()) QSettings().setValue("browseDir", d);
}

// ---------- Aufbau ----------

StartScreen::StartScreen(QWidget *parent) : QWidget(parent) {
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(32, 24, 32, 16);
    outer->setSpacing(6);

    title = new QLabel("sobert", this);
    QFont tf = font();
    tf.setPointSizeF(tf.pointSizeF() * 2.4);
    tf.setBold(true);
    title->setFont(tf);
    sub = new QLabel(this);
    sub->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    outer->addWidget(title);
    outer->addWidget(sub);

    auto *btns = new QHBoxLayout;
    btns->setSpacing(10);
    newBtn = new QPushButton("Neues Dokument", this);
    openBtn = new QPushButton("Öffnen …", this);
    dirBtn = new QPushButton(this);
    for (auto *b : {newBtn, openBtn, dirBtn}) {
        b->setCursor(Qt::PointingHandCursor);
        b->setFocusPolicy(Qt::NoFocus);
        btns->addWidget(b);
    }
    btns->addStretch();
    outer->addSpacing(8);
    outer->addLayout(btns);
    outer->addSpacing(12);
    connect(newBtn, &QPushButton::clicked, this, [this] { if (onNew) onNew(); });
    connect(openBtn, &QPushButton::clicked, this, [this] { if (onOpenDialog) onOpenDialog(); });
    connect(dirBtn, &QPushButton::clicked, this, [this] { if (onChooseDir) onChooseDir(); });

    auto *cols = new QHBoxLayout;
    cols->setSpacing(16);
    int n = 0;
    auto column = [&](QLabel *&head, QListWidget *&list, const QString &text) {
        auto *card = cards[n++] = new QFrame(this);
        card->setObjectName("card");
        auto *v = new QVBoxLayout(card);
        v->setContentsMargins(12, 12, 8, 8);
        head = new QLabel(text, card);
        head->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        head->setIndent(6);
        QFont hf = font();
        hf.setBold(true);
        head->setFont(hf);
        list = new QListWidget(card);
        list->setItemDelegate(new ItemDelegate(&thm, list));
        list->setFrameShape(QFrame::NoFrame);
        list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        list->installEventFilter(this);
        connect(list, &QListWidget::itemActivated, this, [this](QListWidgetItem *it) { activate(it); });
        connect(list, &QListWidget::itemClicked, this, [this](QListWidgetItem *it) { activate(it); });
        connect(list, &QListWidget::currentRowChanged, this, [this] { update(); }); // Figur schaut mit
        v->addWidget(head);
        v->addWidget(list, 1);
        cols->addWidget(card, 1);
    };
    column(recentHead, recent, "Zuletzt bearbeitet");
    column(filesHead, files, "Dateien");
    outer->addLayout(cols, 1);

    hint = new ui::KeyHints({{"n", "neu"}, {"o", "Datei suchen"}, {"j k", "wählen"}, {"Enter", "öffnen"}, {"Tab", "Spalte"},
                             {"1–9", "zuletzt bearbeitet"}, {"⌫", "Ordner hoch"}, {"f", "Arbeitsordner wählen"},
                             {"w", "diesen Ordner nehmen"}, {"Entf", "aus Liste"}, {"q", "beenden"}}, *thm, this);
    outer->addSpacing(8);
    outer->addWidget(hint);
}

void StartScreen::setTheme(const Theme &t) {
    thm = &t;
    auto btn = [&t](const QColor &bg, const QColor &fg, const QColor &border, const QColor &hover) {
        return QString("QPushButton{background:%1;color:%2;border:1px solid %3;border-radius:8px;padding:8px 16px;}"
                       "QPushButton:hover{background:%4;}")
            .arg(bg.name(), fg.name(), border.name(), hover.name());
    };
    newBtn->setStyleSheet(btn(t.accent, t.on(t.accent), t.accent, Theme::mix(t.accent, t.fg, 0.12)) +
                          "QPushButton{font-weight:bold;}");
    for (auto *b : {openBtn, dirBtn}) b->setStyleSheet(btn(t.raised(), t.fg, t.line(), t.sel));
    title->setStyleSheet("color:" + t.fg.name() + ";");
    sub->setStyleSheet("color:" + t.hint.name() + ";");
    hint->setTheme(t);
    for (auto *l : {recentHead, filesHead}) l->setStyleSheet("color:" + t.gutterCur.name() + ";");
    QColor card = Theme::mix(t.bg, t.statusBg, 0.55);
    for (auto *c : cards)
        c->setStyleSheet(QString("QFrame#card{background:rgba(%1,%2,%3,225);border:1px solid %4;border-radius:12px;}"
                                 "QListWidget{background:transparent;outline:none;}")
                             .arg(card.red()).arg(card.green()).arg(card.blue()).arg(t.line().name()) + t.baseSheet());
    update();
}

void StartScreen::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), thm->bg);
    p.setFont(font());
    decor::paintBackdrop(p, *thm, rect());
    if (thm->decor != Decor::None) {
        // hinter den Tastenhinweisen ruhiger, damit sie lesbar bleiben
        QColor veil = thm->bg;
        veil.setAlphaF(0.7);
        p.fillRect(QRect(0, hint->y() - 6, width(), height()), veil);
    }
    // Figur sitzt auf der rechten Karte und schaut auf den gewählten Eintrag
    double bottom = cards[1]->y() + 1, s = std::min(120.0, bottom - 8);
    if (dirBtn->geometry().right() > width() - 32 - s - 16) s = std::min(s, dirBtn->y() - 14.0), bottom = dirBtn->y() - 6;
    if (thm->decor == Decor::EightBit) bottom += s * 0.18; // steht sonst in der Luft
    QListWidget *list = files->hasFocus() ? files : recent;
    decor::State st;
    st.awake = true;
    st.step = std::max(0, list->currentRow());
    if (auto *it = list->currentItem())
        st.look = list->mapTo(this, list->visualItemRect(it).center());
    decor::paintFigureIn(p, *thm, QRectF(width() - 32 - s - 10, bottom - s, s, s), st);
}

void StartScreen::refresh() {
    recent->clear();
    int n = 0;
    for (const QString &p : recentFiles()) {
        QFileInfo fi(p);
        auto *it = new QListWidgetItem(fi.fileName(), recent);
        it->setData(PathRole, fi.absoluteFilePath());
        if (++n <= 9) it->setData(NumRole, QString::number(n));
        it->setData(DetailRole, homeShort(fi.absolutePath()) + " · " + when(fi.lastModified()));
    }
    if (recent->count() == 0) {
        auto *it = new QListWidgetItem("Noch nichts bearbeitet", recent);
        it->setData(DetailRole, "Neues Dokument mit n, gespeichert wird mit :w");
        it->setFlags(Qt::NoItemFlags);
    }
    QString ws = workspace();
    dirBtn->setText(ws.isEmpty() ? "Arbeitsordner wählen …" : "Ordner: " + QFileInfo(ws).fileName());
    sub->setText(ws.isEmpty() ? "Mathe-Notizblock – womit willst du weitermachen?"
                              : "Mathe-Notizblock – neue Dateien landen in " + homeShort(ws));
    QString d = ws.isEmpty() ? QSettings().value("browseDir").toString() : ws;
    if (d.isEmpty() || !QFileInfo(d).isDir()) {
        QStringList r = recentFiles();
        d = r.isEmpty() ? QDir::homePath() : QFileInfo(r.first()).absolutePath();
    }
    setDir(d);
    recent->setCurrentRow(0);
}

void StartScreen::setDir(const QString &d) {
    dir = QDir(d).absolutePath();
    QSettings().setValue("browseDir", dir);
    filesHead->setText((dir == workspace() ? "Arbeitsordner  ·  " : "Dateien  ·  ") + homeShort(dir));
    fillFiles();
}

void StartScreen::fillFiles() {
    files->clear();
    QDir qd(dir);
    if (!qd.isRoot()) {
        auto *up = new QListWidgetItem("..", files);
        up->setData(PathRole, QFileInfo(dir).absolutePath());
        up->setData(DetailRole, "Ordner hoch");
        up->setData(DirRole, true);
    }
    for (const QFileInfo &fi : qd.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::IgnoreCase)) {
        auto *it = new QListWidgetItem(fi.fileName(), files);
        it->setData(PathRole, fi.absoluteFilePath());
        it->setData(DetailRole, "Ordner");
        it->setData(DirRole, true);
    }
    QFileInfoList fl = qd.entryInfoList(QDir::Files, QDir::Time);
    for (const QFileInfo &fi : fl) {
        if (!isTextFile(fi)) continue;
        auto *it = new QListWidgetItem(fi.fileName(), files);
        it->setData(PathRole, fi.absoluteFilePath());
        double kb = fi.size() / 1024.0;
        QString size = fi.size() < 1024 ? QString("%1 B").arg(fi.size()) : QString("%1 KB").arg(kb, 0, 'f', 1);
        it->setData(DetailRole, when(fi.lastModified()) + " · " + size);
        it->setData(DirRole, false);
    }
    files->setCurrentRow(0);
}

void StartScreen::focusFirst() {
    bool any = recent->count() && (recent->item(0)->flags() & Qt::ItemIsEnabled);
    (any ? recent : files)->setFocus();
}

void StartScreen::activate(QListWidgetItem *it) {
    if (!it || !(it->flags() & Qt::ItemIsEnabled)) return;
    QString p = it->data(PathRole).toString();
    if (it->data(DirRole).toBool()) {
        setDir(p);
        return;
    }
    if (onOpen) onOpen(p);
}

bool StartScreen::eventFilter(QObject *o, QEvent *e) {
    if (e->type() != QEvent::KeyPress) return QWidget::eventFilter(o, e);
    auto *k = static_cast<QKeyEvent *>(e);
    auto *list = static_cast<QListWidget *>(o);
    QListWidget *other = list == recent ? files : recent;
    auto move = [list](int d) {
        int n = list->count();
        if (!n) return;
        int r = std::clamp(list->currentRow() + d, 0, n - 1);
        list->setCurrentRow(r);
    };
    switch (k->key()) {
    case Qt::Key_J: case Qt::Key_Down: move(1); return true;
    case Qt::Key_K: case Qt::Key_Up: move(-1); return true;
    case Qt::Key_G:
        if (k->modifiers() & Qt::ShiftModifier) list->setCurrentRow(list->count() - 1);
        else list->setCurrentRow(0);
        return true;
    case Qt::Key_Tab: case Qt::Key_Backtab: case Qt::Key_Left: case Qt::Key_Right: case Qt::Key_H: case Qt::Key_L:
        other->setFocus();
        if (other->currentRow() < 0) other->setCurrentRow(0);
        return true;
    case Qt::Key_Return: case Qt::Key_Enter: activate(list->currentItem()); return true;
    case Qt::Key_Backspace:
        if (!QDir(dir).isRoot()) setDir(QFileInfo(dir).absolutePath());
        files->setFocus();
        return true;
    case Qt::Key_Delete: case Qt::Key_X:
        if (list == recent && list->currentItem() && (list->currentItem()->flags() & Qt::ItemIsEnabled)) {
            int r = list->currentRow();
            removeRecent(list->currentItem()->data(PathRole).toString());
            refresh();
            recent->setFocus();
            recent->setCurrentRow(std::min(r, recent->count() - 1));
        }
        return true;
    case Qt::Key_N: if (onNew) onNew(); return true;
    case Qt::Key_O: if (onOpenDialog) onOpenDialog(); return true;
    case Qt::Key_Q: if (onQuit) onQuit(); return true;
    case Qt::Key_F: if (onChooseDir) onChooseDir(); return true;
    case Qt::Key_W:  // gerade angezeigten Ordner zum Arbeitsordner machen
        setWorkspace(dir);
        refresh();
        files->setFocus();
        return true;
    case Qt::Key_Escape: if (onNew) onNew(); return true;
    case Qt::Key_AsciiTilde:
        setDir(QDir::homePath());
        files->setFocus();
        return true;
    default: break;
    }
    if (k->key() >= Qt::Key_1 && k->key() <= Qt::Key_9) {
        int r = k->key() - Qt::Key_1;
        if (r < recent->count()) activate(recent->item(r));
        return true;
    }
    return QWidget::eventFilter(o, e);
}
