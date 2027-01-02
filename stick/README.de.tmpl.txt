CIC Apps - Stick {version} ({mode})
====================================
Inhalt: {apps}

Stick vorbereiten
1. USB-Stick mit FAT32 (MBR-Partitionstabelle), 4-32 GB.
2. Alles aus diesem ZIP in die WURZEL des Sticks kopieren: die Datei copie_scr.sh
   und der Ordner CICAPPS muessen ganz oben liegen, nicht in einem Unterordner.
3. Stick sicher auswerfen.

Im Auto
1. Parken, Zuendung an (am besten Motor laufen lassen). Warten, bis das CIC
   vollstaendig gestartet ist und die Navigationskarte zeigt.
2. Stick in den USB-Anschluss im Handschuhfach stecken (nicht Mittelarmlehne).
3. Ein Status-Bildschirm zeigt jeden Schritt: Pruefung (nur lesend),
   Backup auf den Stick, automatische Updates installierter Apps. Dann kommt
   das Menue.
   Passt etwas nicht, erscheint eine Meldung mit "Beenden" und es wird nichts
   geaendert. Drehknopf nicht lesbar? Stick abziehen zum Beenden.
   Drehen = Auswahl, Druecken = oeffnen, lang Druecken = zurueck.
   Die Kachel "Schliessen" fuehrt zurueck ins BMW-Menue.

Installieren, aktualisieren, deinstallieren (App-Stick)
- Kachel "Verwalten": jede App zeigt ihre Version auf dem Stick und auf dem
  CIC. App druecken und Installieren / Aktualisieren / Deinstallieren waehlen
  oder "Alle installieren / aktualisieren", dann "Ausfuehren" und bestaetigen.
  Vorher wird ein Backup auf den Stick gelegt, der Fortschritt wird angezeigt.
- Installiert wird nur nach /mnt/hbdebug/cicapps auf der Festplatte des CIC.
  Updates behalten deine Daten. Danach genuegt der kleine Start-Stick.

Weitere Sticks
- Start-Stick: startet die auf dem CIC installierten Apps.
- Deinstallations-Stick: entfernt CIC Apps samt Daten vom CIC.
- Notfall-Stick: gibt Bildschirm und Drehknopf an das BMW-Menue zurueck und
  hebt die Absturzsperre auf. Nutzen, wenn CIC Apps sichtbar bleibt.
- Test-Stick: 90 Sekunden Datenaufzeichnung nach den Pruefungen. Nicht fahren.
  Bei BMW-Vorrang oder unklarem Status ggf. ohne Bild und Abschlussmeldung.
  Nicht am Knopf drehen. Kein Gangwechsel erforderlich. USB-Schreibvorgaenge
  abwarten. Die Analysedauer ist wegen der Flash-Kopie deutlich laenger.

Wenn etwas nicht klappt
- Nichts passiert: Stick vor dem vollstaendigen CIC-Start eingesteckt, falscher
  USB-Anschluss, nicht FAT32/MBR oder die Dateien liegen nicht in der Wurzel.
- Bild haengt: Stick abziehen, dann Notfall-Stick. Notfalls CIC neu starten
  (Ein/Aus-Taste am Radio etwa 30 s gedrueckt halten).
- Protokolle zur Fehlersuche stehen auf dem Stick in CICAPPS/LOG.

Unabhaengiges Hobbyprojekt, keine Verbindung zu BMW. Nutzung auf eigene Gefahr.
https://namelsmissing.github.io/cic-apps/
