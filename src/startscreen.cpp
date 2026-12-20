#include "startscreen.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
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

enum Role { PathRole = Qt::UserRole, DetailRole, DirRole };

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

class ItemDelegate : public QStyledItemDelegate {
public:
    const Theme *const *thm;
    explicit ItemDelegate(const Theme *const *t, QObject *p) : QStyledItemDelegate(p), thm(t) {}

    QSize sizeHint(const QStyleOptionViewItem &opt, const QModelIndex &) const override {
        QFontMetrics fm(opt.font);
        return QSize(200, int(fm.height() * 3.1));
    }
    void paint(QPainter *p, const QStyleOptionViewItem &opt, const QModelIndex &idx) const override {
        const Theme &t = **thm;
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        QRectF r = QRectF(opt.rect).adjusted(4, 2, -4, -2);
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
        QFont f = opt.font;
        QFontMetricsF fm(f);
        double x = r.left() + 12;
        bool isDir = idx.data(DirRole).toBool();
        QString name = idx.data(Qt::DisplayRole).toString();
        QFont nf = f;
        nf.setPointSizeF(f.pointSizeF() * 1.08);
        p->setFont(nf);
        p->setPen(isDir ? t.accent : t.fg);
        p->drawText(QPointF(x, r.top() + fm.height() * 1.2), (isDir ? "▸ " : "") + name);
        QFont df = f;
        df.setPointSizeF(f.pointSizeF() * 0.86);
        p->setFont(df);
        p->setPen(t.hint);
        p->drawText(QPointF(x, r.top() + fm.height() * 2.3), idx.data(DetailRole).toString());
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
    setAutoFillBackground(true);
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(36, 26, 36, 14);
    outer->setSpacing(10);

    title = new QLabel("sobert", this);
    QFont tf = font();
    tf.setPointSizeF(tf.pointSizeF() * 2.4);
    tf.setBold(true);
    title->setFont(tf);
    sub = new QLabel("Mathe-Notizblock – womit willst du weitermachen?", this);
    outer->addWidget(title);
    outer->addWidget(sub);

    auto *btns = new QHBoxLayout;
    newBtn = new QPushButton("＋  Neues Dokument   (n)", this);
    openBtn = new QPushButton("Öffnen …   (o)", this);
    dirBtn = new QPushButton(this);
    for (auto *b : {newBtn, openBtn, dirBtn}) {
        b->setCursor(Qt::PointingHandCursor);
        b->setFocusPolicy(Qt::NoFocus);
        btns->addWidget(b);
    }
    btns->addStretch();
    outer->addSpacing(6);
    outer->addLayout(btns);
    outer->addSpacing(10);
    connect(newBtn, &QPushButton::clicked, this, [this] { if (onNew) onNew(); });
    connect(openBtn, &QPushButton::clicked, this, [this] { if (onOpenDialog) onOpenDialog(); });
    connect(dirBtn, &QPushButton::clicked, this, [this] { if (onChooseDir) onChooseDir(); });

    auto *cols = new QHBoxLayout;
    cols->setSpacing(28);
    auto column = [&](QLabel *&head, QListWidget *&list, const QString &text) {
        auto *v = new QVBoxLayout;
        head = new QLabel(text, this);
        QFont hf = font();
        hf.setBold(true);
        hf.setPointSizeF(hf.pointSizeF() * 1.1);
        head->setFont(hf);
        list = new QListWidget(this);
        list->setItemDelegate(new ItemDelegate(&thm, list));
        list->setFrameShape(QFrame::NoFrame);
        list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        list->installEventFilter(this);
        connect(list, &QListWidget::itemActivated, this, [this](QListWidgetItem *it) { activate(it); });
        connect(list, &QListWidget::itemClicked, this, [this](QListWidgetItem *it) { activate(it); });
        v->addWidget(head);
        v->addWidget(list, 1);
        cols->addLayout(v, 1);
    };
    column(recentHead, recent, "Zuletzt bearbeitet");
    column(filesHead, files, "Dateien");
    outer->addLayout(cols, 1);

    hint = new QLabel("j k / ↑ ↓ wählen · Enter öffnen · Tab / ← → Spalte · Backspace Ordner hoch · "
                      "1–9 zuletzt bearbeitete · n neu · o öffnen · f Arbeitsordner · w Arbeitsordner = dieser Ordner · "
                      "Entf aus Liste · q beenden", this);
    hint->setWordWrap(true);
    outer->addWidget(hint);
}

void StartScreen::setTheme(const Theme &t) {
    thm = &t;
    QPalette pal = palette();
    pal.setColor(QPalette::Window, t.bg);
    setPalette(pal);
    QString btn = QString("QPushButton{background:%1;color:%2;border:none;border-radius:6px;padding:9px 18px;}"
                          "QPushButton:hover{background:%3;}")
                      .arg(t.statusBg.name(), t.fg.name(), t.sel.name());
    newBtn->setStyleSheet(QString("QPushButton{background:%1;color:%2;border:none;border-radius:6px;padding:9px 18px;"
                                  "font-weight:bold;} QPushButton:hover{background:%3;}")
                              .arg(t.accent.name(), t.light ? "#ffffff" : t.bg.name(), t.accent.lighter(115).name()));
    openBtn->setStyleSheet(btn);
    dirBtn->setStyleSheet(btn);
    title->setStyleSheet("color:" + t.fg.name() + ";");
    for (auto *l : {sub, hint}) l->setStyleSheet("color:" + t.hint.name() + ";");
    for (auto *l : {recentHead, filesHead}) l->setStyleSheet("color:" + t.gutterCur.name() + ";");
    for (auto *l : {recent, files})
        l->setStyleSheet(QString("QListWidget{background:%1;color:%2;outline:none;}"
                                 "QScrollBar:vertical{background:%1;width:8px;}"
                                 "QScrollBar::handle:vertical{background:%3;border-radius:4px;min-height:30px;}"
                                 "QScrollBar::add-line,QScrollBar::sub-line{height:0;}")
                             .arg(t.bg.name(), t.fg.name(), t.statusBg.darker(t.light ? 115 : 70).name()));
    update();
}

void StartScreen::refresh() {
    recent->clear();
    int n = 0;
    for (const QString &p : recentFiles()) {
        QFileInfo fi(p);
        auto *it = new QListWidgetItem(fi.fileName(), recent);
        it->setData(PathRole, fi.absoluteFilePath());
        QString num = ++n <= 9 ? QString("%1 · ").arg(n) : QString();
        it->setData(DetailRole, num + homeShort(fi.absolutePath()) + " · " + when(fi.lastModified()));
    }
    if (recent->count() == 0) {
        auto *it = new QListWidgetItem("Noch nichts bearbeitet", recent);
        it->setData(DetailRole, "Neues Dokument mit n, gespeichert wird mit :w");
        it->setFlags(Qt::NoItemFlags);
    }
    QString ws = workspace();
    dirBtn->setText(ws.isEmpty() ? "Arbeitsordner wählen …   (f)" : "Arbeitsordner: " + homeShort(ws) + "   (f)");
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
    filesHead->setText((dir == workspace() ? "Arbeitsordner   " : "Dateien   ") + homeShort(dir));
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
