#pragma once
#include <stdint.h>

static constexpr const char* PROJECT_NAME = "Buddy Orb";

#define SPI_MOSI 11
#define SPI_SCLK 12
#define SPI_MISO 13

// ============================================================
// Ecran GC9A01
// ============================================================

#define TFT_DC   9
#define TFT_RST  8
#define TFT_CS  10


// ============================================================
// Carte microSD
// ============================================================

#define SD_CS 34

const uint32_t TFT_FREQUENCY = 40000000;  // 40 MHz
const uint32_t SD_FREQUENCY  = 10000000;  // 10 MHz

const uint16_t GIF_RESTART_DELAY_MS = 10;

// Nombre de lectures completes d'un GIF avant de passer au suivant.
const uint8_t GIF_LOOPS_PER_FILE = 5;

// ============================================================
// Meteo (Open-Meteo) et configuration sur la carte SD
// ============================================================

const uint32_t METEO_DUREE_MS = 30000;       // Affichage entre deux GIF.
const uint32_t METEO_CACHE_MAX_MS = 600000;  // 10 min sans nouvel appel.
const uint32_t METEO_MAX_AGE_MS = 3600000;   // 1 h maximum pour afficher.
const uint32_t METEO_RETRY_DELAY_MS = 600000;  // Pause apres 3 echecs.
const uint32_t HEURE_DUREE_MS = 10000;
const uint32_t FUSEAU_REFRESH_MS = 600000;   // Revalide aussi les exceptions locales.
const uint32_t FUSEAU_OFFSET_MAX_MS = 3600000; // Limite d'un decalage sans regle DST.
static constexpr const char* CONFIG_PATH = "/config.json";

// ============================================================
// Cryptomonnaies (CoinGecko, HTTPS)
// ============================================================

const uint32_t CRYPTO_DUREE_MS = 30000;       // Affichage par defaut.
const uint32_t CRYPTO_REFRESH_MS = 60000;     // Une requete groupee par minute.
const uint32_t CRYPTO_ERROR_RETRY_MS = 30000; // Reessai apres erreur reseau.
const uint32_t CRYPTO_MAX_AGE_MS = 900000;    // 15 min maximum pour afficher.
const uint32_t CRYPTO_RETRY_DELAY_MS = 600000;  // Pause apres 3 echecs.
const uint16_t COULEUR_ETHEREUM = 0x63FD;     // Bleu Ethereum.

// Tableau "cryptos" de /config.json : 10 entrees maximum.
const uint8_t MAX_CRYPTOS = 10;
const uint8_t CRYPTO_ID_MAX = 32;
const uint8_t CRYPTO_NOM_MAX = 20;
const uint8_t CRYPTO_SYMBOLE_MAX = 4;


#define TOUCH_PIN 6

// Sortie du TTP223 : HIGH quand le pad est touche (reglage par defaut).
// Remplacer TOUCH_ACTIVE_HIGH par TOUCH_ACTIVE_LOW si le module est
// configure avec une sortie active basse.
#define TOUCH_ACTIVE_HIGH 1
#define TOUCH_ACTIVE_LOW  0
#define TOUCH_ACTIVE_LEVEL TOUCH_ACTIVE_HIGH

const uint16_t TOUCH_DEBOUNCE_MS = 60;
const uint16_t TOUCH_POLL_MS = 5;


const uint8_t MAX_GIFS = 32;
const uint8_t GIF_NAME_MAX = 64;
