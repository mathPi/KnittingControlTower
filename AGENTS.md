# AGENTS.md — Knitting Control Tower

Guide pour les agents (et les humains) qui travaillent sur ce dépôt.

> **Statut** : plan validé, PCB rev-A conçu, comptage simulé sur PC (J1.1), rien n'est encore branché au matériel dans le firmware. Le plan de référence, avec l'avancement, est [PLAN.md](PLAN.md).

## 1. Le projet en une phrase

Un boîtier pincé en haut du **mât de tension du fil** d'une machine à tricoter domestique, qui **compte les rangs** et **montre au laser les aiguilles** sur lesquelles faire une opération manuelle.

## 2. Objectifs

### Fonctionnels
- **Comptage** : détecter chaque passage du chariot (un passage = un rang) et son sens, grâce à une étiquette réfléchissante à deux bandes.
- **Pointage** : viser au laser les aiguilles concernées par une torsade, une diminution, une mise en attente…
- **Opérations** : suivre une liste (rang, aiguilles, type) et proposer la bonne opération au bon rang.
- **Correction** : boutons +1, -1 et « fait » (le boîtier ne sait pas si un passage a réellement tricoté).
- **Persistance** : ne jamais perdre l'avancée (coupure de courant, redémarrage).

### Contraintes
- **Générique** : nombre d'aiguilles, pas et numérotation sont des réglages. Rien de propre à la SK840 dans le code.
- **Aucune modification de la machine** : une pince sur le mât et des étiquettes à coller.
- **Peu coûteux** : éviter tout capteur dont on peut se passer.

### Sécurité laser (non négociable)
- Classe 2 au maximum (1 mW, visible). Jamais de module « 5 mW » bon marché.
- Laser coupé au démarrage, si le programme plante ou si la tête sort de sa plage.
- Support en plastique : le corps du laser est relié au +.

### Non-objectifs (pour l'instant)
- Piloter la machine (sélection des aiguilles, moteur du chariot). Le seul moteur est celui de la tête laser.
- Connaître la position exacte du chariot.
- Mesurer le fil consommé, détecter une casse de fil, peser le cône, contrôler les aiguilles par caméra.
- Application mobile native : l'interface envisagée est une page web servie par l'ESP32.

## 3. Architecture générale

```
  haut du mât :  tête mobile (laser + photodiode) ◀── moteur pas à pas
                     │ faisceau        ▲ écho
                     ▼                 │
  machine :      aiguilles / étiquette du chariot / pastilles de recalage

  ESP32 : comptage, pointage, opérations, sauvegarde ──Wi-Fi──▶ page web
```

Détail du matériel et des modules : section 2 de [PLAN.md](PLAN.md).

## 4. Organisation du dépôt (cible)

```
.
├── AGENTS.md              # ce fichier
├── PLAN.md                # plan de référence : jalons, risques, décisions
├── ChangementDePlan.md    # brief à l'origine du plan
├── README.md              # présentation utilisateur
├── docs/                  # décisions, notes sur les machines
│   ├── archive/           # anciens plans
│   └── decisions/         # ADR : une décision technique = un fichier
├── hardware/              # projets KiCad
│   ├── main-board/        # carte principale (schéma, PCB, production/)
│   └── lib/               # symboles, empreintes, modèles 3D du projet
├── firmware/              # projet PlatformIO (C++)
│   ├── platformio.ini
│   ├── src/
│   ├── include/
│   ├── lib/               # modules internes (detection, tracking, pointing…)
│   ├── bench/             # programmes d'essai sur plaque (un environnement PlatformIO par banc)
│   └── test/              # tests unitaires (natif + embarqué)
└── mechanical/            # pince de mât, boîtier (STL / STEP / sources CAO)
```

Les dossiers sont créés au fur et à mesure ; ne pas créer de dossiers vides « pour plus tard ».

## 5. Firmware (C++ / ESP32)

### Outillage
- **PlatformIO** pour la compilation, le flash et les tests (`firmware/platformio.ini`).
- Framework : **Arduino-ESP32** par défaut (rapidité de prototypage). Passer à ESP-IDF seulement si un besoin le justifie → consigner la décision dans `docs/decisions/`.
- Cible du prototype : devkit **ESP32-S3 N16R8**, plateforme épinglée `espressif32@9.0.0` (voir `docs/decisions/0001-esp32s3-arduino-platformio.md`).
- Si `pio` n'est pas dans le PATH, il se trouve dans `~/.platformio/penv/bin/pio`.

### Commandes usuelles
```sh
cd firmware
pio run                     # compiler
pio run -t upload           # flasher
pio device monitor          # console série
pio test -e native          # tests unitaires sur la machine hôte
```

