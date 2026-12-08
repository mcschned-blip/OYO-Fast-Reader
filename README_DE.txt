OYO 1 FastReader v7.6 – experimentelle Firmware (08.12.2026)

WICHTIG: Vollständig funktionierende native Bedienoberfläche ist auf echter
Hardware NICHT nachgewiesen. Das Flashen kann den OYO beschädigen. Sichere
Bücher und Einstellungen und halte eine nachweislich funktionierende
Firmware für eine Wiederherstellung bereit. Nach Möglichkeit erst mit
Zugriff auf serielle Konsole und Recovery testen.

BEHOBEN / GEÄNDERT
- Der originale QBookApp-Touchpfad bleibt unangetastet und läuft
  bei jedem Normalstart im zuvor getesteten Sicherheitsmodus.
- Native Touchverarbeitung unterstützt BTN_TOUCH, BTN_LEFT,
  ABS_PRESSURE, ABS_MT_TRACKING_ID und ein SYN_REPORT-Fallback.
  Rohereignisse werden für die ersten 160 Ereignisse protokolliert.
- Displayupdate ioctl(fd, 0xFF02, [mode,x,y,w,h]) implementiert,
  direkt aus dem beigefügten Original-QBookApp-Binärprogramm
  rekonstruiert (QBookScreen::updatePanel, ARM 0x2a88ac..0x2a88cc).
  Für 600x800/16bpp/stride=1200 wird Mode 0 mit x=0,y=0,w=600,h=800 verwendet.
- Einmaliger, auf 25 Sekunden begrenzter Teststart; danach automatische
  Rückkehr zu QBookApp. Keine automatische Anzeige des nativen Readers.
- Kernel, Original-QBookApp, Touch-Herstellerwerkzeuge und QEngineer
  gegenüber v7.5 unverändert. Drei Dateien im rootfs.tar ersetzt.

INSTALLATION
1. Bücher sichern. KEIN Update durchführen, wenn eine funktionierende
   Recovery-Firmware oder zuverlässige Wiederherstellungsmöglichkeit fehlt.
2. ZIP entpacken; der Ordner qdutil muss direkt im Hauptverzeichnis einer
   FAT32-formatierten SD-Karte liegen.
3. OYO vollständig ausschalten; die beiden Blättertasten beim Einschalten
   gedrückt halten, bis der OS-Update-Modus erscheint.
4. Erst normal starten. Ohne Testmarker erscheint QBookApp mit dem
   funktionierenden Touch-Sicherheitsmodus.
5. Falls Du den eigenen Reader versuchsweise starten willst: SD-Test-ZIP
   entpacken und NUR OYO_NATIVE_TEST_76 in das SD-Hauptverzeichnis kopieren.
   OYO_SAFE_MODE und OYO_TOUCH_TEST müssen vorher entfernt werden.
6. Normal neu starten. Der Reader startet maximal 25 Sekunden und kehrt
   dann zu QBookApp zurück. Die Testdatei wird umbenannt in
   OYO_NATIVE_USED_76. Prüfe danach OYO_NATIVE_LOG.TXT auf der SD.
7. Wenn das Bild während des 25-Sekunden-Tests unverändert bleibt,
   ist das ein Hinweis, dass auch 0xFF02 noch nicht genügt. Keinen weiteren
   Flashversuch allein deswegen durchführen.

GRENZEN DER TESTS
- C-ARM-Programm für ARMv5TE kompiliert; EPUB- und beschädigte-EPUB-Tests
  auf einem PC bestanden; Shell-/Archiv- und Rückfalltests bestanden.
- Auf dem OYO selbst NICHT getestet: Display-Refresh, native Touch-Eingaben,
  Boot-/Updateprozedur, Langzeitstabilität, Leistungsgewinn.
- Proprietäre Displaymode-Bedeutung von 0 nicht vollständig dokumentiert.
- Der zuvor beobachtete Touch-Ausfall im nativen Test wird erst durch
  OYO_NATIVE_LOG.TXT mit tatsächlichen Eingaberohdaten weiter eingrenzbar.
