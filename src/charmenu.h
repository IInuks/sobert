// Sonderzeichen-Menü: Suchfeld + Raster, komplett per Tastatur bedienbar.
#pragma once

#include <QDialog>
#include <QString>
#include <functional>
#include <vector>

class QLineEdit;
class CharGrid;

struct CharEntry {
    QString show;      // was im Raster steht
    QString insert;    // was eingefügt wird
    int cursorBack;    // Cursor danach so viele Zeichen zurück (z.B. in die Klammer)
    QString names;     // Suchbegriffe
    QString group;
};

const std::vector<CharEntry> &charEntries();

class CharMenu : public QDialog {
    Q_OBJECT
public:
    explicit CharMenu(QWidget *parent = nullptr);
    const CharEntry *chosen() const { return result; }

protected:
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    QLineEdit *search;
    CharGrid *grid;
    const CharEntry *result = nullptr;
    std::function<void()> keepVisible;
    void pick(const CharEntry *e);
};
