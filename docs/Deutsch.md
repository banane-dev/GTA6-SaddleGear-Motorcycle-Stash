# SaddleGear · Motorradtaschen und Outfits für GTA VI

[**Version 1.0.1 herunterladen (ZIP)**](https://github.com/banane-dev/GTA6-SaddleGear-Motorcycle-Stash/releases/download/v1.0.1/SaddleGear-1.0.1-VODKA.zip) · [Nur ASI](https://github.com/banane-dev/GTA6-SaddleGear-Motorcycle-Stash/releases/download/v1.0.1/SaddleGear.asi) · [Versionshinweise](https://github.com/banane-dev/GTA6-SaddleGear-Motorcycle-Stash/releases/tag/v1.0.1)

[Einstellungen](#einstellungen) · [English](../README.md) · [Français](Francais.md) · [Illustrierte Bedienung](../assets/SaddleGear-Guide.jpg)

![Motorradtasche mit Abholoption für 2.000 $ und Markierung am geparkten Motorrad](../assets/SaddleGear-Cover.jpg)

**Verstaue Bargeld und gemischte Beute im Story-Modus von GTA 6 auf dem Motorrad.** Du startest mit zwei Taschenplätzen und kannst den Stauraum auf bis zu zehn Plätze erweitern. An deinem registrierten Motorrad kannst du außerdem über das gewohnte Ausrüstungsrad das Outfit wechseln. Ein Taschensymbol zeigt auf der Karte und in Scooter Bros, wo noch Beute liegt.

## Installation

**GTA VI Story-Modus 1.0.2.1** für Windows x64 (Build 1794606036). Nur Einzelspieler. Verwende genau eine ViceHook-Variante.

1. Lege einen separaten Spielstand an. Leere die Taschen anderer Motorradmods. Schließe das Spiel, deaktiviere diese Mods einschließlich BikeStash und entpacke die ZIP-Datei.
2. Kopiere `SaddleGear.asi`, `SaddleGear.ini` und `Localization\SaddleGear` zusammen in **einen** Ordner.
   - **VISE mit ViceHook-Brücke** — nutze `plugins` neben der EXE des Runners. Das gilt auch für VODKA Continued mit VISE. Bei LarpMoreBetter ist es meist `bin\plugins`.
   - **Eigenständiges ViceHook** bei VODKA, larp oder einem kompatiblen Runner — aktiviere native Mods und nutze den aktiven `mods`-Ordner mit `ViceHook.dll`.
3. Behalte beim Update deine INI. Führe die Localization-Ordner zusammen. Starte das Spiel neu und lade den Story-Modus. Stell dich im freien Spiel hinter dein geparktes Motorrad und achte auf den Taschenhinweis. AutoStash ist optional.

**Ladefehler 1114 oder 126?** Prüfe, ob der gewählte Loader ViceHook bereitstellt und die ASI nur einmal installiert ist. Prüfe nach dem Neustart `Vise.log` bei VISE oder `ViceHook.log` bei eigenständigem ViceHook.

Sichere `SaddleGear.bags` mit deinen Spielständen. Bei älteren Installationen kann sie neben `ViceHook.dll` liegen. Leere Motorräder vor der Deinstallation oder einer Platzreduzierung, nicht registrierte auch vor dem Verlassen oder Neuladen. Bei zwei Lagerdateien lässt die Mod beide unverändert. Sichere beide und belasse nur die zum Spielstand passende Datei in den aktiven Ordnern.

Die **einzelne ASI** ist mit der Datei im ZIP identisch und enthält deutsche und englische Warntexte. Beim ersten unterstützten Start legt sie eine fehlende `SaddleGear.ini` an. Zum Aktualisieren kannst du bei beendetem Spiel nur die ASI ersetzen. Behalte deine INI, Übersetzungen und die Taschendatei.

## Bedienung

Stell das Motorrad draußen ab, steig ab und stell dich direkt hinter das Heck. Der Fahrersitz muss frei bleiben. Folge den eingeblendeten Tasten. Die Tabelle zeigt die Xbox-Standardbelegung.

| Aktion | Bedienung |
| --- | --- |
| Tasche verstauen | Geh mit der Tasche ans Heck und drücke **X**, sobald das Spiel die Aktion anbietet. |
| Inhalt prüfen oder Tasche entnehmen | Drücke **X**, wenn die Aktion angeboten wird. Wähle in der Liste die Tasche aus. Mit **A** nimmst du sie, mit **B** gehst du zurück. |
| Outfit wechseln | Halte an deinem **registrierten** Motorrad **LB** und wechsle mit **RB** zu den Gegenständen. Wähle unten rechts den Kleiderbügel. Mit **LT** oder **RT** blätterst du durch die Outfits. |

Speichere die gewünschten Outfits vorher am Kleiderschrank für die Nutzung im Fahrzeug. Hüte, Masken und Brillen haben eigene Plätze. Das Rad funktioniert auch bei leerem Motorrad. Wenn du dann keine Tasche trägst, erscheint unter Umständen nur die Ausrüstungsoption.

## Aufnahmen aus dem Spiel

| [Tasche am Heck](../assets/screenshots/SaddleGear-Stash-Bag.jpg) | [Taschenauswahl](../assets/screenshots/SaddleGear-Bag-List.jpg) | [Motorrad mit Symbol](../assets/screenshots/SaddleGear-Bike-Marker.jpg) |
| --- | --- | --- |
| ![Tasche mit 2.000 $ in markierten Scheinen](../assets/screenshots/SaddleGear-Stash-Bag.jpg) | ![Ausgewählte Tasche mit 540 $ Schmuck und 2.000 $ in markierten Scheinen](../assets/screenshots/SaddleGear-Bag-List.jpg) | ![Türkises Motorrad- und Taschensymbol über dem Motorrad](../assets/screenshots/SaddleGear-Bike-Marker.jpg) |

Der Balken zeigt den Füllstand einer einzelnen Tasche. Die zweite Aufnahme zeigt eine Tasche mit 2.540 $ und einen weiteren Eintrag mit 0 $. Aus dem Geldwert allein lässt sich der Inhalt des zweiten Eintrags nicht ableiten.

## Einstellungen

Beende das Spiel, bearbeite [`SaddleGear.ini`](../src/SaddleGear.ini) im Abschnitt `[SaddleGear]` und starte das Spiel vollständig neu. Die Startmeldung in `Vise.log` oder `ViceHook.log` zeigt die gewählte Platzanzahl. Für Schalter steht `1` für ein und `0` für aus. Fehlerhafte oder fehlende Zahlenwerte fallen einzeln auf den Standard zurück.

| Einstellung | Standard | Wirkung |
| --- | --- | --- |
| `StashSize` | `2` | **2, 4, 6, 8 oder 10** Taschenplätze pro Motorrad. Die Kapazität jeder einzelnen Tasche bleibt gleich. |
| `AutoPack` | `1` | Passende Beute auf demselben Motorrad automatisch zusammenpacken. |
| `PackDelayMs` | `1500` | Wartezeit bei unverändertem Inventar vor dem Umpacken oder Aufräumen. 500 bis 10.000 Millisekunden. |
| `RemoveEmptyBags` | `1` | Nachweislich leere Taschen entfernen, auch bei abgeschaltetem Umpacken. |
| `ShowBags` | `1` | Bis zu zwei Taschen am Heck anzeigen. Ausblenden lässt den Stauraum unverändert. |
| `ItemsWheel` | `1` | Gegenstände im LB-Rad am eigenen Motorrad freischalten. |
| `ShowBagIcons` | `1` | Taschensymbol am Motorradmarker und in Scooter Bros anzeigen. |
| `ShowStashValue` | `1` | Maximalen Beutewert auf der Pausenkarte anzeigen. |
| `KeepParked` | `1` | Bis zu vier beladene fremde Motorräder vorübergehend in der Spielwelt halten. |
| `Language` | `Auto` | Spielsprache für fünf Warnungen übernehmen. `de` wählt Deutsch. Das ZIP enthält 18 Sprachen. Die Inventartexte steuert das Spiel. |

Für **sechs Plätze ohne automatisches Umpacken** änderst du die vorhandenen Zeilen auf `StashSize=6` und `AutoPack=0`. Mit `RemoveEmptyBags=0` schaltest du zusätzlich das Entfernen leerer Taschen durch SaddleGear ab. AutoStash hat eigene Einstellungen.

> [!IMPORTANT]
> **Vor dem Verkleinern** Spielstände und `SaddleGear.bags` sichern und die betroffenen registrierten Motorräder in jedem Spielstand leeren. Liegt eine gespeicherte Tasche auf einem höheren Platz, behält SaddleGear die Daten und sperrt den Zugriff auf diesen Stauraum. Setze `StashSize=10`, starte vollständig neu, lade den passenden Spielstand und entnimm die Taschen. Danach kannst du die Größe wieder reduzieren.

## Taschen, Symbole und Speicherung

- **Automatisches Umpacken** beginnt nach ein paar Sekunden am Heck oder während der Fahrt. Die Mod packt ganze Einheiten aus weniger gefüllten in vollere Taschen, soweit Platz und Stapelgrenzen es zulassen. Der Rest bleibt in der jeweiligen Tasche. Wenn das Spiel eine leere Tasche nicht entfernen kann, bleibt der Platz belegt.
- **Sichtbares Gepäck** ist selbst bei zehn Plätzen auf zwei Taschen am Heck begrenzt. Sitzt jemand hinten, rücken die Taschen nach hinten. Das Laden der Modelle kann kurz dauern. Maßgeblich ist der Inhalt im Inventar.
- **Registrierte Motorräder** zeigen bei Beladung ein Taschensymbol am vorhandenen Kartenmarker und im passenden Eintrag der Handy-App Scooter Bros. Nach dem Leeren kehrt das vorherige Symbol zurück. Uneindeutige Marker und Hinweise zu Reparatur oder Beschlagnahmung bleiben erhalten.
- **Maximaler Beutewert** erscheint beim Auswählen des eigenen Motorrads auf der Pausenkarte. Die Summe verwendet für jeden Gegenstand in allen Taschen das höchste gelistete Bargeldangebot. Ein einzelner Käufer kann weniger zahlen. Bei null, unklarer Zuordnung, vollem Anzeigespeicher oder vorrangigen Spielhinweisen kann die Zeile fehlen.
- **Sichere `SaddleGear.bags` zusammen mit deinen Spielständen.** Die Mod gleicht Fahrzeug, Inventar und Spielzeit ab. Warte nach Änderungen ein paar Sekunden mit dem Speichern. Bei einem älteren Spielstand oder geändertem Inventar kann die Zuordnung scheitern.
- **Nicht registrierte Motorräder** behalten Taschen nur in der aktuellen Spielwelt. Bis zu vier beladene Maschinen können vorübergehend erhalten bleiben. Leere sie vor dem Weggehen, Einlagern oder Neuladen. Bei Zerstörung kann die Beute verloren gehen.

> [!IMPORTANT]
> Prüfe bei einer Warnung alle Plätze und `Vise.log` oder `ViceHook.log`, bevor du speicherst. Bei einem unbestätigten Transfer stoppt das automatische Umpacken. Es gibt weder einen automatischen zweiten Versuch noch eine Rückabwicklung. Lade während eines Transfers keine Plugins neu.

Die Mod führt Inventaraktionen im Spiel aus und schreibt ihre eigene Taschendatei. Vom Spiel gespeicherte Änderungen können bestehen bleiben. Nimm die Taschen vor dem Verkauf des Inhalts heraus.

## Kompatibilität und Grenzen

- **AutoStash** ist optional. Unterstützt es `AutoStashReserveBikeV1`, reserviert SaddleGear das Motorradinventar auch beim Aufsteigen. Behalte die ursprünglichen ASI-Dateinamen. Bei älteren Versionen solltest du mit dem Aufsteigen warten, bis das Umpacken beendet ist.
- Es gibt [19 Modellprofile](../src/fit.hpp) und eine Standardposition für weitere geeignete Motorräder. Anbauten, Auspuff oder Koffer können die Taschen überlappen. Fahrräder, elektrische Tretroller, Elektromobile und Rollstühle sind ausgenommen.

## Probleme und Deinstallation

Fehlt eine Aktion, prüfe Spielversion, Startmeldung, Standort und andere Motorrad-Mods. Für das Ausrüstungsrad und das Symbol brauchst du ein registriertes Motorrad. Die Karte und die App können verzögert reagieren. Bei einem Konflikt können einzelne Anzeigen ausfallen, während die Taschen weiter funktionieren.

Zur **Deinstallation** zuerst die Motorräder leeren, Transfers abwarten, manuell speichern und das Spiel beenden. Entferne `SaddleGear.asi`, `SaddleGear.ini` und ausschließlich den Unterordner `Localization\SaddleGear`. Behalte die Sicherung von `SaddleGear.bags`, bis du das Inventar kontrolliert hast.

## Bilder und Quellen

Titelbild und Anleitung kombinieren Spielaufnahmen mit KI-generierten Symbolen.

SaddleGear von **banane-dev** basiert auf [BikeStash 0.14.0 von matstar862](https://github.com/matstar862/BikeStash/tree/466b7775b06b8b43fdefec98471229b82e195517). [Quellen und Hinweise](../NOTICES.txt) · [BikeStash-Lizenzen](../BIKESTASH-LICENSES.txt) · [MinHook-Lizenz](../vendor/minhook/LICENSE.txt)
