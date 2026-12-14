#pragma once

#include <QPlainTextEdit>

// Texteditor mit grauen Vorschlägen (Tab nimmt an, Esc verwirft).
class Editor : public QPlainTextEdit {
    Q_OBJECT
public:
    explicit Editor(QWidget *parent = nullptr);

signals:
    void hint(const QString &msg);

protected:
    void keyPressEvent(QKeyEvent *e) override;
    void paintEvent(QPaintEvent *e) override;

private:
    QString ghost() const;            // Rest, der grau angezeigt wird
    QString liveSuggestion() const;   // "1+1=" -> "2"
    QString findEquation(int blockNumber, const QString &lineBeforePipe) const;
    bool handleEnter();

    // Vorschlag nach Umformung: ganze Zeile für einen Block
    int pendingBlock = -1;
    QString pendingLine;
    bool dismissed = false;
};
