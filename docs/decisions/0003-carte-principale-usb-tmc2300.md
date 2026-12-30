# 0003 : carte principale compacte, alimentée en USB-C 5 V

- **Date** : 2026-12-25
- **Statut** : acceptée

## Contexte

La carte s'accroche en haut du mât : elle doit être la plus petite possible et tout intégrer. Le brief prévoyait une alimentation 12 V, un convertisseur 5 V et un pilote TMC2209, qui demande au moins 4,75 V.

## Options étudiées

1. **12 V, convertisseur 5 V et TMC2209** : couple maximal, mais une prise, un convertisseur et une bobine en plus, et un deuxième câble pour programmer.
2. **USB-C Power Delivery 9 V** : un seul câble, mais une puce de négociation, un convertisseur et un chargeur compatible.
3. **USB-C 5 V et TMC2300** (2 à 11 V, 3 x 3 mm) : un seul câble, aucun convertisseur à découpage, n'importe quel chargeur USB.

## Décision

Option 3, avec un module **ESP32-S3-MINI-1-N8** (l'écran ayant disparu, la PSRAM n'est plus utile), 4 couches et des composants sur les deux faces.

Le moteur prévu fait 17 ohms par phase. Sous 5 V, il reçoit environ 0,27 A crête et dissipe environ 1,2 W. À son courant nominal il dissiperait environ 8,5 W, trop pour un moteur de 50 à 60 g maintenu en permanence dans un boîtier imprimé : le 12 V n'aurait pas été exploitable en continu.

## Conséquences

- Le couple est d'environ 40 % du nominal. Suffisant sur le papier pour une tête légère ; la précision des micropas reste à mesurer (J2.2), avec la courroie GT2 comme repli.
- **Sécurité laser** : la grille du transistor est couplée par un condensateur (C11, R8, D1). Une broche figée à l'état haut ou bas éteint le laser en moins de 20 ms. Limite : le PWM matériel de l'ESP32 peut continuer seul si le programme se bloque. Le chien de garde de l'ESP32 reste donc obligatoire, et J1.2 doit le vérifier.
- Le TMC2300 et l'ESP32-S3-MINI-1 ne se soudent pas au fer : assemblage en usine ou à la plaque chauffante.
- Le prototype sur plaque d'essai garde le devkit N16R8. Les broches choisies conviennent aux deux.
- La rev-A devra avoir son propre environnement PlatformIO (8 Mo de flash, sans PSRAM).
