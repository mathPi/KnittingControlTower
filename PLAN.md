# Plan : boîtier de guidage pour machine à tricoter

- **Statut** : validé le 2026-12-25. Avancement en section 7.
- **Source** : [ChangementDePlan.md](ChangementDePlan.md) (le brief, qui contient le détail des chiffres, des pièces et des liens).
- **Remplace** : [l'ancien plan](docs/archive/plan-v1-hall-tft.md) (capteurs Hall, écran TFT tactile).

## 1. Ce qu'on construit

Un boîtier pincé en haut du mât de tension du fil, qui :

1. **compte les rangs** en détectant au laser le passage d'une étiquette réfléchissante collée sur le chariot ;
2. **montre au laser les aiguilles** où faire une opération manuelle (torsade, diminution, mise en attente).

Premier usage : les torsades d'un pull Aran sur Silver Reed SK840, en simple fonture pour commencer. Rien de propre à cette machine n'entre dans le code : nombre d'aiguilles, pas et numérotation sont des réglages.

### Ce qui change

| Sujet | Ancien plan | Nouveau plan |
|---|---|---|
| Détection du chariot | 2 capteurs Hall et un aimant | laser, photodiode et étiquette à deux bandes |
| Sens | ordre des deux capteurs | ordre des bandes fine et large |
| Emplacement | lit d'aiguilles | haut du mât |
| Aide au tricot | écran TFT tactile (LVGL) | pointage laser et page web ; OLED en option |
| Moteur | aucun | un moteur pas à pas oriente la tête (la machine n'est toujours pas pilotée) |
| Patron | aperçu du motif, alertes | liste d'opérations : rang, aiguilles, type |
| Circuit imprimé | carte KiCad en phase 4 | carte de 20 x 29,5 mm qui intègre tout |
| Alimentation | USB-C | USB-C 5 V seul (le brief prévoyait du 12 V) |

## 2. Architecture

### Matériel

```
        tête mobile (lot 2) ou trépied (lot 1)
   ┌───────────────────────────────────────────┐
   │ laser 650 nm classe 2   photodiode OPT101 │
   └──────▲──────────────────────────┬─────────┘
          │ transistor, 1-2 kHz      │ couplage AC, MCP6002
   ┌──────┴──────────────────────────▼─────────┐
   │                  ESP32                    │──Wi-Fi──▶ page web
   └──────┬──────────────────────────▲─────────┘
          │ TMC2300 (lot 2)          │ 3 boutons, microrupteur
          ▼                          │
     moteur 0,9° ────────────────────┘
```

### Logiciel

| Module | Rôle | Testable sur PC |
|---|---|---|
| `detection` | démodulation synchrone, bandes mesurées à mi-hauteur, décodage de l'étiquette | oui, sur signaux simulés |
| `tracking` | passages → rangs, sens, incohérences, corrections manuelles | oui |
| `pointing` | géométrie aiguille ↔ angle, calibrage, recalage | oui |
| `operations` | liste des opérations, « que faire au rang N » | oui |
| `storage` | sauvegarde du rang, des réglages et du calibrage | en partie |
| `web` | page servie par l'ESP32 | non |
| `safety` | autorisation du laser : plage de la tête, chien de garde | la logique, oui |
| `hal` | laser, ADC, moteur, boutons | non |

Chaîne de comptage : ADC1 → démodulation → bandes → étiquette (sens) → rang.

Géométrie : `x = x0 + H * tan(theta - theta0)`, calibrée en pointant trois aiguilles.

Les pistes hors périmètre (consommation de fil, casse de fil, balance, caméra) pourront s'ajouter comme modules séparés. Rien n'est écrit pour elles maintenant.

### Points à corriger ou à compléter dans le brief

1. **La détection synchrone ne rejette pas les reflets fixes du laser.** Elle rejette la lumière ambiante. Un reflet du laser sur les aiguilles clignote à la même fréquence que l'écho : il faut en tenir compte. J1.1 montre qu'un fond jusqu'à 30 % de l'écho de l'étiquette ne gêne pas ; à mesurer en J1.3.
2. **Le tube noir est à prévoir dès le lot 1**, pas au lot 3. Si la lumière ambiante sature l'OPT101, le couplage alternatif placé après lui n'y change rien. Un filtre rouge est une option.
3. **Débattement d'environ ±40° au lieu de ±37°.** Les pastilles sont au-delà des dernières aiguilles : à 475 mm du centre, il faut déjà 38,4°. Si le mât n'est pas centré sur la fonture, il en faut plus d'un côté.
4. **Un passage peut être manqué pendant que la tête bouge** (recalage, changement d'aiguille). On ne bouge qu'après un passage complet. Deux passages lus dans le même sens signalent un rang manqué.
5. **Le chariot arrêté en bout de rang peut cacher une pastille.** Il faut savoir se recaler sur une seule, ou attendre.
6. **Deux pastilles ne corrigent que deux des trois inconnues.** On garde `H` du calibrage et on corrige `x0` et `theta0`. À vérifier en simulation.
7. **Le chevalement décale la fonture arrière.** Ce décalage devra être un réglage quand la double fonture sera traitée.
8. **Couper le laser en cas de plantage demande du matériel** : le PCB éteint le laser si la broche se fige à l'état haut ou bas. Le PWM peut toutefois continuer seul si le programme se bloque : il faut aussi un chien de garde, testé en J1.2. Celui d'Arduino ne surveille pas la boucle principale : `hal::Laser` arme le sien (250 ms).

## 3. Jalons

Les seuils marqués † sont des propositions à valider.

### Lot 1 : comptage sur trépied (environ 50 €)

| Jalon | Contenu | Test de validation |
|---|---|---|
| **J1.1** Simulation sur PC | `detection` et `tracking` sur signaux simulés : bruit, fond, vitesse variable, demi-tour, étiquette incomplète | 1 000 passages simulés de 0,1 à 1 m/s : 0 erreur de rang ou de sens † |
| **J1.2** Laser modulé | laser, commande du PCB (C11, R8, D1, transistor) et OPT101 sur plaque d'essai | à 1 kHz puis 2 kHz, signal éteint < 10 % du signal allumé † ; laser coupé moins d'une seconde après un blocage volontaire du programme † |
| **J1.3** Écho réel | étiquette à 60 et 75 cm, lumière normale, devant les aiguilles | écart étiquette/fond ≥ 10 fois l'écart-type du bruit †, sans saturation |
| **J1.4** Comptage sur la machine | firmware complet, rang et sens sur la console série | **50 passages = 50 rangs, tous dans le bon sens, à vitesse lente et rapide, sous éclairage normal** |

J1.1 est fait ([résultats et limites](docs/j1.1-simulation-comptage.md)). Il fixe des repères pour J1.3 : écho d'au moins 50 mV en sortie d'OPT101, point laser de 4 mm au plus sur l'étiquette, papillotement de l'éclairage sous 100 mV, et pas de lampe LED qui clignote entre 1 et 2 kHz.

### Lot 2 : pointage (budget à revoir : plus d'alimentation 12 V)

| Jalon | Contenu | Test de validation |
|---|---|---|
| **J2.1** Géométrie sur PC | `pointing` : calibrage à trois aiguilles, recalage sur deux pastilles | erreur max ≤ 0,6 mm sur 200 aiguilles au pas de 4,5 mm † |
| **J2.2** Tête motorisée | moteur, TMC2300, origine, trait laser | 20 aiguilles visées dans les deux sens : erreur ≤ 1 mm † ; trait plus étroit que le pas ; laser coupé hors plage |
| **J2.3** Recalage sur le mât | pastilles, dérive réelle du mât | après 50 rangs : bonne aiguille 20 fois sur 20 † |
| **J2.4** Comptage pendant le pointage | tête sur une aiguille, chariot en mouvement | 50 passages = 50 rangs, dans 3 positions de tête † |

### Lot 3 : boîtier

| Jalon | Contenu | Test de validation |
|---|---|---|
| **J3.1** Boîtier et pince | impression 3D noire, laser isolé électriquement | 1 h de tricot sans glissement ; tests J1.4 et J2.3 repassés |

### Lot 4 : opérations et page web

Le brief ne place ces fonctions dans aucun lot. Je propose de les isoler ici.

| Jalon | Contenu | Test de validation |
|---|---|---|
| **J4.1** Opérations | `operations`, boutons +1 / -1 / « fait », sauvegarde | coupure de courant : même rang et même opération au redémarrage |
| **J4.2** Page web | réglages machine, calibrage, saisie de la liste | configuration complète depuis un téléphone, sans recompiler |
| **J4.3** Essai réel | un échantillon Aran avec torsades | toutes les torsades au bon rang et sur les bonnes aiguilles |

## 4. Risques, du plus bloquant au moins bloquant

| # | Risque | Levé par | Repli |
|---|---|---|---|
| 1 | Le laser ne supporte pas 1-2 kHz | J1.2 | fréquence plus basse (moins de périodes par bande), sinon autre module de classe 2 |
| 2 | Écho inexploitable : distance, lumière, reflets, saturation | J1.3 | tube plus long, filtre rouge, étiquette plus grande |
| 3 | Mât instable, ou pastille cachée | J2.3 | recalage avant chaque opération, fixation renforcée |
| 4 | Prise directe pas assez précise, surtout au pas de 3,6 mm | J2.2 | courroie GT2 20/80 (détail dans le brief) |
| 5 | Rang manqué pendant un mouvement de tête | J2.4 | mouvement seulement après un passage, alerte si le sens n'alterne pas |
| 6 | Passage à vide compté comme un rang | usage | bouton -1 |
| 7 | Main ou fil devant l'étiquette | J1.4 | autre emplacement ; une lecture incomplète est signalée, jamais comptée en silence |

### Sécurité laser (non négociable)

- Classe 2 au maximum : 1 mW, visible. Pas de module bon marché « 5 mW ».
- Laser coupé au démarrage, en cas de plantage et hors de la plage de la tête.
- Support en plastique : le corps du laser est relié au +.

## 5. Décisions

Validées le 2026-12-25.

| # | Sujet | Décision |
|---|---|---|
| D1 | Carte | **ESP32-S3** : devkit N16R8 pour le prototype, module MINI-1-N8 sur le PCB. |
| D2 | Écran | Aucun jusqu'au lot 3. Un OLED I2C peut se brancher sur le connecteur d'extension. |
| D3 | Achats du lot 1 | Liste du brief, plus un tube noir et les composants de la commande du laser (voir ADR 0003). Commencer par le laser, l'OPT101 et le ruban. |
| D4 | Étiquette | Bande fine 5 mm, vide 5 mm, bande large 15 mm, avec 10 mm de noir mat de chaque côté (45 mm au total). À ajuster en J1.3. |
| D5 | Circuit imprimé | **Conçu dès maintenant**, le plus petit possible ([ADR 0003](docs/decisions/0003-carte-principale-usb-tmc2300.md)). Fabrication après J1.2 et J1.3. |
| D6 | Seuils † | Ceux de la section 3. |
| D7 | Fonture | **Simple fonture d'abord.** La double fonture viendra plus tard. |
| D8 | Licence | **Projet privé.** Pas de code GPL repris (KnittLED reste une simple référence). |

## 6. Questions ouvertes

| # | Question | Bloque |
|---|---|---|
| Q2 | Hauteur du haut du mât au-dessus des aiguilles, diamètre du tube, décalage par rapport au centre de la fonture ? | lots 2 et 3 (la hauteur sert aussi à régler J1.3) |
| Q3 | Saisie des opérations : page web, CSV/JSON ou export DesignaKnit ? | lot 4 |

Matériel déjà disponible : ESP32-S3, plaque d'essai et composants, imprimante 3D, oscilloscope.

## 7. Avancement

- [x] Plan validé.
- [x] PCB rev-A : schéma, placement, routage, fichiers de fabrication ([détails](hardware/README.md)).
- [x] J1.1 : simulation du comptage sur PC, 0 erreur sur 1 000 passages ([détails](docs/j1.1-simulation-comptage.md)).
- [ ] J1.2 : programme de test écrit ([montage et mode d'emploi](docs/j1.2-banc-laser.md)), essai sur plaque à faire.
- [ ] J1.3 : écho réel sur plaque d'essai. **Ne pas commander le PCB avant J1.2 et J1.3.**
