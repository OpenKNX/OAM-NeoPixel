# Farbsteuerung und Dimmen

Segmenthelligkeit skaliert alle Kanäle. HSV Value steuert ausschließlich RGB. Native Weißhelligkeit behält WW/CW-Verhältnis und Kelvin-Ziel; unabhängiges WW/CW setzt das explizite Kelvin-Ziel zurück.

Die Option „RGB/HSV löscht Weißkanäle“ gilt für absolute und relative RGB-/HSV-Befehle. Stop-Telegramme löschen nichts. RGBW folgt seiner Gültigkeitsmaske; Studio-RGB behält die Weißkanäle.

Dimmzeit: Sekunden für 0–100 %, Standard 3, gültig 1–60. Verlorener Stop: Sicherheitsende nach Dimmzeit + 2 Sekunden. RGB relativ benötigt DPT 254.600, RGBW relativ DPT 252.600. H/S/V verwenden einzelne Steuer- und Statusobjekte; kombinierte Legacy-HSV-Objekte sind ab Dev 3.15 / Release 1.13 entfernt.

CCT-Prozent: 0 % = warm, 100 % = kalt. Kelvin 0 kennzeichnet unbekannte CCT; dann wird kein neuer Prozentwert gesendet. Der Prozent-Lesewert behält den letzten gültigen Sollwert. Ein nichtleerer nativer Weißmix liefert einen logischen Sollwert, keine optische Messung. HCL-Status ist getrennt.

Nach Wechsel auf Dev 3.14 / Release 1.12: passende Firmware und vollständiger ETS-Applikationsdownload, Gruppenadressen und Sender-DPTs prüfen und gegebenenfalls neu verknüpfen.

Ab Dev 3.15 / Release 1.13: KOs je Segment nach Funktion sortiert, 70 Plätze mit acht deaktivierten Reserven. Segmentbasis 600 + 70 × (Segmentnummer − 1); Lichtmanager ab 2000, Eingänge/Taster ab 2400. Passende Firmware und vollständiger ETS-Download erforderlich.
