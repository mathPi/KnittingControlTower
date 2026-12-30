# Plan — Knitting Control Tower

## Décisions de cadrage (2026-12-13)

| Sujet | Décision |
|-------|----------|
| Machine | Système **générique**, adaptable à plusieurs marques (rien de spécifique à un modèle dans le cœur). Une machine de référence sert aux tests. |
| Suivi V1 | **Rangs + sens** du chariot (détection aux deux extrémités du lit). Pas de position continue en V1. |
| Écran | **TFT couleur tactile**. |
| Patrons | Chargés via une **interface web Wi-Fi** servie par l'ESP32. |

## Choix techniques proposés (à valider)

- **MCU : ESP32-S3** (ex. module ESP32-S3-WROOM-1 N16R8) : USB natif pour flasher/débugger, PSRAM pour les tampons d'écran, Wi-Fi.
- **Écran** : TFT 3,5" 480×320 (ST7796 ou ILI9488) avec **tactile capacitif** (FT6236, I²C). Bibliothèque **LVGL** pour l'interface, LovyanGFX comme pilote.
- **Détection du chariot** : 2 **capteurs à effet Hall** à sortie open-drain et mesure **continue**, alimentés en 3,3 V (ex. DRV5033 ou DRV5023), un à chaque extrémité du lit, + un **aimant** fixé au chariot. Le sens se déduit de l'ordre des déclenchements. Générique : les capteurs se fixent par pince/adhésif, et la position est réglable.
  - À éviter : DRV5032 (basse consommation, échantillonne à ~5–20 Hz : risque de rater un chariot rapide) et A3144 (alimentation 4,5 V minimum, en fin de vie).
  - **Pas de carte capteur dédiée en V1** : chaque capteur est relié directement par un câble 3 fils (VCC, GND, OUT) à la carte principale, avec un condensateur de découplage 100 nF soudé sur ses pattes, sous gaine thermo, dans un support imprimé en 3D. Pull-up, résistance série, filtrage RC et TVS sont sur la carte principale. Une carte capteur (LED témoin, connecteur, plusieurs capteurs pour la position) reste une piste pour plus tard.
  - Alternative à évaluer en phase 1 : capteur optique réflectif (pas d'aimant à poser).
  - Alternative à évaluer en phase 1 : **capteurs au centre du lit**, intégrés à la carte principale (comme le compte-rangs d'origine des machines) : 2 capteurs Hall espacés de 2–3 cm donnent le sens, chaque passage compte un rang, et il n'y a aucun câble. Limites : le boîtier doit rester à 1–2 cm de l'aimant (emplacement de l'écran imposé), sa fixation dépend de la machine, et le chariot peut ne pas passer au centre quand on tricote une pièce étroite décalée sur un côté.
- **Stockage** : NVS pour l'état courant (rang, patron actif), LittleFS pour les fichiers de patrons.
- **Web** : ESPAsyncWebServer, mode point d'accès au premier démarrage puis connexion au Wi-Fi de la maison.

## Phases

### Phase 0 — Fondations du dépôt
- [x] Arborescence `firmware/`, `hardware/`, `docs/decisions/`, `.gitignore` (PlatformIO + KiCad).
- [x] Projet PlatformIO : environnement `esp32s3` + environnement `native` pour les tests.
- [x] `.clang-format`, `board_pins.h`, `secrets.example.h`.
- [x] CI GitHub Actions : compilation firmware + tests natifs.
- [x] ADR 0001 : ESP32-S3 + Arduino + PlatformIO.

**Livrable** : `pio run` et `pio test -e native` passent en local et en CI.

### Phase 1 — Prototype sur table (sans PCB)
- [ ] Devkit ESP32-S3 + écran tactile 3,5" + 2 modules Hall du commerce sur breadboard.
- [ ] Afficher « Hello » via LVGL, lire le tactile.
- [ ] Lire les capteurs Hall en interruption, logger les passages sur la console série.
- [ ] Essai réel sur la machine : position des capteurs, distance aimant, faux déclenchements, vitesse du chariot, longueur de câble.
- [ ] Comparer capteurs aux extrémités (sur câble) et capteurs au centre (sur la carte principale).
- [ ] ADR 0002 : méthode de détection retenue (Hall vs optique, extrémités vs centre).

**Livrable** : un journal fiable des passages du chariot sur une vraie séance de tricot.

### Phase 2 — Cœur du firmware : compteur de rangs
- [ ] Module `tracking` : machine à états (gauche/droite, passage complet = 1 rang, gestion des demi-passages et retours en arrière), **testé en natif**.
- [ ] Module `storage` : sauvegarde du rang à chaque changement, reprise après coupure.
- [ ] UI : écran principal (rang, sens, progression), réglage manuel du rang (+/−, remise à zéro).

**Livrable** : compteur de rangs électronique fiable, utilisable pour tricoter.

### Phase 3 — Patrons et assistance
- [ ] ADR 0003 : format de patron (JSON : métadonnées, nombre de rangs, actions par rang : augmentation, diminution, couleur, tension, note libre ; grille de motif optionnelle).
- [ ] Module `pattern` : parsing, « actions au rang N », prochaines actions, testé en natif.
- [ ] UI : action courante, prochaine action, alerte visuelle (et sonore avec un buzzer) à l'approche d'une action, aperçu de la grille du motif.
- [ ] Interface web : configuration Wi-Fi, téléversement/liste/suppression des patrons, choix du patron actif, état en direct.

**Livrable** : suivre un vrai patron de bout en bout avec alertes.

### Phase 4 — PCB rev-A (KiCad)
- [ ] `main-board` : module ESP32-S3, USB-C (alimentation + programmation), régulateur 3,3 V, connecteur écran, connecteurs capteurs protégés (pull-up, résistance série, filtrage RC, TVS), buzzer, éventuellement RTC. Si l'ADR 0002 retient les capteurs au centre : capteurs Hall directement sur la carte.
- [ ] ERC/DRC, BOM LCSC, fabrication et assemblage JLCPCB.

**Livrable** : cartes rev-A reçues, testées, firmware adapté.

### Phase 5 — Mécanique et intégration
- [ ] Boîtier imprimé en 3D pour la carte principale et l'écran (support orientable).
- [ ] Supports génériques pour capteurs et aimant (pince, adhésif, rail) ; le support du capteur protège aussi la soudure capteur/câble.
- [ ] Câblage capteurs (câble 3 fils, connecteurs détrompés côté carte principale, longueur adaptée à la largeur du lit).

**Livrable** : système complet monté sur la machine de référence.

### Phase 6 — Retours d'usage et rev-B
- [ ] Corrections matérielles, ergonomie de l'UI, mises à jour OTA.
- [ ] Pistes futures : position continue du chariot, compatibilité avec d'autres machines, import d'images pour le jacquard.

## Prochaine étape

Phase 0 terminée. Prochaine étape : commande du matériel de prototypage de la phase 1 (devkit ESP32-S3, écran tactile 3,5", capteurs Hall, aimants).
