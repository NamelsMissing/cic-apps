# Prompt für ChatGPT Codex (CIC-Build)

**Noch nicht nutzbar**: Es gibt noch kein GitHub-Repo, und Codex braucht ein QNX-6.3.0-SP3-SDK, das es nicht
selbst beschaffen darf. Sobald beides geklärt ist, diesen Text verwenden (Platzhalter ersetzen):

```
Repository: NamelsMissing/<REPO>, Branch main. Nicht auf andere Branches pushen, keine Workflows auslösen.
Ziel: CIC-Programme bauen und ein Stick-ZIP als Release hochladen.
1. QNX Momentics 6.3.0 SP3 liegt unter <PFAD_ZUM_SDK> (nicht ins Repo kopieren). Setze QNX_HOST/QNX_TARGET.
2. python3 tools/build_cic.py --out build/cic
3. python3 tools/stick_build.py --bin build/cic --out build/cicapps-$(cat stick/VERSION).zip --apps all
   python3 tools/stick_build.py --bin build/cic --out build/cicapps-$(cat stick/VERSION)-test-machbarkeit.zip --probe
4. python3 tools/stick_check.py für beide ZIPs. Bei Fehler: abbrechen.
5. Release "stick-$(cat stick/VERSION)" anlegen, beide ZIPs und build/cic/build-info.json anhängen.
6. Antwort: Release-Link, SHA-256 der ZIPs, Größe, oder bei Fehler den vollständigen Fehlerlog.
Keine BMW-/QNX-Dateien, Schlüssel oder Logs committen.
```
