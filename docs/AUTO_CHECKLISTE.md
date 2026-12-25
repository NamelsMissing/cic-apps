# Auto-Checklisten

Alle Tests: Auto steht (P, Handbremse), Zündung an bzw. Motor läuft, CIC vollständig hochgefahren.
Handschuhfach-USB. Nach dem Test den ganzen Ordner `CICAPPS/LOG/` zurückbringen (enthält keine FIN).
Notfall: Stick abziehen. Bleibt das Bild hängen: Notfall-Stick einstecken; sonst CIC neu starten
(höchstens einmal je Test).

## Test 1 – Machbarkeit (Test-Stick, freier Bau)
Ziel: Läuft ein selbst gebautes Programm? Erscheint die eigene Ebene? Was macht die Rückfahrkamera?

1. Store-Seite → „Weitere Sticks“ → **Test-Stick**; ZIP auf einen FAT32-Stick entpacken.
2. Einstecken, **Drehknopf nicht benutzen** (das BMW-Menü dahinter würde reagieren).
3. Erwartet nach wenigen Sekunden: Testbild mit Farbbalken, „CIC Apps – Testbild“, Umlauten und Countdown
   von 15 → 1. Danach von selbst wieder das BMW-Menü.
4. Während des Countdowns (Bremse treten): **R einlegen** – erscheint die Rückfahrkamera **über** dem Testbild?
   Dann wieder P. Ergebnis notieren (ja / nein / Kamera erst nach Ende).
5. Mögliche Ergebnisse:
   - kein Bild, BMW-Menü bleibt: Programm startet nicht → Logs zeigen warum (Lader, Bibliothek, rc).
   - Testbild bleibt hängen: Stick ab; dann Notfall-Stick; notfalls CIC-Neustart.
6. Zurückbringen: `CICAPPS/LOG/START.TXT`, `HALLO.TXT`, `BILD.TXT`, `SYSTEM.TXT` (Systemliste, ohne FIN).

## Test 1b – Analyse-Stick (optional, für Diagnoseweg und Plugin)
Wie Test 1, zusätzlich wird der Flash-Inhalt **gelesen** und als `CICAPPS/LOG/fs0.img` auf den Stick kopiert
(dauert einige Minuten, Motor laufen lassen). Die Datei enthält private Fahrzeugdaten: nur lokal auf den Pi, nie teilen.

## Test 2 – App-Stick (später, wenn `cicapps` für das CIC gebaut ist)
1. Store → Apps wählen → „Stick erstellen“.
2. Erwartet: Startmenü „CIC Apps“ mit Kacheln. Drehen bewegt die Auswahl, Drücken öffnet, lang Drücken
   (0,8 s) zurück. Das BMW-Menü dahinter darf **nicht** mitreagieren (Knopf stummgeschaltet) – sonst notieren.
3. Prüfen: Datenquelle (zeigt „keine“), Systeminfo (REMOTE_HMI, CarPlay = ja), Tankbuch (Eintrag speichern),
   Spiele zeigen „Nur im Stand – Fahrzustand unbekannt“, Fehlerspeicher/xDrive zeigen „Kein Diagnosezugang“.
   Nach dem Schließen: Drehknopf bedient das BMW-Menü wieder normal.
4. Ende: Kachel „Schließen“ oder 2 min nichts tun → BMW-Menü kommt zurück.
5. Zurückbringen: `CICAPPS/LOG/` (START.TXT, CICAPPS.TXT, STDOUT.TXT).

## Test 3 – Installieren (später, mit App-Stick)
1. App-Stick einstecken → Startmenü → **Apps verwalten**. Erwartet: alle Apps „nicht installiert“, oben „CIC nichts installiert“.
2. „Alle installieren / aktualisieren“ → „Ausführen“ → „Ja“. Das BMW-Menü ist kurz zu sehen, dann kommt die
   Verwaltung mit „n erledigt, 0 Fehler“ zurück.
3. Menü schließen, Stick abziehen. **Start-Stick** einstecken: Startmenü erscheint, installierte Apps sind da,
   Tankbuch-Einträge sind noch vorhanden.
4. Optional: eine App deinstallieren, prüfen, dass sie aus dem Menü verschwindet.
5. Am Ende **Deinstallations-Stick**: entfernt alles; danach startet der Start-Stick nichts mehr.
6. Zurückbringen: `CICAPPS/LOG/START.TXT` (enthält Auftrag, Vergleiche, freien Speicher).

## Ohne Tempo testen
Spiele und „nur im Stand“-Funktionen fragen bei unbekanntem Tempo **„Steht das Fahrzeug?“**. „Steht – starten“
gilt, bis CIC Apps schließt oder ein gültiges Tempo > 0 ankommt. Fehlerspeicher löschen und xDrive aus fragen
dasselbe in ihrer Rückfrage. Nur bestätigen, wenn das Auto wirklich steht.
