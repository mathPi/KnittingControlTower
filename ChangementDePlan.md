# Boîtier de guidage pour machine à tricoter : brief pour Claude Code

## Ta mission

Commence par écrire un `PLAN.md`, sans coder. Il doit contenir :

1. l'architecture logicielle et matérielle ;
2. les jalons, chacun avec un test de validation mesurable ;
3. les risques, traités dans l'ordre du plus bloquant au moins bloquant ;
4. les décisions à me soumettre.

Pose-moi d'abord les questions de la section « Questions ouvertes » qui bloquent le plan. Attends ma validation avant de coder. Le premier jalon à réaliser sera le lot 1 (comptage des rangs sur trépied).

## Le projet

Un boîtier fixé en haut du mât de tension du fil (le « pêcheur ») d'une machine à tricoter domestique. Il fait deux choses :

- **compter les rangs**, en détectant chaque passage du chariot ;
- **montrer au laser les aiguilles** sur lesquelles faire une opération manuelle (torsade, diminution, mise en attente...).

Premier usage : les torsades d'un pull Aran, sur une Silver Reed SK840 double fonture (200 aiguilles, pas de 4,5 mm). J'utilise DesignaKnit.

## Exigences

- **Générique** : toutes marques et toutes jauges. Rien de propre à la SK840 dans le code : nombre d'aiguilles, pas et numérotation sont des réglages.
- **Aucune modification de la machine** : une pince sur le mât et des étiquettes à coller.
- **Peu coûteux** : on évite tout capteur dont on peut se passer.
- **Comptage seulement** : inutile de connaître la position exacte du chariot.

## Principe retenu

- **Pas de lidar.** Une étiquette réfléchissante collée sur le chariot le remplace. Le laser de pointage et une photodiode, montés côte à côte sur la même tête mobile, servent aussi au comptage.
- **Comptage** : le laser reste immobile, pointé sur le tricot. Chaque passage de l'étiquette renvoie un écho. Un passage = un rang.
- **Pendant un pointage**, le faisceau est déjà sur la trajectoire du chariot : le rang suivant est compté sans bouger la tête.
- **Sens et type de chariot** : l'étiquette porte deux bandes, une fine et une large. L'ordre de lecture donne le sens. Un autre motif identifiera le chariot à dentelle.
- **Recalage** : le mât bouge sous la tension du fil. Une pastille réfléchissante à chaque bout de la fonture permet au laser de se recaler avant chaque opération.

## Chiffres de conception

Hypothèse : laser à 60 cm au-dessus des aiguilles, fonture de 900 mm. **Hauteur réelle non mesurée.**

| Élément | Valeur |
|---|---|
| Débattement nécessaire | environ ±37° |
| Effet d'une erreur de 1° | 10,5 mm au centre, 16,4 mm aux extrémités (2,3 à 3,6 aiguilles) |
| Micropas en prise directe (moteur 0,9°, 1/16) | 0,59 mm au centre, 0,92 mm aux extrémités |
| Durée d'une bande de 5 mm, chariot à 1 m/s | 5 ms, soit 10 périodes à 2 kHz |
| Écho estimé en sortie d'OPT101, laser point | 100 à 200 mV à 60 cm |
| Écho estimé, trait de 15° (16 cm de long) | 19 à 37 mV à 60 cm, 10 à 19 mV aux extrémités |

Les échos supposent un ruban de rétroréflexion 15 à 30 cd/lx/m² et une étiquette de 3 cm : ordre de grandeur à mesurer. Les erreurs mécaniques du moteur (non-linéarité des micropas) ne sont pas comptées.

**Modèle de calibrage** : `x = x0 + H * tan(theta - theta0)`. Trois inconnues, donc trois aiguilles à pointer une fois (première, milieu, dernière). En simulation, avec des angles arrondis au micropas, l'erreur maximale est de 0,54 mm sur 200 aiguilles. Ensuite, les deux pastilles servent à corriger la dérive.

## Matériel proposé (rien n'est acheté, liste à valider)

### Lot 1 : comptage sur trépied, environ 50 €

| Pièce | Prix | Remarque |
|---|---|---|
| ESP32 DevKit (WROOM-32) | 8 € | |
| Laser point Picotronic LFD650-1-3(8x23), 650 nm, classe 2, 3 V, 15 mA | 10,69 € (vérifié, Reichelt) | corps relié au + |
| OPT101, module photodiode amplifiée | 13,50 € (vérifié, ElectroYA) | alimenter en 3,3 V |
| Ampli MCP6002 | 2 € | |
| 2N2222, résistances 15 Ω / 1 kΩ / 10 kΩ / 220 kΩ, condensateurs 100 nF | 3 € | |
| Ruban réfléchissant à microbilles de verre | 5 € | les modèles à prismes perdent beaucoup en biais |
| Plaque d'essai et fils | 8 € | |

### Lot 2 : pointage, environ 45 €

