# sobert

Ein Notizblock zum Mathe-Lernen (C++17 / Qt 6). Er hilft nur ein bisschen: Zahlen werden
ausgerechnet, Gleichungen löst du selbst.

- `1+1=` → das Ergebnis erscheint grau, **Tab** übernimmt es
- `1+1=2 =` → grau `2=2` gleich in derselben Zeile (zusammengefasst), **Tab** übernimmt
- direkt hinter `)` steht grau das Ergebnis der Klammer: `1+1(2+2)` + **Tab** → `1+1*4`
- falsche Gleichungen (`1=2`) bekommen links am Rand einen roten Punkt
- `a+b=7 | -b` **Enter** → nächste Zeile schlägt `a=7-b` vor (Umformen), auch quadrieren `| ^2` (`√x=3` → `x=9`) und logarithmieren `| log` / `| ln` mit Log-Regeln (`1.03^n=1.6` → `n*log(1.03)=log(1.6)`)
- echte Brüche (**Strg+B**, oder `3/` + Tab), Wurzeln `√ ∛ √[n]()`, Hochzahlen mit `^`
  (**Leertaste** springt aus Bruch und Hochzahl heraus)
- Funktionen `sin cos tan ln log …` (Grad oder Bogenmaß), komplexe Zahlen `3+4i`, Polarform `5∠53.13`
- Variablen (`a=10` gilt für alle Zeilen darunter, auch längere Namen wie `xl=1+1`, `rp1=7`; `:xl` = x·l), `@3` = Ergebnis von Zeile 3; Kommentarzeilen `// Aufgabe 2` werden nicht gerechnet und trennen Abschnitte – darunter gelten die Variablen von oben nicht mehr
- `12..` hinter einem Ergebnis unterstreicht es doppelt, **Alt+↑↓** schlägt diese Ergebnisse in der aktuellen Zeile vor (Tab fügt ein)
- Markieren mit der Maus oder **Umschalt+Pfeile**, **Strg+A/C/X/V** wie gewohnt (auch mit anderen Programmen)
- Vim-Tasten (Normal-/Einfüge-/Auswahlmodus, `:w`, `:q`, `dd`, `ciw` …)
- Startseite mit zuletzt bearbeiteten Dateien, Farbthemen (Dunkel, Weiß, Karopapier, Tafel, Nord, Sepia, Synthwave, Weltraum, Matrix, 8-Bit, Badeente, Katze – die letzten sechs mit Hintergrundbild und einer Figur, die beim Tippen mitmacht und sich bei falschen Gleichungen meldet)

**F1** im Programm zeigt alle Tasten und Befehle.

## Bauen und starten

Braucht Qt 6 (`qmake6`) und einen C++17-Compiler.

```sh
./run.sh            # bauen und starten
./run.sh datei.txt  # Datei direkt öffnen
./run-tests.sh      # Tests (Mathe-Engine + Tastatur-Test, offscreen)
```
