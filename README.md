# Knitting Control Tower

Boîtier à fixer sur le mât de tension du fil d'une machine à tricoter domestique. Il compte les
rangs en détectant le passage du chariot, et montre au laser les aiguilles sur lesquelles faire
une opération manuelle (torsade, diminution, mise en attente…).

**État** : plan validé, carte électronique rev-A conçue (pas encore fabriquée). Le comptage
fonctionne en simulation sur PC ([résultats](docs/j1.1-simulation-comptage.md)), mais le firmware n'est
pas encore relié au matériel : il ne lit pas de capteur et ne pilote pas de laser.

- [Plan du projet](PLAN.md)
- [Carte électronique](hardware/README.md)
- [Guide pour contribuer (humains et agents)](AGENTS.md)
- [Décisions d'architecture](docs/decisions/)

## Démarrage rapide (firmware)

```sh
cd firmware
pio test -e native       # tests unitaires sur l'ordinateur
pio run                  # compiler pour l'ESP32-S3
pio run -t upload        # flasher (port USB natif de la carte)
pio device monitor       # console série
```