### Découpage en modules
| Module      | Rôle |
|-------------|------|
| `detection` | Démodulation synchrone, bandes mesurées à mi-hauteur, décodage de l'étiquette par le **rapport** des largeurs de bandes. |
| `tracking`  | Passages → rangs et sens, incohérences, corrections manuelles. |
| `pointing`  | Géométrie aiguille ↔ angle, calibrage, recalage. |
| `operations`| Liste des opérations, « que faire au rang N ». |
| `storage`   | Sauvegarde du rang, des réglages et du calibrage. |
| `web`       | Page servie par l'ESP32. Ne lit jamais directement le matériel. |
| `safety`    | Autorisation du laser : plage de la tête, chien de garde. |
| `hal`       | Laser, ADC, moteur, boutons ; permet de tester sans carte. Le laser ne s'allume que par `hal::Laser`, qui arme le chien de garde. |
| `laser_check`| Mesure du clignotement et de l'extinction du laser, pour les bancs d'essai. |
| `simulation`| Chariot et chaîne optique simulés, pour les tests sur PC uniquement (jamais dans le firmware). |

### Règles de code
- C++17, pas d'exceptions ni de RTTI.
- **La logique métier (`detection`, `tracking`, `pointing`, `operations`) est indépendante du matériel** et testée en natif (`pio test -e native`). Toute nouvelle règle s'accompagne d'un test.
- Pas d'allocation dynamique dans les ISR ; les ISR ne font que poser un événement dans une file.
- Pas de `delay()` bloquant dans la boucle principale : boucle non bloquante ou tâches FreeRTOS.
- Les broches sont définies à **un seul endroit** (`include/board_pins.h`), en cohérence avec le schéma KiCad.
- Nommage : `snake_case` pour fichiers, `PascalCase` pour types, `camelCase` pour fonctions/variables, `kConstante` pour constantes.
- Formatage : `clang-format` (fichier `.clang-format` à la racine de `firmware/`), vérifié par la CI.

## 6. Hardware

Carte principale rev-A : 20 x 29,5 mm, 4 couches, composants sur les deux faces (`hardware/README.md`, ADR 0003). La taille est une contrainte forte : la carte s'accroche au mât. **Ne pas lancer la fabrication avant J1.2 et J1.3.**

### Règles KiCad

- **KiCad 10.0** : garder la même version pour tout le projet (voir `hardware/README.md`).
- Un projet KiCad par carte, dans son propre dossier.
- Bibliothèques spécifiques au projet dans `hardware/lib/` avec chemins **relatifs** (`${KIPRJMOD}`), jamais de chemins absolus vers la machine d'un développeur.
- Chaque composant du schéma porte une référence fabricant (MPN) et, si possible, une référence fournisseur (LCSC/JLCPCB pour l'assemblage).
- Avant tout commit d'un PCB : **ERC et DRC sans erreur** (ou erreurs justifiées dans le commit).
- Sorties de fabrication (Gerber, BOM, positions) générées dans `hardware/<carte>/production/` et versionnées par révision (`rev-A`, `rev-B`…). Idéalement générées via `kicad-cli` pour être reproductibles.
- Ne pas committer : fichiers de sauvegarde (`*-backups/`, `*.bak`), `fp-info-cache`, fichiers de verrouillage (`*.lck`).
- Toute modification d'affectation de broche ESP32 doit être répercutée dans `firmware/include/board_pins.h` dans le même commit.

### Points d'attention électroniques
- Éviter les broches de strapping (ESP32-S3 : 0, 3, 45, 46 ; ESP32 classique : 0, 2, 5, 12, 15).
- Signal de la photodiode sur l'**ADC1** : l'ADC2 est en conflit avec le Wi-Fi.
- Laser commandé par transistor, à travers un condensateur : seul un signal qui clignote l'allume. Ne pas contourner cette sécurité.
- Alimenter l'OPT101 en 3,3 V et le protéger de la lumière ambiante par un tube noir.
- Prévoir un connecteur de programmation/debug (USB natif ou UART + boutons BOOT/EN).

## 7. Méthode de travail

- Petites étapes, chaque étape vérifiable (prototype sur breadboard avant PCB, test natif avant test sur machine).
- Toute décision structurante (carte, détection, framework, format des opérations) → un court ADR dans `docs/decisions/NNNN-titre.md` : contexte, options, décision, conséquences.
- Commits en français ou anglais, mais cohérents ; message au présent, préfixé par le domaine : `firmware: …`, `hardware: …`, `docs: …`.
- Ne jamais committer de secrets (identifiants Wi-Fi, tokens) : utiliser un fichier `secrets.h` ignoré par git avec un `secrets.example.h` versionné.

## 8. Décisions et questions ouvertes

Acquis (brief) : système générique, comptage des rangs et du sens par laser et étiquette, pointage laser motorisé, fixation sur le mât, laser de classe 2 au maximum. Machine de référence : Silver Reed SK840 (200 aiguilles, pas de 4,5 mm), en simple fonture d'abord. Projet privé : ne pas reprendre de code GPL.

Les décisions et les questions ouvertes sont tenues à jour à un seul endroit : sections 5 et 6 de [PLAN.md](PLAN.md).
