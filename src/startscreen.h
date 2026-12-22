// Startseite (wie bei Word): zuletzt bearbeitete Dateien + Dateien eines Ordners
#pragma once

#include "theme.h"

#include <QListWidget>
#include <QWidget>
#include <functional>

class QFrame;
class QLabel;
class QPushButton;

namespace ui { class KeyHints; }

class StartScreen : public QWidget {
public:
    explicit StartScreen(QWidget *parent = nullptr);

    void refresh();                    // Listen neu einlesen
    void setTheme(const Theme &t);
    void focusFirst();

    std::function<void(const QString &path)> onOpen;
    std::function<void()> onNew;
    std::function<void()> onOpenDialog;
    std::function<void()> onQuit;
    std::function<void()> onChooseDir;  // Arbeitsordner wählen

    static QString workspace();         // gewählter Arbeitsordner, leer = keiner
    static void setWorkspace(const QString &dir);

    static QStringList recentFiles();  // vorhandene, neueste zuerst
    static void addRecent(const QString &path);
    static void removeRecent(const QString &path);

protected:
    bool eventFilter(QObject *o, QEvent *e) override;
    void paintEvent(QPaintEvent *) override;

private:
    QListWidget *recent, *files;
    QLabel *title, *sub, *recentHead, *filesHead;
    ui::KeyHints *hint;
    QFrame *cards[2];
    QPushButton *newBtn, *openBtn, *dirBtn;
    QString dir;
    const Theme *thm = &themes().front();

    void fillFiles();
    void setDir(const QString &d);
    void activate(QListWidgetItem *it);
};
