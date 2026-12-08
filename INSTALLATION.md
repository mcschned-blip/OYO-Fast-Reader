# OYO FastReader v7.8 für OYO 1

Das Paket enthält ein vollständiges SD-Update für den OYO 1 mit dem
Geräteprofil `SG060B00S01014OYOWG` aus dem geprüften v7.6-Archiv. Es startet
FastReader als reguläre Oberfläche. Die Installation und die sichtbare
Bedienung am echten OYO 1 stehen zur Abnahme aus.

## Start und Rückfall

| Startbedingung | Oberfläche |
| --- | --- |
| Regulärer Start | FastReader. Bücher auf der optionalen SD-Karte sind lesbar. Lesepositionen landen in der internen Ablage. |
| Leere Datei `OYO_SAFE_MODE` im Hauptverzeichnis einer lesbaren SD-Karte | Original-QBookApp im Safe Mode. Nach Entfernen der Datei und einem Neustart startet FastReader wieder. |
| Leere Datei `OYO_TOUCH_TEST` | QEngineer. Dieser Diagnosemodus hat Vorrang, falls beide Marker auf der Karte liegen. |
| Leere Datei `OYO_NATIVE_TEST_77` | Einmaliger 25-Sekunden-Test mit Logdatei und anschließender Rückkehr zu QBookApp. |
| FastReader beendet sich, meldet einen Fehler oder findet den Qisda-Touchscreen nicht | Der Starter ruft QBookApp auf. **HOME** im Bücherregal beendet FastReader und führt ebenfalls dorthin. |

Für den normalen FastReader-Betrieb endet die Startfrist nach dem ersten
angenommenen Displayaufruf. Weitere Displayaktualisierungen haben ihre
eigene Frist. Die Eingabeschleife beim Lesen läuft ohne Zeitlimit.

## SD-Update nach der Geräteabnahme

1. Bücher und Einstellungen sichern. Eine separat aufbewahrte, für den
   eigenen OYO 1 bereits erprobte Recovery bereithalten. Das bereitgestellte
   v7.6-Archiv ist die unverändert aufbewahrte Ausgangsbasis.
2. Den Akku laden. `OYO-FastReader-v78-Firmware.zip` auf dem Rechner
   entpacken. Den enthaltenen Ordner `qdutil` ins Hauptverzeichnis einer
   FAT32-SD-Karte kopieren. Der Pfad auf der Karte lautet dann
   `qdutil/upfw/rootfs.tar`.
3. OYO ausschalten. Beim Einschalten beide Blättertasten halten, bis der
   OS-Update-Modus erscheint. Dies ist die in der v7.6-Anleitung für
   dieses Gerät dokumentierte Startkombination. Den Updatevorgang
   vollständig abwarten.
4. Nach dem Update regulär starten. FastReader muss das Bücherregal
   sichtbar zeichnen. Ein Buch antippen und beide Blättertasten prüfen.
   Falls die Oberfläche nicht nutzbar ist, mit `OYO_SAFE_MODE` auf der
   SD-Karte regulär neu starten. Falls das Betriebssystem selbst nicht
   startet, den zuvor erprobten Recovery-Weg verwenden.

## Änderungen gegenüber dem Gerätetest v7.7

- Die reguläre Startkette startet FastReader ohne SD-Testmarker. QBookApp
  und QEngineer bleiben im Image und verwenden die vorhandenen
  Hersteller-Startpfade.
- Der Firmwaremodus wartet beim Start kurz auf das erkannte
  `TouchScreen Of IIC Type`-Gerät. Fehlt es weiterhin, übernimmt QBookApp.
  FastReader verwendet die bereits gedrehten Hochformat-Pixel statt des
  vom Treiber gemeldeten 0–4095-Bereichs. Eine vorhandene gültige
  `/etc/pointercal` wird wie bei der bisherigen Implementierung verwendet.
- Ein evdev-Leseblock darf ein einziges Ereignis oder mehrere enthalten.
  Sowohl die reguläre Eingabeschleife als auch die Diagnose prüfen nun
  die Größe des 16-Byte-Ereignisses. v7.7 prüfte irrtümlich gegen die Größe
  des 512-Byte-Lesepuffers und konnte gültige Taps und Tastenereignisse
  abbrechen.
- Die reproduzierbare Update-Erstellung tauscht genau drei Dateien im
  Rootfs aus. U-Boot, beide Linux-Kernel, Update-Ramdisk, Post-Update-Hook,
  QBookApp und QEngineer stammen bytegleich aus dem hochgeladenen v7.6-ZIP.

EPUB-Spine, Kapitelübersicht, TXT, Leseposition, 5-px-Ränder, Hochformat
und die sechs Tinos-Schriftgrößen sind enthalten. Die EPUB- und
Layoutgrenzen stehen im bisherigen Prüfbericht.

## Nachweis und Reproduktion

Die Linux-Tests prüfen die normale Eingabeschleife mit kurzen Touch- und
Tastenblöcken, die Touch-Erkennung und den Rückfall. Dazu kommen die
bisherigen EPUB-, Buchpositions- und Layout-Tests sowie die emulierten
Hersteller-Schnittstellen. Der ARM-Build und das Update-Archiv sind
bytegleich wiederholbar.

```sh
sh tests/run_test_linux.sh
docker build --platform linux/amd64 -t oyo-arm-toolchain .
docker run --rm --user "$(id -u):$(id -g)" -v "$PWD:/src" oyo-arm-toolchain
python3 tools/build_oyo_update.py /pfad/OYO_v76_Firmware.zip \
    oyo-fastreader-arm /pfad/OYO-FastReader-v78-Firmware.zip
```

Der spätere Gerätetest muss den sichtbaren Start und Bildwechsel,
Touch-Zonen und Tasten sowie den Rückfall zu QBookApp bestätigen.
