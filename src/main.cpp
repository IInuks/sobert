#include "editor.h"

#include <QApplication>
#include <QCloseEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QMainWindow>
#include <QMenuBar>
#include <QMessageBox>
#include <QStatusBar>
#include <QTextStream>

class MainWindow : public QMainWindow {
public:
    MainWindow() {
        ed = new Editor(this);
        setCentralWidget(ed);
        resize(800, 600);

        auto *file = menuBar()->addMenu("&Datei");
        file->addAction("&Neu", QKeySequence::New, this, [this] { if (maybeSave()) { ed->clear(); setPath({}); } });
        file->addAction("Ö&ffnen…", QKeySequence::Open, this, [this] {
            if (!maybeSave()) return;
            QString p = QFileDialog::getOpenFileName(this, "Öffnen");
            if (!p.isEmpty()) load(p);
        });
        file->addAction("&Speichern", QKeySequence::Save, this, [this] { save(); });
        file->addAction("Speichern &unter…", QKeySequence::SaveAs, this, [this] { saveAs(); });
        file->addSeparator();
        file->addAction("&Beenden", QKeySequence::Quit, this, [this] { close(); });

        auto *view = menuBar()->addMenu("&Ansicht");
        view->addAction("Größer", QKeySequence::ZoomIn, ed, [this] { ed->zoomIn(1); });
        view->addAction("Kleiner", QKeySequence::ZoomOut, ed, [this] { ed->zoomOut(1); });

        auto *help = menuBar()->addMenu("&Hilfe");
        help->addAction("Kurzanleitung", this, [this] {
            QMessageBox::information(this, "Kurzanleitung",
                "Rechnen:  1+1=   → grauer Vorschlag, Tab nimmt an\n\n"
                "Umformen:  a+b=7 | -b   Enter → nächste Zeile schlägt a=7-b vor\n"
                "   oder in eigener Zeile unter der Gleichung:  | -b\n"
                "   erlaubt: + - * / : ^\n\n"
                "Abschreiben:  7+b=c =   Enter → Gleichung wird in die nächste Zeile kopiert\n\n"
                "Esc verwirft einen Vorschlag.");
        });

        connect(ed, &Editor::hint, this, [this](const QString &m) { statusBar()->showMessage(m, 4000); });
        connect(ed->document(), &QTextDocument::modificationChanged, this, [this] { updateTitle(); });
        updateTitle();
    }

    void load(const QString &p) {
        QFile f(p);
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            if (!QFileInfo::exists(p)) { setPath(p); return; } // neue Datei
            QMessageBox::warning(this, "Fehler", "Kann " + p + " nicht öffnen");
            return;
        }
        ed->setPlainText(QString::fromUtf8(f.readAll()));
        setPath(p);
    }

protected:
    void closeEvent(QCloseEvent *e) override {
        if (maybeSave()) e->accept(); else e->ignore();
    }

private:
    Editor *ed;
    QString path;

    void setPath(const QString &p) {
        path = p;
        ed->document()->setModified(false);
        updateTitle();
    }

    void updateTitle() {
        QString name = path.isEmpty() ? "Unbenannt" : QFileInfo(path).fileName();
        setWindowTitle((ed->document()->isModified() ? "• " : "") + name + " – notepad");
    }

    bool save() {
        if (path.isEmpty()) return saveAs();
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QMessageBox::warning(this, "Fehler", "Kann " + path + " nicht speichern");
            return false;
        }
        f.write(ed->toPlainText().toUtf8());
        ed->document()->setModified(false);
        statusBar()->showMessage("Gespeichert", 2000);
        return true;
    }

    bool saveAs() {
        QString p = QFileDialog::getSaveFileName(this, "Speichern unter", path.isEmpty() ? "notiz.txt" : path);
        if (p.isEmpty()) return false;
        path = p;
        bool ok = save();
        updateTitle();
        return ok;
    }

    bool maybeSave() {
        if (!ed->document()->isModified()) return true;
        auto r = QMessageBox::question(this, "Ungespeichert", "Änderungen speichern?",
                                       QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
        if (r == QMessageBox::Save) return save();
        return r == QMessageBox::Discard;
    }
};

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setApplicationName("notepad");
    app.setDesktopFileName("notepad");
    MainWindow w;
    if (argc > 1) w.load(QString::fromLocal8Bit(argv[1]));
    w.show();
    return app.exec();
}
