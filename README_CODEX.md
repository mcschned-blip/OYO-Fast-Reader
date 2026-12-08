# OYO FastReader – Übergabe an Codex

Ziel: eigenständiger, schneller EPUB/TXT-Reader für OYO 1.

Anforderungen:
- Ausschließlich Hochformat; keine automatische Rotation
- 5 px Seitenrand links und rechts
- Times New Roman, sofern rechtmäßig verfügbar; bisher Tinos als metrisch kompatibler Ersatz
- Schriftgrößen 40, 60, 80, 100, 125, 150 %
- Zeilenhöhe bei 100 % 27 px (halbierter zusätzlicher Abstand)
- EPUB mit Kapitelübersicht, Umbruch, Navigation, gespeicherter Leseposition
- Touchscreen und mechanische Tasten müssen zuverlässig funktionieren
- Original-QBookApp als sichere Rückfalllösung erhalten

Bekannte Hardware-/Softwarebefunde:
- Original-QEngineer: Touch funktioniert. QBookApp mit OYO_SAFE_MODE: Touch funktioniert.
- Native v7.4: laut Protokoll Programmstart, Framebuffer 600x800/16bpp/stride1200, Touchbereich 0..4095, zwei Tastencodes 248 und 243, Framebuffer-Schreibvorgang; sichtbare E-Paper-Aktualisierung fehlte.
- v7.5: Nutzer meldete weiterhin fehlenden Touch.
- v7.6: angeblich rekonstruierter herstellerspezifischer ioctl 0xFF02 integriert, aber Wirkung und Parameter auf echter Hardware NICHT bestätigt.
- v7.6 ist KEINE nachweislich vollständig funktionierende Firmware.

Auftrag an Codex:
1. Vollständige Codeprüfung mit Schwerpunkt Touch-Ereignisse, event device selection, Synchronisation, E-Paper ioctl Parameter, Startskripte und Rückfall.
2. Reproduzierbare Cross-Compilation für tatsächliche OYO-ARM-ABI.
3. Tests: EPUB, Fehlerfälle, Speicher/Bounds, Navigation, Layout und Startup/Timeout.
4. Display-Steuerung anhand originaler Binärdateien und Kernel-Schnittstellen verifizieren, keine geratenen ioctls ausführen.
5. Erst nach realem Gerätetest als funktionierend kennzeichnen. Sichere Wiederherstellbarkeit und Datensicherung dokumentieren.

Dateien:
- Quellcode_und_Tests.zip enthält den v7.6-Stand.
- Anleitung_und_Pruefbericht.txt enthält die letzte dokumentierte Übergabe.
- OYO_NATIVE_LOG.TXT ist das Protokoll des v7.4-Fehlstarts.

Hinweis: Die vollständige 53-MB-Firmware ist NICHT in diesem kleinen Übergabepaket enthalten; separat bereitstellen.
