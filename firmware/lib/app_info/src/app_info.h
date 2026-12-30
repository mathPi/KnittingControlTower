// Informations sur le firmware, sans dépendance matérielle.
#pragma once

// Version du firmware : à modifier uniquement ici.
#define KCT_VERSION_MAJOR 0
#define KCT_VERSION_MINOR 1
#define KCT_VERSION_PATCH 0

namespace app_info {

constexpr int kVersionMajor = KCT_VERSION_MAJOR;
constexpr int kVersionMinor = KCT_VERSION_MINOR;
constexpr int kVersionPatch = KCT_VERSION_PATCH;

// Nom du produit, affiché au démarrage.
const char* productName();

// Version au format "MAJEUR.MINEUR.CORRECTIF".
const char* versionString();

}  // namespace app_info
