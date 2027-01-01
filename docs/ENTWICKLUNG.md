[Überblick](../README.md) · **Entwicklung**

# Entwicklung: Branches und Firmware

| Branch | Zweck | Firmware |
|---|---|---|
| `main` | freigegebener Stand | Artefakt des CI-Laufs auf `main` |
| `dev` | Stand zum Ausprobieren auf dem Display | Artefakt des CI-Laufs auf `dev` |
| `feat/...`, `fix/...` | eine einzelne Änderung | wird beim Pull Request gebaut und geprüft |

## Ablauf

1. Von `dev` einen Branch abzweigen: `git checkout dev && git pull && git checkout -b feat/name`.
2. Pull Request **nach `dev`** (nicht nach `main`). Die CI muss grün sein.
3. Nach dem Merge baut GitHub den Stand `dev`. Das Artefakt `doorbell-display-esp32s3-lcd5` aus dem CI-Lauf laden und auf dem Display ausprobieren.
4. Passt alles, Pull Request **`dev` → `main`**, als **Merge-Commit** (kein Squash, sonst laufen die Branches auseinander).

Kleinigkeiten wie ein Tippfehler dürfen direkt als Pull Request nach `main`; danach `dev` mit `main` abgleichen (`git checkout dev && git merge main`).

## Aufspielen, ohne die Einrichtung zu löschen

Die CI liefert eine zusammengefasste Datei ab Adresse 0x0. Wer sie so flasht, verliert die WLAN-Einrichtung. Für ein Update nur den Teil ab 0x10000 schreiben:

```bash
dd if=doorbell-display-esp32s3-lcd5.bin of=app.bin bs=65536 skip=1
esptool.py --chip esp32s3 -p /dev/cu.usbmodemXXXX -b 921600 write_flash -z 0x10000 app.bin
```

Das setzt voraus, dass sich Bootloader und Partitionstabelle nicht geändert haben.

## Aufräumen

Gemergte Feature-Branches löscht der Workflow `branches.yml` auf GitHub. `main` und `dev` bleiben immer stehen.
