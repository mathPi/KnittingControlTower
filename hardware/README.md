# Hardware

- **KiCad 10.0** pour tous les projets.
- `main-board/` : carte principale. `lib/` : symboles, empreintes et modèles 3D du projet.
- Règles complètes : section « Hardware » de [AGENTS.md](../AGENTS.md). Choix techniques : [ADR 0003](../docs/decisions/0003-carte-principale-usb-tmc2300.md).

> **Ne pas lancer la fabrication avant les essais J1.2 et J1.3** sur plaque d'essai (clignotement du laser, écho réel). Ils peuvent changer l'étage de réception.

## Carte principale, rev-A

| | |
|---|---|
| Dimensions | **20 x 29,5 mm**, et 34,5 mm avec l'antenne qui dépasse en haut |
| Épaisseur | circuit de 1,6 mm, environ 8 mm avec les composants (à confirmer) |
| Couches | 4 : signaux et masse, masse, 3,3 V / 5 V, signaux et masse |
| Fixation | 2 vis M2 de part et d'autre de l'USB, à 15,8 mm d'entraxe et 2,4 mm du bord bas |
| Alimentation | USB-C 5 V, chargeur de 1 A minimum |
| Fabrication | piste 0,12 mm, isolation 0,10 mm, via 0,45 / 0,30 mm |

**Face avant** : ESP32-S3-MINI-1, boutons -1, +1 et FAIT, LED, USB-C, points de test.
**Face arrière** : pilote moteur, réception de l'écho, commande du laser, régulateur, connecteurs.

### Connecteurs (JST SH, pas de 1 mm)

Chaque connecteur a un nombre de broches différent : impossible de les intervertir. La broche 1 est repérée par un triangle.

| Broche | J2 MOTEUR (4) | J3 TÊTE (5) | J4 EXTENSION (6) |
|---|---|---|---|
| 1 | B2 (bleu) | laser + | GND |
| 2 | B1 (rouge) | laser - | 3,3 V |
| 3 | A1 (noir) | 3,3 V filtré (OPT101) | SDA |
| 4 | A2 (vert) | sortie OPT101 | SCL |
| 5 | | GND | microrupteur d'origine |
| 6 | | | pédale |

Les couleurs sont celles annoncées par un revendeur du moteur 14HR05-0504S : à vérifier à l'ohmmètre (17 ohms entre les deux fils d'une même phase). Le microrupteur et la pédale se câblent entre leur broche et GND.

### Mise en service

- Points de test : **SIG** (écho amplifié x11, pour l'oscilloscope) et **EN** (reset).
- Mode programmation forcé : maintenir **FAIT** en branchant l'USB.
- Courant moteur : R4 et R5 (0,68 ohm) donnent 0,32 A RMS à pleine échelle. Régler `IRUN` vers 17 par UART pour rester sous la limite des 5 V.
- Broches : [board_pins.h](../firmware/include/board_pins.h).

### Contraintes pour le boîtier

- L'antenne (5 mm en haut) doit rester loin du métal : moteur, mât, vis.
- Les câbles sortent sur les côtés : J3 et J4 d'un côté, J2 de l'autre.

### Fabrication

`main-board/production/rev-A/` : Gerbers et perçages (`gerbers.zip`), nomenclature avec références LCSC (`bom.csv`), positions (`positions.csv`), schéma PDF. Avant de commander, contrôler l'orientation des composants dans l'aperçu du fabricant : ses conventions de rotation diffèrent parfois de celles de KiCad.
