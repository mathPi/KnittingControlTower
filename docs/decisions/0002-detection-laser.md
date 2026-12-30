# 0002 : détection du chariot par laser et étiquette réfléchissante

- **Date** : 2026-12-25
- **Statut** : acceptée

## Contexte

Il faut compter les rangs, connaître le sens du chariot et montrer des aiguilles, sans modifier la machine et à faible coût. Un laser de pointage est nécessaire de toute façon.

## Options étudiées

1. **Capteurs Hall et aimant** (ancien plan) : fiables, mais demandent des capteurs et des câbles le long de la fonture, et ne pointent rien.
2. **Lidar** : plus cher, et inutile puisqu'on ne cherche pas la position exacte du chariot.
3. **Laser de pointage, photodiode et étiquette à deux bandes** : le même laser sert au pointage et au comptage.

## Décision

Option 3. Le laser clignote à 1-2 kHz, l'écho est lu par une photodiode OPT101, et l'ordre des bandes fine et large donne le sens.

## Conséquences

- La faisabilité dépend de deux mesures à faire sur plaque d'essai : le laser supporte-t-il le clignotement (J1.2), et l'écho est-il exploitable à 60-75 cm (J1.3) ?
- Les reflets du laser lui-même créent un fond. Les bandes sont mesurées à mi-hauteur de leur écho, sans soustraction : la simulation J1.1 tolère un fond jusqu'à 30 % de l'écho.
- Laser de classe 2 au maximum, coupé en cas de défaut (voir ADR 0003).
