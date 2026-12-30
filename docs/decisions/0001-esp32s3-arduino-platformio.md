# 0001 — ESP32-S3, framework Arduino, PlatformIO

- **Date** : 2026-12-13
- **Statut** : acceptée

## Contexte

Le boîtier doit piloter un écran TFT couleur tactile (interface LVGL), lire les capteurs
du chariot, servir une interface web en Wi-Fi et stocker des patrons. Il faut une chaîne
de compilation reproductible, en local comme en CI, et pouvoir tester la logique métier
sans carte.

## Options étudiées

1. **ESP32 classique** : bon marché et très répandu, mais pas d'USB natif, et la RAM
   interne est juste pour les tampons d'un écran 480×320 avec LVGL et un serveur web.
2. **ESP32-S3 (N16R8)** : USB natif (flash et console sans convertisseur), 8 Mo de PSRAM
   octale, plus de GPIO libres, instructions vectorielles utiles au rendu graphique.
3. Framework **ESP-IDF** seul : contrôle total, mais prototypage plus lent et moins de
   bibliothèques prêtes (écrans, serveur web asynchrone).
4. Framework **Arduino-ESP32** (sur ESP-IDF) : écosystème riche (LovyanGFX, LVGL,
   ESPAsyncWebServer), accès à FreeRTOS et aux API ESP-IDF si besoin.

## Décision

- MCU : **ESP32-S3**, module de type ESP32-S3-WROOM-1 **N16R8** (16 Mo de flash, 8 Mo de PSRAM).
- Framework : **Arduino-ESP32**, version épinglée par la plateforme `espressif32@9.0.0`.
- Outillage : **PlatformIO**, avec deux environnements :
  - `esp32s3` : firmware de la cible (carte de développement `esp32-s3-devkitc-1`) ;
  - `native` : tests unitaires Unity sur la machine hôte.

## Conséquences

- La logique métier vit dans `firmware/lib/` sans inclure `Arduino.h`, pour être testée en natif.
- Les versions de plateforme sont épinglées dans `platformio.ini` : toute mise à jour fait l'objet d'un commit dédié.
- Les broches à éviter sur l'ESP32-S3 (strapping, USB, flash/PSRAM octale) sont documentées dans `firmware/include/board_pins.h`.
- Si un besoin dépasse ce que permet Arduino (ex. réglages fins de l'énergie ou du Wi-Fi), on pourra utiliser les API ESP-IDF depuis Arduino, ou réévaluer ce choix dans un nouvel ADR.