| Pièce | Prix | Remarque |
|---|---|---|
| Moteur 14HR05-0504S (0,9°, 0,5 A, 60 g, axe 5 mm) | 15 € | affiché 14,41 $ chez StepperOnline |
| Pilote TMC2209 et condensateur 100 µF | 6 € | |
| Lentille cylindrique, focale 12 mm environ | 8 € | étire le point en trait dans l'axe de l'aiguille |
| Alimentation 12 V 1 A et convertisseur 5 V | 13 € | |
| Microrupteur d'origine, 3 boutons (+1, -1, « fait ») | 4 € | |

### Lot 3 : boîtier

Pièces imprimées en noir, vis M3 et inserts, pince de mât, tube noir devant la photodiode. En option : pédale, écran OLED.

Les prix sans mention « vérifié » sont des estimations, hors port.

## Pistes techniques

- Commander le laser par le 2N2222 (1 kΩ sur la base, 15 Ω en série), pas directement par une broche.
- Faire clignoter le laser vers 1 à 2 kHz et utiliser une détection synchrone, pour rejeter la lumière ambiante et les reflets fixes.
- Coupler l'OPT101 en alternatif vers le MCP6002, polarisé à 1,65 V. Gain à ajuster : x23 (220 kΩ / 10 kΩ) convient au trait mais peut saturer avec le laser point du lot 1. Commencer vers x11 (100 kΩ / 10 kΩ, résistance à ajouter à la liste).
- Lire le signal sur l'ADC1 : l'ADC2 de l'ESP32 est en conflit avec le Wi-Fi.
- Décoder l'étiquette par le **rapport** des largeurs de bandes, pas par leur durée, car la vitesse du chariot varie.
- Développer et tester sur PC, sans matériel : décodage sur signaux simulés, logique de rangs, géométrie de pointage.
- Interface envisagée : page web servie par l'ESP32.

## Risques à lever, dans l'ordre

1. **Le laser supporte-t-il un clignotement à 1-2 kHz ?** Non confirmé par la fiche produit.
2. **L'écho est-il exploitable** à 60-75 cm, avec la lumière ambiante et les reflets des aiguilles ?
3. **Le mât est-il assez stable** une fois le chariot arrêté, et le recalage sur pastilles suffit-il ?
4. **La prise directe est-elle assez précise**, surtout en jauge fine (3,6 mm) ? Sinon : courroie GT2, poulies 20/80 dents, courroie fermée de 200 mm, entraxe 46 mm.
5. **Passages à vide** : le boîtier ne sait pas si le chariot a tricoté. D'où le bouton de correction.
6. **Main ou fil devant l'étiquette** : choisir l'emplacement par essai.

## Sécurité laser (non négociable)

- Classe 2 au maximum (1 mW, visible) : les aiguilles brillent et l'utilisateur se penche dessus. En France, détenir un laser de classe supérieure sans usage autorisé est puni par la loi.
- Pas de module bon marché « 5 mW ».
- Couper le laser si le programme plante ou si la tête sort de sa plage.
- Support en plastique, car le corps du laser est relié au +.

## Critère de réussite du lot 1

50 passages du chariot donnent exactement 50 rangs, avec le bon sens à chaque fois, à vitesse lente et rapide, sous éclairage normal.

## Questions ouvertes

1. Matériel déjà disponible : ESP32, plaque d'essai, composants de base, imprimante 3D (modèle ?), oscilloscope ?
2. Hauteur du haut du mât au-dessus des aiguilles, et diamètre du tube ?
3. Comment entrer la liste des opérations (rang, aiguilles, type) : saisie web, fichier CSV/JSON, export DesignaKnit ? L'export DesignaKnit n'a pas été étudié.
4. Avec la double fonture : comment désigner l'aiguille de la fonture avant ou arrière, et comment compter les rangs en tubulaire ?
5. Le projet sera-t-il publié en open source ? Cela joue sur la réutilisation de code GPL.

## Hors périmètre pour l'instant

Mesure du fil consommé par maille, alarme de casse de fil, balance sous le cône, caméra de contrôle des aiguilles, motorisation du chariot. Garder une architecture qui permette d'en ajouter plus tard.

## Références

- KnittLED, aide au tricot sur ESP32 avec page web et ruban de LED (GPL v3) : https://github.com/serych/Knitt_LED
- Machine à tricoter augmentée, Carnegie Mellon (capteurs ajoutés à une machine manuelle) : https://par.nsf.gov/servlets/purl/10432203
- Fiche technique OPT101 : https://www.ti.com/lit/ds/symlink/opt101.pdf
- Laser : https://www.reichelt.com/fr/fr/shop/produit/module_laser_ponctuel_rouge_650_nm_3_vdc_8x23_mm_classe_2-254459
- Moteur : https://www.omc-stepperonline.com/round-nema-14-bipolar-0-9deg-5ncm-7-08oz-in-0-5a-36x12-5mm-4-wires-14hr05-0504s
- Réglementation laser : https://www.ecologie.gouv.fr/politiques-publiques/lutte-contre-lusage-lasers-transport-aerien