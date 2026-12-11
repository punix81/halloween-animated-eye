#include <SPI.h>
#include <SD.h>
#include <Adafruit_GFX.h>
#include <Adafruit_GC9A01A.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold18pt7b.h>
#include <AnimatedGIF.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <time.h>
#include <math.h>
#include "timezone_rules.h"

// ============================================================
// Bus SPI materiel partage
// ESP32-S2 : MOSI=11, SCLK=12, MISO=13
// ============================================================

#define SPI_MOSI 11
#define SPI_SCLK 12
#define SPI_MISO 13

// ============================================================
// Ecran GC9A01
// ============================================================

#define TFT_DC   9
#define TFT_RST  8
#define TFT_CS  10

// Constructeur SPI materiel : SPI, DC, CS, RST
Adafruit_GC9A01A tft(&SPI, TFT_DC, TFT_CS, TFT_RST);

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
const char* CONFIG_PATH = "/config.json";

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

// Racines ISRG (Let's Encrypt) utilisees par api.coingecko.com.
static const char CA_ISRG[] =
  "-----BEGIN CERTIFICATE-----\n"
  "MIIFazCCA1OgAwIBAgIRAIIQz7DSQONZRGPgu2OCiwAwDQYJKoZIhvcNAQELBQAw\n"
  "TzELMAkGA1UEBhMCVVMxKTAnBgNVBAoTIEludGVybmV0IFNlY3VyaXR5IFJlc2Vh\n"
  "cmNoIEdyb3VwMRUwEwYDVQQDEwxJU1JHIFJvb3QgWDEwHhcNMTUwNjA0MTEwNDM4\n"
  "WhcNMzUwNjA0MTEwNDM4WjBPMQswCQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJu\n"
  "ZXQgU2VjdXJpdHkgUmVzZWFyY2ggR3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBY\n"
  "MTCCAiIwDQYJKoZIhvcNAQEBBQADggIPADCCAgoCggIBAK3oJHP0FDfzm54rVygc\n"
  "h77ct984kIxuPOZXoHj3dcKi/vVqbvYATyjb3miGbESTtrFj/RQSa78f0uoxmyF+\n"
  "0TM8ukj13Xnfs7j/EvEhmkvBioZxaUpmZmyPfjxwv60pIgbz5MDmgK7iS4+3mX6U\n"
  "A5/TR5d8mUgjU+g4rk8Kb4Mu0UlXjIB0ttov0DiNewNwIRt18jA8+o+u3dpjq+sW\n"
  "T8KOEUt+zwvo/7V3LvSye0rgTBIlDHCNAymg4VMk7BPZ7hm/ELNKjD+Jo2FR3qyH\n"
  "B5T0Y3HsLuJvW5iB4YlcNHlsdu87kGJ55tukmi8mxdAQ4Q7e2RCOFvu396j3x+UC\n"
  "B5iPNgiV5+I3lg02dZ77DnKxHZu8A/lJBdiB3QW0KtZB6awBdpUKD9jf1b0SHzUv\n"
  "KBds0pjBqAlkd25HN7rOrFleaJ1/ctaJxQZBKT5ZPt0m9STJEadao0xAH0ahmbWn\n"
  "OlFuhjuefXKnEgV4We0+UXgVCwOPjdAvBbI+e0ocS3MFEvzG6uBQE3xDk3SzynTn\n"
  "jh8BCNAw1FtxNrQHusEwMFxIt4I7mKZ9YIqioymCzLq9gwQbooMDQaHWBfEbwrbw\n"
  "qHyGO0aoSCqI3Haadr8faqU9GY/rOPNk3sgrDQoo//fb4hVC1CLQJ13hef4Y53CI\n"
  "rU7m2Ys6xt0nUW7/vGT1M0NPAgMBAAGjQjBAMA4GA1UdDwEB/wQEAwIBBjAPBgNV\n"
  "HRMBAf8EBTADAQH/MB0GA1UdDgQWBBR5tFnme7bl5AFzgAiIyBpY9umbbjANBgkq\n"
  "hkiG9w0BAQsFAAOCAgEAVR9YqbyyqFDQDLHYGmkgJykIrGF1XIpu+ILlaS/V9lZL\n"
  "ubhzEFnTIZd+50xx+7LSYK05qAvqFyFWhfFQDlnrzuBZ6brJFe+GnY+EgPbk6ZGQ\n"
  "3BebYhtF8GaV0nxvwuo77x/Py9auJ/GpsMiu/X1+mvoiBOv/2X/qkSsisRcOj/KK\n"
  "NFtY2PwByVS5uCbMiogziUwthDyC3+6WVwW6LLv3xLfHTjuCvjHIInNzktHCgKQ5\n"
  "ORAzI4JMPJ+GslWYHb4phowim57iaztXOoJwTdwJx4nLCgdNbOhdjsnvzqvHu7Ur\n"
  "TkXWStAmzOVyyghqpZXjFaH3pO3JLF+l+/+sKAIuvtd7u+Nxe5AW0wdeRlN8NwdC\n"
  "jNPElpzVmbUq4JUagEiuTDkHzsxHpFKVK7q4+63SM1N95R1NbdWhscdCb+ZAJzVc\n"
  "oyi3B43njTOQ5yOf+1CceWxG1bQVs5ZufpsMljq4Ui0/1lvh+wjChP4kqKOJ2qxq\n"
  "4RgqsahDYVvTH9w7jXbyLeiNdd8XM2w9U/t7y0Ff/9yi0GE44Za4rF2LN9d11TPA\n"
  "mRGunUHBcnWEvgJBQl9nJEiU0Zsnvgc/ubhPgXRR4Xq37Z0j4r7g1SgEEzwxA57d\n"
  "emyPxgcYxn/eR44/KJ4EBs+lVDR3veyJm+kXQ99b21/+jh5Xos1AnX5iItreGCc=\n"
  "-----END CERTIFICATE-----\n"
  "-----BEGIN CERTIFICATE-----\n"
  "MIICGzCCAaGgAwIBAgIQQdKd0XLq7qeAwSxs6S+HUjAKBggqhkjOPQQDAzBPMQsw\n"
  "CQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJuZXQgU2VjdXJpdHkgUmVzZWFyY2gg\n"
  "R3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBYMjAeFw0yMDA5MDQwMDAwMDBaFw00\n"
  "MDA5MTcxNjAwMDBaME8xCzAJBgNVBAYTAlVTMSkwJwYDVQQKEyBJbnRlcm5ldCBT\n"
  "ZWN1cml0eSBSZXNlYXJjaCBHcm91cDEVMBMGA1UEAxMMSVNSRyBSb290IFgyMHYw\n"
  "EAYHKoZIzj0CAQYFK4EEACIDYgAEzZvVn4CDCuwJSvMWSj5cz3es3mcFDR0HttwW\n"
  "+1qLFNvicWDEukWVEYmO6gbf9yoWHKS5xcUy4APgHoIYOIvXRdgKam7mAHf7AlF9\n"
  "ItgKbppbd9/w+kHsOdx1ymgHDB/qo0IwQDAOBgNVHQ8BAf8EBAMCAQYwDwYDVR0T\n"
  "AQH/BAUwAwEB/zAdBgNVHQ4EFgQUfEKWrt5LSDv6kviejM9ti6lyN5UwCgYIKoZI\n"
  "zj0EAwMDaAAwZQIwe3lORlCEwkSHRhtFcP9Ymd70/aTSVaYgLXTWNLxBo1BfASdW\n"
  "tL4ndQavEi51mI38AjEAi/V3bNTIZargCyzuFJ0nN6T5U6VR5CmD1/iQMVtCnwr1\n"
  "/q4AaOeMSQ+2b1tbFfLn\n"
  "-----END CERTIFICATE-----\n";

// ============================================================
// Bouton tactile TTP223 sur GPIO6
// ============================================================

#define TOUCH_PIN 6

// Sortie du TTP223 : HIGH quand le pad est touche (reglage par defaut).
// Remplacer TOUCH_ACTIVE_HIGH par TOUCH_ACTIVE_LOW si le module est
// configure avec une sortie active basse.
#define TOUCH_ACTIVE_HIGH 1
#define TOUCH_ACTIVE_LOW  0
#define TOUCH_ACTIVE_LEVEL TOUCH_ACTIVE_HIGH

const uint16_t TOUCH_DEBOUNCE_MS = 60;
const uint16_t TOUCH_POLL_MS = 5;

bool touchEtatStable = false;
uint32_t touchDernierChangementMs = 0;

// ============================================================
// Liste des GIF presents a la racine de la carte SD
// ============================================================

const uint8_t MAX_GIFS = 32;
const uint8_t GIF_NAME_MAX = 64;

char listeGIFs[MAX_GIFS][GIF_NAME_MAX];
uint8_t nombreGIFs = 0;
uint8_t indexGIF = 0;

// ============================================================
// Decodeur GIF
// ============================================================

AnimatedGIF gif;
File gifFile;

bool gifActif = false;
int16_t gifOffsetX = 0;
int16_t gifOffsetY = 0;

// Nombre de lectures completes du GIF courant depuis son lancement.
uint8_t bouclesGIF = 0;

// ============================================================
// Configuration et meteo
// ============================================================

struct Configuration {
  bool wifiConfiguree = false;
  char ssid[33] = "";
  char motDePasse[65] = "";
  float latitude = 0.0f;
  float longitude = 0.0f;
  char lieu[24] = "Position";
  uint8_t bouclesParGif = GIF_LOOPS_PER_FILE;
  uint32_t dureeMeteoMs = METEO_DUREE_MS;
  uint32_t dureeHeureMs = HEURE_DUREE_MS;
};

Configuration config;
char configErreur[80] = "non chargee";

struct Meteo {
  bool valide = false;
  float temperature = 0.0f;
  float ressenti = 0.0f;
  int code = -1;
  uint32_t recuMs = 0;
};

Meteo meteo;

struct FuseauHoraire {
  bool valide = false;
  bool regleComplete = false;
  char nom[64] = "";
  char posix[128] = "UTC0";
  uint32_t recuMs = 0;
};
FuseauHoraire fuseau;
bool fuseauTentativeFaite = false;
uint32_t fuseauDerniereTentativeMs = 0;

// Backoff en cas d'echecs repetes (WiFi absent, API injoignable).
uint8_t echecsMeteo = 0;
uint32_t meteoProchaineTentativeMs = 0;

struct Crypto {
  char id[CRYPTO_ID_MAX];
  char nom[CRYPTO_NOM_MAX];
  char symbole[CRYPTO_SYMBOLE_MAX];
  uint16_t couleur;
  uint32_t dureeMs;
  bool valide;
  double chf;
  double usd;
  double variation24h;
  bool variationValide;
  uint32_t sourceTimestamp;
  uint32_t recuMs;

  Crypto()
    : couleur(GC9A01A_ORANGE),
      dureeMs(CRYPTO_DUREE_MS),
      valide(false),
      chf(0.0f),
      usd(0.0f),
      variation24h(0.0),
      variationValide(false),
      sourceTimestamp(0),
      recuMs(0) {
    id[0] = '\0';
    nom[0] = '\0';
    symbole[0] = '\0';
  }
};

// Cryptomonnaies creees depuis le tableau "cryptos" de /config.json.
Crypto cryptos[MAX_CRYPTOS];
uint8_t nombreCryptos = 0;

// Le quota et le delai de reessai sont partages par toutes les cryptos.
bool cryptoTentativeFaite = false;
bool cryptoErreurReseau = false;
uint32_t cryptoDerniereTentativeMs = 0;
uint32_t cryptoDelaiTentativeMs = CRYPTO_REFRESH_MS;
uint8_t cryptoEchecs = 0;
char cryptoEtat[24] = "ATTENTE RESEAU";

// Valeurs par defaut des cryptos les plus courantes : l'utilisateur peut
// ne renseigner que l'identifiant CoinGecko ("id") dans config.json.
struct CryptoConnue {
  const char* id;
  const char* nom;
  const char* symbole;
  uint16_t couleur;
};

const CryptoConnue CRYPTOS_CONNUES[] = {
  {"bitcoin", "BITCOIN", "B", GC9A01A_ORANGE},
  {"ethereum", "ETHEREUM", "E", COULEUR_ETHEREUM},
  {"solana", "SOLANA", "S", 0x1792},
  {"cardano", "CARDANO", "A", 0x0195},
  {"dogecoin", "DOGECOIN", "D", 0xC526},
  {"ripple", "RIPPLE", "X", 0x2145},
  {"litecoin", "LITECOIN", "L", 0x32F3},
  {"polkadot", "POLKADOT", "P", 0xE00F},
  {"chainlink", "CHAINLINK", "L", 0x2ADB},
  {"binancecoin", "BNB", "B", 0xF5C5},
  {"tether", "TETHER", "T", 0x250F},
  {"tron", "TRON", "T", 0xF821},
};

// Couleurs attribuees dans l'ordre aux cryptos sans valeur connue.
const uint16_t COULEURS_CRYPTO_PAR_DEFAUT[] = {
  GC9A01A_ORANGE,
  COULEUR_ETHEREUM,
  0x1792,
  0xC526,
  0xE00F,
};

// Le GC9A01 fait 240 pixels de large.
uint16_t lignePixels[240];

// ============================================================
// Acces au fichier GIF sur la carte SD
// ============================================================

void* ouvrirFichierGIF(const char* nom, int32_t* taille) {
  gifFile = SD.open(nom, FILE_READ);

  if (!gifFile) {
    return nullptr;
  }

  *taille = gifFile.size();
  return &gifFile;
}

void fermerFichierGIF(void* handle) {
  File* fichier = static_cast<File*>(handle);

  if (fichier != nullptr) {
    fichier->close();
  }
}

int32_t lireFichierGIF(
  GIFFILE* fichierGIF,
  uint8_t* buffer,
  int32_t longueur
) {
  File* fichier = static_cast<File*>(fichierGIF->fHandle);

  int32_t restant = fichierGIF->iSize - fichierGIF->iPos;

  if (longueur > restant) {
    longueur = restant;
  }

  if (longueur <= 0) {
    return 0;
  }

  int32_t octetsLus = fichier->read(buffer, longueur);
  fichierGIF->iPos = fichier->position();

  return octetsLus;
}

int32_t positionnerFichierGIF(
  GIFFILE* fichierGIF,
  int32_t position
) {
  File* fichier = static_cast<File*>(fichierGIF->fHandle);

  if (!fichier->seek(position)) {
    return -1;
  }

  fichierGIF->iPos = fichier->position();
  return fichierGIF->iPos;
}

// ============================================================
// Helpers de configuration des cryptomonnaies
// ============================================================

void copierEnMinuscules(const char* source, char* sortie, size_t taille) {
  size_t i = 0;

  for (; source[i] != '\0' && i + 1 < taille; i++) {
    char caractere = source[i];

    if (caractere >= 'A' && caractere <= 'Z') {
      caractere = caractere - 'A' + 'a';
    }

    sortie[i] = caractere;
  }

  sortie[i] = '\0';
}

// Un identifiant CoinGecko ne contient que des minuscules, des chiffres
// et des tirets (exemples : bitcoin, avalanche-2, usd-coin).
bool identifiantCryptoValide(const char* id) {
  if (id == nullptr || id[0] == '\0') {
    return false;
  }

  for (const char* p = id; *p != '\0'; p++) {
    char caractere = *p;

    if (!((caractere >= 'a' && caractere <= 'z') ||
          (caractere >= '0' && caractere <= '9') ||
          caractere == '-')) {
      return false;
    }
  }

  return true;
}

// Nom par defaut quand aucun "nom" n'est fourni : "avalanche-2" -> "AVALANCHE 2".
void copierNomDepuisId(const char* id, char* sortie, size_t taille) {
  size_t i = 0;

  for (; id[i] != '\0' && i + 1 < taille; i++) {
    char caractere = id[i];

    if (caractere >= 'a' && caractere <= 'z') {
      caractere = caractere - 'a' + 'A';
    } else if (caractere == '-') {
      caractere = ' ';
    }

    sortie[i] = caractere;
  }

  sortie[i] = '\0';
}

const CryptoConnue* trouverCryptoConnue(const char* id) {
  const size_t nombreConnues =
    sizeof(CRYPTOS_CONNUES) / sizeof(CRYPTOS_CONNUES[0]);

  for (size_t i = 0; i < nombreConnues; i++) {
    if (strcmp(CRYPTOS_CONNUES[i].id, id) == 0) {
      return &CRYPTOS_CONNUES[i];
    }
  }

  return nullptr;
}

// Convertit une couleur "#RRGGBB" (ou "0xRRGGBB") en RGB565.
bool convertirCouleur(const char* texte, uint16_t& couleur) {
  if (texte == nullptr || texte[0] == '\0') {
    return false;
  }

  const char* hexa = texte;

  if (hexa[0] == '#') {
    hexa++;
  } else if (hexa[0] == '0' && (hexa[1] == 'x' || hexa[1] == 'X')) {
    hexa += 2;
  }

  if (strlen(hexa) != 6) {
    return false;
  }

  char* fin = nullptr;
  unsigned long valeur = strtoul(hexa, &fin, 16);

  if (fin == nullptr || *fin != '\0' || valeur > 0xFFFFFFUL) {
    return false;
  }

  uint8_t rouge = static_cast<uint8_t>((valeur >> 16) & 0xFF);
  uint8_t vert = static_cast<uint8_t>((valeur >> 8) & 0xFF);
  uint8_t bleu = static_cast<uint8_t>(valeur & 0xFF);

  couleur = static_cast<uint16_t>(
    ((rouge & 0xF8) << 8) |
    ((vert & 0xFC) << 3) |
    (bleu >> 3)
  );

  return true;
}

// Ajoute une cryptomonnaie au tableau utilise par la boucle principale.
// Les parametres nom / symbole / couleurTexte peuvent etre nullptr : les
// valeurs par defaut sont alors deduites de l'identifiant.
bool ajouterCrypto(
  const char* identifiant,
  const char* nom,
  const char* symbole,
  const char* couleurTexte,
  uint32_t dureeMs
) {
  if (nombreCryptos >= MAX_CRYPTOS) {
    Serial.printf(
      "ATTENTION : maximum de %u cryptos atteint, entree ignoree.\n",
      (unsigned int)MAX_CRYPTOS
    );
    return false;
  }

  if (identifiant == nullptr ||
      strlen(identifiant) >= CRYPTO_ID_MAX) {
    Serial.println(
      "ATTENTION : identifiant crypto absent ou trop long, entree ignoree."
    );
    return false;
  }

  char id[CRYPTO_ID_MAX];
  copierEnMinuscules(identifiant, id, sizeof(id));

  if (!identifiantCryptoValide(id)) {
    Serial.printf(
      "ATTENTION : identifiant crypto invalide (%s), entree ignoree.\n",
      identifiant
    );
    return false;
  }

  const CryptoConnue* connue = trouverCryptoConnue(id);
  Crypto& crypto = cryptos[nombreCryptos];

  strlcpy(crypto.id, id, sizeof(crypto.id));

  if (nom != nullptr && nom[0] != '\0') {
    strlcpy(crypto.nom, nom, sizeof(crypto.nom));
  } else if (connue != nullptr) {
    strlcpy(crypto.nom, connue->nom, sizeof(crypto.nom));
  } else {
    copierNomDepuisId(id, crypto.nom, sizeof(crypto.nom));
  }

  if (symbole != nullptr && symbole[0] != '\0') {
    strlcpy(crypto.symbole, symbole, sizeof(crypto.symbole));
  } else if (connue != nullptr) {
    strlcpy(crypto.symbole, connue->symbole, sizeof(crypto.symbole));
  } else {
    crypto.symbole[0] = crypto.nom[0];
    crypto.symbole[1] = '\0';
  }

  uint16_t couleur = 0;

  if (convertirCouleur(couleurTexte, couleur)) {
    crypto.couleur = couleur;
  } else if (connue != nullptr) {
    crypto.couleur = connue->couleur;
  } else {
    const size_t nombreCouleurs =
      sizeof(COULEURS_CRYPTO_PAR_DEFAUT) /
      sizeof(COULEURS_CRYPTO_PAR_DEFAUT[0]);

    crypto.couleur =
      COULEURS_CRYPTO_PAR_DEFAUT[nombreCryptos % nombreCouleurs];
  }

  crypto.dureeMs = dureeMs;
  nombreCryptos++;

  return true;
}

// Duree d'affichage en secondes, bornee entre 0 et 3600.
uint32_t dureeCryptoMs(long secondes) {
  if (secondes < 0) {
    secondes = 0;
  }

  if (secondes > 3600) {
    secondes = 3600;
  }

  return static_cast<uint32_t>(secondes) * 1000;
}

// ============================================================
// Configuration lue depuis /config.json sur la carte SD
// ============================================================

bool chargerConfiguration() {
  File fichier = SD.open(CONFIG_PATH, FILE_READ);

  if (!fichier) {
    strlcpy(configErreur, "fichier introuvable", sizeof(configErreur));
    Serial.println(
      "ATTENTION : /config.json introuvable, meteo desactivee."
    );
    return false;
  }

#if ARDUINOJSON_VERSION_MAJOR >= 7
  JsonDocument doc;
#else
  DynamicJsonDocument doc(4096);
#endif

  DeserializationError erreur = deserializeJson(doc, fichier);
  fichier.close();

  if (erreur) {
    snprintf(
      configErreur,
      sizeof(configErreur),
      "JSON invalide (%s)",
      erreur.c_str()
    );
    Serial.printf(
      "ERREUR : /config.json invalide (%s), meteo desactivee.\n",
      erreur.c_str()
    );
    return false;
  }

  if (doc["latitude"].isNull() || doc["longitude"].isNull()) {
    strlcpy(
      configErreur,
      "latitude/longitude absentes",
      sizeof(configErreur)
    );
    Serial.println(
      "ERREUR : latitude/longitude absentes de /config.json."
    );
    return false;
  }

  float latitude = doc["latitude"].as<float>();
  float longitude = doc["longitude"].as<float>();

  if (latitude < -90.0f || latitude > 90.0f ||
      longitude < -180.0f || longitude > 180.0f) {
    strlcpy(
      configErreur,
      "coordonnees hors limites",
      sizeof(configErreur)
    );
    Serial.println(
      "ERREUR : coordonnees hors limites dans /config.json."
    );
    return false;
  }

  const char* ssid = doc["wifi_ssid"] | "";
  const char* motDePasse = doc["wifi_password"] | "";
  const char* lieu = doc["lieu"] | "Position";

  // Nombre de lectures completes par GIF.
  // Cle principale : "animetedGif" (nom choisi dans le projet).
  // Alias accepte : "animatedGif".
  long boucles = GIF_LOOPS_PER_FILE;

  if (!doc["animetedGif"].isNull()) {
    boucles = doc["animetedGif"].as<long>();
  } else if (!doc["animatedGif"].isNull()) {
    boucles = doc["animatedGif"].as<long>();
  }

  if (boucles < 1) {
    boucles = 1;
  }

  if (boucles > 255) {
    boucles = 255;
  }

  // Duree d'affichage de la meteo, en secondes.
  long meteoSecondes = METEO_DUREE_MS / 1000;

  if (!doc["displayMeteo"].isNull()) {
    meteoSecondes = doc["displayMeteo"].as<long>();
  }

  if (meteoSecondes < 0) {
    meteoSecondes = 0;
  }

  if (meteoSecondes > 3600) {
    meteoSecondes = 3600;
  }

  // Compatible avec les anciennes configurations : horloge active 10 s.
  long heureSecondes = doc["displayHeure"] | static_cast<long>(HEURE_DUREE_MS / 1000);

  // Cryptomonnaies : tableau "cryptos" (10 entrees maximum).
  // Chaque entree doit contenir un "id" CoinGecko ; "nom", "symbole",
  // "couleur" et "display" sont optionnels.
  nombreCryptos = 0;

  JsonArray tableauCryptos = doc["cryptos"].as<JsonArray>();

  if (!tableauCryptos.isNull()) {
    for (JsonVariant entree : tableauCryptos) {
      if (nombreCryptos >= MAX_CRYPTOS) {
        Serial.printf(
          "ATTENTION : maximum de %u cryptos, entrees supplementaires ignorees.\n",
          (unsigned int)MAX_CRYPTOS
        );
        break;
      }

      const char* identifiant = "";
      const char* nom = "";
      const char* symbole = "";
      const char* couleur = "";
      long secondes = CRYPTO_DUREE_MS / 1000;

      JsonObject objet = entree.as<JsonObject>();

      if (!objet.isNull()) {
        identifiant = objet["id"] | "";
        nom = objet["nom"] | "";
        symbole = objet["symbole"] | "";
        couleur = objet["couleur"] | "";

        if (!objet["display"].isNull()) {
          secondes = objet["display"].as<long>();
        }
      } else if (entree.is<const char*>()) {
        // Forme courte : "cryptos": ["bitcoin", "ethereum"].
        identifiant = entree.as<const char*>();
      } else {
        Serial.println(
          "ATTENTION : entree crypto invalide (objet ou chaine attendu), entree ignoree."
        );
        continue;
      }

      if (identifiant[0] == '\0') {
        Serial.println(
          "ATTENTION : entree crypto sans \"id\", entree ignoree."
        );
        continue;
      }

      ajouterCrypto(
        identifiant,
        nom,
        symbole,
        couleur,
        dureeCryptoMs(secondes)
      );
    }
  } else {
    // Retrocompatibilite : sans tableau "cryptos", on conserve les cles
    // displayBitcoin / displayEthereum des versions precedentes.
    long bitcoinSecondes = CRYPTO_DUREE_MS / 1000;

    if (!doc["displayBitcoin"].isNull()) {
      bitcoinSecondes = doc["displayBitcoin"].as<long>();
    }

    long ethereumSecondes = CRYPTO_DUREE_MS / 1000;

    if (!doc["displayEthereum"].isNull()) {
      ethereumSecondes = doc["displayEthereum"].as<long>();
    }

    ajouterCrypto(
      "bitcoin",
      nullptr,
      nullptr,
      nullptr,
      dureeCryptoMs(bitcoinSecondes)
    );
    ajouterCrypto(
      "ethereum",
      nullptr,
      nullptr,
      nullptr,
      dureeCryptoMs(ethereumSecondes)
    );
  }

  strlcpy(config.ssid, ssid, sizeof(config.ssid));
  strlcpy(config.motDePasse, motDePasse, sizeof(config.motDePasse));
  strlcpy(config.lieu, lieu, sizeof(config.lieu));

  config.latitude = latitude;
  config.longitude = longitude;
  config.bouclesParGif = static_cast<uint8_t>(boucles);
  config.dureeMeteoMs = static_cast<uint32_t>(meteoSecondes) * 1000;
  config.dureeHeureMs = dureeCryptoMs(heureSecondes);
  config.wifiConfiguree = (config.ssid[0] != '\0');

  if (config.wifiConfiguree) {
    strlcpy(configErreur, "ok", sizeof(configErreur));
  } else {
    strlcpy(configErreur, "wifi_ssid vide", sizeof(configErreur));
  }

  Serial.printf(
    "Configuration : lieu=%s, position=%.4f/%.4f, "
    "boucles=%u, meteo=%u s, heure=%u s, WiFi=%s.\n",
    config.lieu,
    config.latitude,
    config.longitude,
    static_cast<unsigned int>(config.bouclesParGif),
    static_cast<unsigned int>(config.dureeMeteoMs / 1000),
    static_cast<unsigned int>(config.dureeHeureMs / 1000),
    config.wifiConfiguree ? "configure" : "absent"
  );

  if (nombreCryptos == 0) {
    Serial.println("Cryptos : aucune fenetre configuree.");
  } else {
    Serial.printf(
      "Cryptos : %u fenetre(s) dans l'ordre de config.json.\n",
      (unsigned int)nombreCryptos
    );

    for (uint8_t i = 0; i < nombreCryptos; i++) {
      Serial.printf(
        "  %u. %s (id=%s, symbole=%s) : %u s%s\n",
        (unsigned int)(i + 1),
        cryptos[i].nom,
        cryptos[i].id,
        cryptos[i].symbole,
        static_cast<unsigned int>(cryptos[i].dureeMs / 1000),
        cryptos[i].dureeMs == 0 ? " (fenetre desactivee)" : ""
      );
    }
  }

  if (!config.wifiConfiguree) {
    Serial.println(
      "ATTENTION : wifi_ssid vide, fenetres d'informations desactivees."
    );
  }

  return true;
}

// ============================================================
// Affichage d'une ligne decodee du GIF
// ============================================================

void dessinerGIF(GIFDRAW* dessin) {
  uint8_t* source = dessin->pPixels;
  uint16_t* palette = dessin->pPalette;

  int16_t positionX = dessin->iX + gifOffsetX;
  int16_t positionY = dessin->iY + dessin->y + gifOffsetY;
  int16_t largeur = dessin->iWidth;

  if (positionY < 0 || positionY >= tft.height()) {
    return;
  }

  if (positionX < 0 || positionX >= tft.width()) {
    return;
  }

  if (positionX + largeur > tft.width()) {
    largeur = tft.width() - positionX;
  }

  // Disposal method 2 : restaurer la couleur de fond.
  if (dessin->ucDisposalMethod == 2) {
    for (int16_t x = 0; x < largeur; x++) {
      if (source[x] == dessin->ucTransparent) {
        source[x] = dessin->ucBackground;
      }
    }

    dessin->ucHasTransparency = 0;
  }

  if (dessin->ucHasTransparency) {
    int16_t x = 0;

    while (x < largeur) {
      // Sauter les pixels transparents.
      while (
        x < largeur &&
        source[x] == dessin->ucTransparent
      ) {
        x++;
      }

      int16_t debut = x;
      int16_t nombrePixels = 0;

      // Copier une serie de pixels visibles.
      while (
        x < largeur &&
        source[x] != dessin->ucTransparent
      ) {
        lignePixels[nombrePixels++] = palette[source[x]];
        x++;
      }

      if (nombrePixels > 0) {
        tft.drawRGBBitmap(
          positionX + debut,
          positionY,
          lignePixels,
          nombrePixels,
          1
        );
      }
    }
  } else {
    for (int16_t x = 0; x < largeur; x++) {
      lignePixels[x] = palette[source[x]];
    }

    tft.drawRGBBitmap(
      positionX,
      positionY,
      lignePixels,
      largeur,
      1
    );
  }
}

// ============================================================
// Messages sur l'ecran
// ============================================================

void afficherErreur(const char* ligne1, const char* ligne2) {
  tft.fillScreen(GC9A01A_BLACK);
  tft.drawCircle(120, 120, 115, GC9A01A_RED);
  tft.drawCircle(120, 120, 114, GC9A01A_RED);

  tft.setTextWrap(false);
  tft.setTextColor(GC9A01A_RED);
  tft.setTextSize(2);
  tft.setCursor(70, 90);
  tft.println(ligne1);

  tft.setTextSize(1);
  tft.setCursor(45, 125);
  tft.println(ligne2);
}

// ============================================================
// Bouton tactile TTP223
// ============================================================

void initialiserBoutonTactile() {
#if TOUCH_ACTIVE_LEVEL == TOUCH_ACTIVE_HIGH
  pinMode(TOUCH_PIN, INPUT_PULLDOWN);
#else
  pinMode(TOUCH_PIN, INPUT_PULLUP);
#endif

  touchEtatStable = (digitalRead(TOUCH_PIN) == TOUCH_ACTIVE_LEVEL);
  touchDernierChangementMs = millis();

  Serial.printf(
    "Bouton tactile pret sur GPIO%d (niveau actif : %s).\n",
    TOUCH_PIN,
    TOUCH_ACTIVE_LEVEL == TOUCH_ACTIVE_HIGH ? "HIGH" : "LOW"
  );
}

// Retourne true une seule fois, au moment ou l'appui est confirme.
bool boutonTactilePresse() {
  bool appuye = (digitalRead(TOUCH_PIN) == TOUCH_ACTIVE_LEVEL);

  if (appuye == touchEtatStable) {
    return false;
  }

  uint32_t maintenant = millis();

  if (maintenant - touchDernierChangementMs < TOUCH_DEBOUNCE_MS) {
    return false;
  }

  touchEtatStable = appuye;
  touchDernierChangementMs = maintenant;

  return appuye;
}

// ============================================================
// WiFi et meteo Open-Meteo
// ============================================================

void demarrerWiFi() {
  if (!config.wifiConfiguree) {
    return;
  }

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.begin(config.ssid, config.motDePasse);

  Serial.printf(
    "WiFi : connexion a %s en arriere-plan...\n",
    config.ssid
  );
}

bool assurerWiFi(uint16_t delaiMaxMs) {
  if (!config.wifiConfiguree) {
    return false;
  }

  if (WiFi.status() == WL_CONNECTED) {
    return true;
  }

  WiFi.reconnect();

  uint32_t debut = millis();

  while (
    WiFi.status() != WL_CONNECTED &&
    millis() - debut < delaiMaxMs
  ) {
    delay(200);
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf(
      "WiFi connecte : %s\n",
      WiFi.localIP().toString().c_str()
    );
    return true;
  }

  Serial.println("WiFi indisponible.");
  return false;
}

// Le temps systeme reste un epoch UTC ; TZ ne change que la conversion locale.
int32_t decalageHoraire(const struct tm& locale) {
  char texte[12];
  if (!strftime(texte, sizeof(texte), "%z", &locale) ||
      (texte[0] != '+' && texte[0] != '-')) return INT32_MAX;
  int heures = (texte[1] - '0') * 10 + texte[2] - '0';
  int minutes = (texte[3] - '0') * 10 + texte[4] - '0';
  return (texte[0] == '-' ? -1 : 1) * (heures * 3600 + minutes * 60);
}

bool memoriserFuseauHoraire(JsonObjectConst doc, time_t maintenant, uint32_t receptionMs) {
  const char* nom = doc["timezone"] | "";
  if (!nom[0] || strlen(nom) >= sizeof(fuseau.nom) ||
      !doc["utc_offset_seconds"].is<int32_t>()) return false;
  int32_t decalage = doc["utc_offset_seconds"].as<int32_t>();
  if (decalage < -43200 || decalage > 50400 || decalage % 60 != 0) return false;
  const char* regle = trouverRegleFuseau(nom);
  char choisie[128];
  bool complete = regle != nullptr && maintenant > 1700000000;
  if (complete) {
    snprintf(choisie, sizeof(choisie), "%s", regle);
    // Certaines zones ont des exceptions non exprimables en POSIX (ex. Ramadan).
    // Dans ce cas, le decalage courant fourni par l'API fait autorite.
    if (maintenant > 1700000000) {
      setenv("TZ", choisie, 1);
      tzset();
      struct tm locale;
      complete = localtime_r(&maintenant, &locale) && decalageHoraire(locale) == decalage;
    }
  }
  if (!complete) {
    int32_t absolu = decalage < 0 ? -decalage : decalage;
    // Le signe POSIX est inverse du decalage UTC affiche.
    snprintf(choisie, sizeof(choisie), "LOC%c%ld:%02ld",
             decalage < 0 ? '+' : '-', (long)(absolu / 3600),
             (long)((absolu % 3600) / 60));
  }
  if (setenv("TZ", choisie, 1) != 0) return false;
  tzset();
  snprintf(fuseau.nom, sizeof(fuseau.nom), "%s", nom);
  snprintf(fuseau.posix, sizeof(fuseau.posix), "%s", choisie);
  fuseau.regleComplete = complete;
  fuseau.recuMs = receptionMs;
  fuseau.valide = true;
  return true;
}

bool fuseauDisponible(uint32_t maintenantMs) {
  return fuseau.valide && (fuseau.regleComplete ||
         maintenantMs - fuseau.recuMs <= FUSEAU_OFFSET_MAX_MS);
}

const char* libelleMeteo(int code) {
  if (code == 0) return "Ciel degage";
  if (code == 1) return "Plutot degage";
  if (code == 2) return "Partiellement nuageux";
  if (code == 3) return "Couvert";
  if (code == 45 || code == 48) return "Brouillard";
  if (code >= 51 && code <= 55) return "Bruine";
  if (code == 56 || code == 57) return "Bruine verglacante";
  if (code >= 61 && code <= 65) return "Pluie";
  if (code == 66 || code == 67) return "Pluie verglacante";
  if (code >= 71 && code <= 75) return "Neige";
  if (code == 77) return "Grains de neige";
  if (code >= 80 && code <= 82) return "Averses";
  if (code == 85 || code == 86) return "Averses de neige";
  if (code == 95) return "Orage";
  if (code == 96 || code == 99) return "Orage avec grele";

  return "Conditions inconnues";
}

void afficherTexteCentre(
  const char* texte,
  int16_t y,
  uint8_t taille,
  uint16_t couleur
) {
  int16_t largeur = static_cast<int16_t>(strlen(texte) * 6 * taille);
  int16_t x = (tft.width() - largeur) / 2;

  if (x < 0) {
    x = 0;
  }

  tft.setTextSize(taille);
  tft.setTextColor(couleur);
  tft.setCursor(x, y);
  tft.print(texte);
}

// Interface HUD commune aux deux fenetres. Rendu vectoriel sans framebuffer.
const uint16_t HUD_FOND = 0x0843;     // Bleu nuit.
const uint16_t HUD_GRILLE = 0x10C7;
const uint16_t HUD_CYAN = 0x2FDF;
const uint16_t HUD_MAGENTA = 0xF91B;
const uint16_t HUD_BLANC = 0xEFFF;
const uint16_t HUD_GRIS = 0x8496;
const uint16_t HUD_VERT = 0x47F5;
const uint16_t HUD_ROUGE = 0xFAAA;

void dessinerArcHUD(int16_t cx, int16_t cy, int16_t rayon,
                    int16_t debut, int16_t fin, uint16_t couleur) {
  for (int16_t angle = debut; angle < fin; angle += 3) {
    float a = angle * 0.017453293f;
    float b = (angle + 3 < fin ? angle + 3 : fin) * 0.017453293f;
    tft.drawLine(cx + lroundf(cosf(a) * rayon),
                 cy + lroundf(sinf(a) * rayon),
                 cx + lroundf(cosf(b) * rayon),
                 cy + lroundf(sinf(b) * rayon), couleur);
  }
}

// Centre une police GFX selon ses vrais contours et reduit les textes longs.
// Les coordonnees y designent le haut visible, pas la ligne de base GFX.
void texteHUD(const char* texte, int16_t y, uint16_t couleur,
              const GFXfont* police, uint16_t largeurMax) {
  int16_t x1, y1;
  uint16_t largeur, hauteur;
  tft.setFont(police);
  tft.setTextSize(1);
  tft.getTextBounds(texte, 0, 0, &x1, &y1, &largeur, &hauteur);
  if (largeur > largeurMax && police == &FreeSansBold18pt7b) {
    tft.setFont(&FreeSansBold12pt7b);
    tft.getTextBounds(texte, 0, 0, &x1, &y1, &largeur, &hauteur);
  }
  if (largeur > largeurMax) {
    tft.setFont(&FreeSansBold9pt7b);
    tft.getTextBounds(texte, 0, 0, &x1, &y1, &largeur, &hauteur);
  }
  if (largeur > largeurMax) {
    tft.setFont(nullptr);
    tft.getTextBounds(texte, 0, 0, &x1, &y1, &largeur, &hauteur);
  }
  tft.setTextColor(couleur);
  tft.setCursor(120 - largeur / 2 - x1, y - y1);
  tft.print(texte);
  tft.setFont(nullptr);
}

void dessinerCadreHUD(const char* rubrique, uint16_t accent) {
  tft.fillScreen(HUD_FOND);
  tft.setFont(nullptr);
  tft.setTextWrap(false);
  tft.setTextSize(1);

  // Trame discrete sur les flancs ; centre libre autour des valeurs.
  for (int16_t y = 72; y <= 168; y += 12) {
    tft.drawFastHLine(20, y, 12, HUD_GRILLE);
    tft.drawFastHLine(208, y, 12, HUD_GRILLE);
  }
  tft.drawCircle(120, 120, 115, HUD_GRILLE);
  dessinerArcHUD(120, 120, 112, 192, 246, HUD_CYAN);
  dessinerArcHUD(120, 120, 112, 282, 330, HUD_MAGENTA);
  dessinerArcHUD(120, 120, 112, 12, 66, HUD_CYAN);
  dessinerArcHUD(120, 120, 112, 102, 150, HUD_MAGENTA);
  for (int16_t angle = 0; angle < 360; angle += 15) {
    float a = angle * 0.017453293f;
    tft.drawLine(120 + lroundf(cosf(a) * 106),
                 120 + lroundf(sinf(a) * 106),
                 120 + lroundf(cosf(a) * 109),
                 120 + lroundf(sinf(a) * 109), HUD_GRIS);
  }
  afficherTexteCentre(rubrique, 25, 1, HUD_CYAN);
  tft.drawFastHLine(70, 39, 72, HUD_GRILLE);
  tft.drawFastHLine(145, 39, 25, accent);
  // Reperes de visee autour de la valeur principale.
  for (int16_t x = 37; x <= 197; x += 160) {
    tft.drawFastVLine(x, 112, 17, accent);
    tft.drawFastHLine(x == 37 ? x : x - 5, 112, 6, accent);
    tft.drawFastHLine(x == 37 ? x : x - 5, 128, 6, accent);
  }
}

void afficherFraicheurHUD(uint32_t recuMs, const char* source) {
  char texte[32];
  uint32_t minutes = (millis() - recuMs) / 60000;
  snprintf(texte, sizeof(texte), "MAJ %lu MIN", (unsigned long)minutes);
  afficherTexteCentre(source, 205, 1, HUD_GRIS);
  afficherTexteCentre(texte, 217, 1, HUD_CYAN);
}

void dessinerNuage(int16_t cx, int16_t cy, uint16_t couleur) {
  dessinerArcHUD(cx - 14, cy + 2, 8, 90, 260, couleur);
  dessinerArcHUD(cx, cy - 3, 13, 200, 345, couleur);
  dessinerArcHUD(cx + 16, cy + 3, 7, 260, 450, couleur);
  tft.drawFastHLine(cx - 14, cy + 10, 31, couleur);
}

void dessinerIconeMeteo(int code, int16_t cx, int16_t cy) {
  if (code == 0 || code == 1 || code == 2) {
    int16_t sx = code == 2 ? cx + 12 : cx;
    int16_t sy = code == 2 ? cy - 10 : cy;
    int16_t rayon = code == 2 ? 7 : 12;
    tft.drawCircle(sx, sy, rayon, HUD_CYAN);
    tft.drawCircle(sx, sy, rayon - 3, HUD_GRILLE);
    for (int16_t angle = 0; angle < 360; angle += 45) {
      float a = angle * 0.017453293f;
      tft.drawLine(sx + lroundf(cosf(a) * (rayon + 4)),
                   sy + lroundf(sinf(a) * (rayon + 4)),
                   sx + lroundf(cosf(a) * (rayon + 8)),
                   sy + lroundf(sinf(a) * (rayon + 8)), HUD_CYAN);
    }
    if (code != 2) return;
    dessinerNuage(cx - 7, cy + 5, HUD_BLANC);
    return;
  }
  if (code == 45 || code == 48) {
    for (int8_t i = -1; i <= 1; i++) {
      tft.drawFastHLine(cx - 21 + (i == 0 ? 5 : 0), cy + i * 9,
                       38, i == 0 ? HUD_MAGENTA : HUD_CYAN);
    }
    return;
  }
  if ((code >= 71 && code <= 77) || code == 85 || code == 86) {
    for (int16_t angle = 0; angle < 360; angle += 60) {
      float a = angle * 0.017453293f;
      int16_t x = cx + lroundf(cosf(a) * 18);
      int16_t y = cy + lroundf(sinf(a) * 18);
      tft.drawLine(cx, cy, x, y, HUD_CYAN);
      for (int8_t cote = -1; cote <= 1; cote += 2) {
        float b = (angle + 180 + cote * 45) * 0.017453293f;
        tft.drawLine(x, y, x + lroundf(cosf(b) * 7),
                     y + lroundf(sinf(b) * 7), HUD_CYAN);
      }
    }
    return;
  }
  if (code < 0) {
    texteHUD("?", cy - 12, HUD_GRIS, &FreeSansBold18pt7b, 50);
    return;
  }
  dessinerNuage(cx, cy - 6, HUD_BLANC);
  if (code == 3) return;
  if (code >= 95) {
    tft.fillTriangle(cx + 3, cy + 4, cx - 6, cy + 15,
                     cx + 3, cy + 15, HUD_MAGENTA);
    tft.fillTriangle(cx - 3, cy + 13, cx + 6, cy + 13,
                     cx - 3, cy + 23, HUD_MAGENTA);
    return;
  }
  for (int8_t i = -1; i <= 1; i++) {
    tft.drawLine(cx + i * 12, cy + 9, cx + i * 12 - 4, cy + 19, HUD_CYAN);
  }
}

void afficherMeteo() {
  dessinerCadreHUD("ATMOSPHERE / METEO", HUD_MAGENTA);
  texteHUD(config.lieu, 47, HUD_BLANC, &FreeSansBold9pt7b, 178);
  dessinerIconeMeteo(meteo.code, 120, 84);

  char texte[40];
  snprintf(texte, sizeof(texte), "%.1f", meteo.temperature);
  texteHUD(texte, 113, HUD_BLANC, &FreeSansBold18pt7b, 152);
  afficherTexteCentre("CELSIUS", 145, 1, HUD_CYAN);
  texteHUD(libelleMeteo(meteo.code), 160, HUD_BLANC, nullptr, 184);

  tft.fillRoundRect(53, 177, 134, 21, 5, HUD_GRILLE);
  tft.drawRoundRect(53, 177, 134, 21, 5, HUD_MAGENTA);
  snprintf(texte, sizeof(texte), "RESSENTI %.1f C", meteo.ressenti);
  afficherTexteCentre(texte, 184, 1, HUD_BLANC);
  afficherFraicheurHUD(meteo.recuMs, "OPEN-METEO");
}

// Cadran analogique et heure numerique : seule la zone mobile est redessinee.
void dessinerFondHorloge() {
  dessinerCadreHUD("CHRONO / HEURE LOCALE", HUD_MAGENTA);
  texteHUD(config.lieu, 47, HUD_BLANC, &FreeSansBold9pt7b, 178);
  tft.drawCircle(120, 115, 55, HUD_GRILLE);
  dessinerArcHUD(120, 115, 57, 195, 270, HUD_CYAN);
  dessinerArcHUD(120, 115, 57, 15, 90, HUD_MAGENTA);
  for (uint8_t seconde = 0; seconde < 60; seconde++) {
    float a = (seconde * 6 - 90) * 0.017453293f;
    int16_t interieur = seconde % 5 == 0 ? 46 : 51;
    tft.drawLine(120 + lroundf(cosf(a) * interieur),
                 115 + lroundf(sinf(a) * interieur),
                 120 + lroundf(cosf(a) * 53),
                 115 + lroundf(sinf(a) * 53),
                 seconde % 5 == 0 ? HUD_CYAN : HUD_GRIS);
  }
}

void dessinerAiguille(float degres, int16_t rayon, int16_t epaisseur, uint16_t couleur) {
  float a = (degres - 90.0f) * 0.017453293f;
  int16_t x = 120 + lroundf(cosf(a) * rayon);
  int16_t y = 115 + lroundf(sinf(a) * rayon);
  int16_t dx = lroundf(-sinf(a) * epaisseur);
  int16_t dy = lroundf(cosf(a) * epaisseur);
  tft.fillTriangle(120 - dx, 115 - dy, 120 + dx, 115 + dy, x, y, couleur);
  tft.drawLine(120, 115, x, y, couleur);
}

void actualiserHorloge(const struct tm& locale) {
  tft.fillCircle(120, 115, 44, HUD_FOND);
  dessinerAiguille((locale.tm_hour % 12) * 30 + locale.tm_min * 0.5f, 28, 3, HUD_BLANC);
  dessinerAiguille(locale.tm_min * 6 + locale.tm_sec * 0.1f, 40, 2, HUD_CYAN);
  dessinerAiguille(locale.tm_sec * 6, 43, 1, HUD_MAGENTA);
  tft.fillCircle(120, 115, 4, HUD_MAGENTA);
  tft.fillCircle(120, 115, 1, HUD_BLANC);

  char texte[40];
  tft.fillRect(32, 173, 176, 28, HUD_FOND);
  strftime(texte, sizeof(texte), "%H:%M:%S", &locale);
  texteHUD(texte, 173, HUD_BLANC, &FreeSansBold18pt7b, 176);
  static const char* jours[] = {"DIM", "LUN", "MAR", "MER", "JEU", "VEN", "SAM"};
  static const char* mois[] = {"JAN", "FEV", "MAR", "AVR", "MAI", "JUN",
                              "JUL", "AOU", "SEP", "OCT", "NOV", "DEC"};
  tft.fillRect(52, 205, 136, 8, HUD_FOND);
  snprintf(texte, sizeof(texte), "%s %02d %s %04d", jours[locale.tm_wday],
           locale.tm_mday, mois[locale.tm_mon], locale.tm_year + 1900);
  afficherTexteCentre(texte, 205, 1, HUD_GRIS);
  char abreviation[16];
  strftime(abreviation, sizeof(abreviation), "%Z", &locale);
  int32_t decalage = decalageHoraire(locale);
  int32_t absolu = decalage < 0 ? -decalage : decalage;
  snprintf(texte, sizeof(texte), "%.7s UTC%c%02ld:%02ld", abreviation,
           decalage < 0 ? '-' : '+', (long)(absolu / 3600),
           (long)((absolu % 3600) / 60));
  tft.fillRect(52, 217, 136, 8, HUD_FOND);
  afficherTexteCentre(texte, 217, 1, HUD_CYAN);
}

bool recupererMeteo() {
  if (!assurerWiFi(5000)) {
    return false;
  }

  char url[256];

  snprintf(
    url,
    sizeof(url),
    "http://api.open-meteo.com/v1/forecast"
    "?latitude=%.4f&longitude=%.4f"
    "&current=temperature_2m,apparent_temperature,weather_code"
    "&timezone=auto",
    config.latitude,
    config.longitude
  );

  WiFiClient client;
  HTTPClient http;

  http.setConnectTimeout(5000);
  http.setTimeout(5000);

  if (!http.begin(client, url)) {
    Serial.println("Meteo : impossible de preparer la requete.");
    return false;
  }

  int codeHTTP = http.GET();

  if (codeHTTP != HTTP_CODE_OK) {
    Serial.printf("Meteo : echec HTTP (%d).\n", codeHTTP);
    http.end();
    return false;
  }

  String charge = http.getString();
  http.end();

#if ARDUINOJSON_VERSION_MAJOR >= 7
  JsonDocument doc;
#else
  DynamicJsonDocument doc(1024);
#endif

  DeserializationError erreur = deserializeJson(doc, charge);

  if (erreur) {
    Serial.printf(
      "Meteo : reponse JSON invalide (%s).\n",
      erreur.c_str()
    );
    return false;
  }

  if (memoriserFuseauHoraire(doc.as<JsonObjectConst>(), time(nullptr), millis())) {
    Serial.printf("Heure : fuseau %s (%s).\n", fuseau.nom, fuseau.posix);
  }

  JsonObject courant = doc["current"];

  if (courant.isNull() || courant["temperature_2m"].isNull()) {
    Serial.println("Meteo : donnees absentes de la reponse.");
    return false;
  }

  meteo.temperature = courant["temperature_2m"].as<float>();
  meteo.ressenti =
    courant["apparent_temperature"] | meteo.temperature;
  meteo.code = courant["weather_code"] | -1;
  meteo.recuMs = millis();
  meteo.valide = true;

  Serial.printf(
    "Meteo : %.1f C (ressenti %.1f C), code %d.\n",
    meteo.temperature,
    meteo.ressenti,
    meteo.code
  );

  return true;
}

bool meteoDisponible() {
  return meteo.valide &&
         (millis() - meteo.recuMs) <= METEO_MAX_AGE_MS;
}

// Affiche la meteo pendant la duree configuree (displayMeteo) entre deux GIF.
// Un appui sur le bouton tactile ecourte l'attente.
void afficherMeteoTransition() {
  Serial.printf(
    "Meteo : transition (config=%s : %s, lat=%.4f, lon=%.4f, wifi=%d).\n",
    config.wifiConfiguree ? "ok" : "absente",
    configErreur,
    config.latitude,
    config.longitude,
    static_cast<int>(WiFi.status())
  );

  if (!config.wifiConfiguree) {
    Serial.println(
      "Meteo : /config.json absent, invalide ou wifi_ssid vide."
    );
    return;
  }

  if (config.dureeMeteoMs == 0) {
    Serial.println("Meteo : affichage desactive (displayMeteo=0).");
    return;
  }

  // Apres plusieurs echecs, ne pas ralentir chaque transition.
  if ((int32_t)(millis() - meteoProchaineTentativeMs) < 0) {
    return;
  }

  bool cacheFrais = meteo.valide &&
                    (millis() - meteo.recuMs) <= METEO_CACHE_MAX_MS;

  if (!cacheFrais) {
    recupererMeteo();
  }

  if (!meteoDisponible()) {
    Serial.println("Meteo indisponible : affichage ignore.");

    echecsMeteo++;

    if (echecsMeteo >= 3) {
      echecsMeteo = 0;
      meteoProchaineTentativeMs = millis() + METEO_RETRY_DELAY_MS;
      Serial.println(
        "Meteo : pause de 10 minutes apres 3 echecs."
      );
    }

    return;
  }

  echecsMeteo = 0;

  Serial.printf(
    "Meteo affichee pendant %u secondes.\n",
    (unsigned int)(config.dureeMeteoMs / 1000)
  );

  afficherMeteo();

  uint32_t fin = millis() + config.dureeMeteoMs;

  while ((int32_t)(millis() - fin) < 0) {
    if (boutonTactilePresse()) {
      Serial.println("Bouton tactile : fin de la meteo.");
      return;
    }

    delay(TOUCH_POLL_MS);
  }
}

// ============================================================
// Cryptomonnaies (CoinGecko)
// ============================================================

bool heureSynchronisee() {
  return time(nullptr) > 1700000000;  // Apres 2023 : heure valide.
}

bool assurerHeure(uint16_t delaiMaxMs) {
  if (heureSynchronisee()) {
    return true;
  }

  configTzTime(fuseau.valide ? fuseau.posix : "UTC0",
               "pool.ntp.org", "time.cloudflare.com");

  uint32_t debut = millis();

  while (
    !heureSynchronisee() &&
    millis() - debut < delaiMaxMs
  ) {
    delay(200);
  }

  if (!heureSynchronisee()) {
    Serial.println("Heure NTP indisponible (TLS impossible).");
    return false;
  }

  Serial.println("Heure NTP synchronisee.");
  return true;
}

void afficherHeureTransition() {
  if (!config.wifiConfiguree || config.dureeHeureMs == 0) return;
  bool heureValide = heureSynchronisee();
  if (!heureValide && assurerWiFi(5000)) heureValide = assurerHeure(8000);
  uint32_t maintenantMs = millis();
  if (heureValide && (!fuseau.valide || maintenantMs - fuseau.recuMs >= FUSEAU_REFRESH_MS) &&
      (!fuseauTentativeFaite || maintenantMs - fuseauDerniereTentativeMs >= 60000)) {
    fuseauTentativeFaite = true;
    fuseauDerniereTentativeMs = maintenantMs;
    // La resolution du fuseau fonctionne meme avec displayMeteo=0.
    recupererMeteo();
  }

  bool disponible = heureValide && fuseauDisponible(millis());
  struct tm locale;
  time_t utc = time(nullptr);
  if (disponible) disponible = localtime_r(&utc, &locale) != nullptr;
  if (!disponible) {
    dessinerCadreHUD("CHRONO / HEURE LOCALE", HUD_MAGENTA);
    texteHUD(config.lieu, 47, HUD_BLANC, &FreeSansBold9pt7b, 178);
    texteHUD("--:--", 113, HUD_GRIS, &FreeSansBold18pt7b, 152);
    afficherTexteCentre(heureValide ? "FUSEAU INDISPONIBLE" : "ATTENTE SYNCHRO NTP", 160, 1, HUD_ROUGE);
  } else {
    dessinerFondHorloge();
    actualiserHorloge(locale);
    char texte[24];
    strftime(texte, sizeof(texte), "%Y-%m-%d %H:%M:%S", &locale);
    Serial.printf("Heure locale : %s ; fuseau=%s ; regle=%s.\n", texte, fuseau.nom, fuseau.posix);
  }
  uint32_t debut = millis();
  time_t derniereSeconde = utc;
  while (millis() - debut < config.dureeHeureMs) {
    if (boutonTactilePresse()) return;
    utc = time(nullptr);
    if (disponible && utc != derniereSeconde) {
      if (!fuseauDisponible(millis())) return;
      if (localtime_r(&utc, &locale)) actualiserHorloge(locale);
      derniereSeconde = utc;
    }
    delay(TOUCH_POLL_MS);
  }
}

// Conserve les centimes et davantage de decimales pour les petits cours.
void formaterMontant(double valeur, char* sortie, size_t taille) {
  if (taille == 0) return;
  if (!isfinite(valeur) || valeur < 0.0) {
    snprintf(sortie, taille, "--");
    return;
  }
  if (valeur >= 1e12 || (valeur > 0.0 && valeur < 1e-8)) {
    snprintf(sortie, taille, "%.4g", valeur);
    return;
  }
  uint8_t decimales = valeur >= 1.0 ? 2 : valeur >= 0.01 ? 4 :
                      valeur >= 0.0001 ? 6 : 8;
  char brut[48];
  snprintf(brut, sizeof(brut), "%.*f", decimales, valeur);
  const char* point = strchr(brut, '.');
  size_t entiers = point ? static_cast<size_t>(point - brut) : strlen(brut);
  size_t position = 0;
  for (size_t i = 0; brut[i] && position + 1 < taille; i++) {
    if (i > 0 && i < entiers && ((entiers - i) % 3) == 0) {
      sortie[position++] = ' ';
      if (position + 1 >= taille) break;
    }
    sortie[position++] = brut[i];
  }
  sortie[position] = '\0';
}

uint32_t ageCoursCrypto(const Crypto& crypto, time_t maintenant) {
  if (crypto.sourceTimestamp == 0 || maintenant < 1700000000) return UINT32_MAX;
  return maintenant > crypto.sourceTimestamp ?
         static_cast<uint32_t>(maintenant - crypto.sourceTimestamp) : 0;
}

bool cryptoDisponible(const Crypto& crypto) {
  return crypto.valide &&
         ageCoursCrypto(crypto, time(nullptr)) <= CRYPTO_MAX_AGE_MS / 1000;
}

// Une reponse partielle ou mal typee ne doit jamais remplacer un cours par 0.
bool appliquerCoursCrypto(Crypto& crypto, JsonObjectConst cours,
                          time_t maintenant, uint32_t receptionMs) {
  if (!cours["chf"].is<double>() || !cours["usd"].is<double>() ||
      !cours["last_updated_at"].is<uint32_t>()) return false;
  double chf = cours["chf"].as<double>();
  double usd = cours["usd"].as<double>();
  uint32_t timestamp = cours["last_updated_at"].as<uint32_t>();
  if (!isfinite(chf) || !isfinite(usd) || chf <= 0.0 || usd <= 0.0 ||
      maintenant < 1700000000 || timestamp == 0 ||
      static_cast<int64_t>(timestamp) > static_cast<int64_t>(maintenant) + 60 ||
      (maintenant > timestamp && maintenant - timestamp > CRYPTO_MAX_AGE_MS / 1000) ||
      (crypto.valide && timestamp < crypto.sourceTimestamp)) return false;

  crypto.chf = chf;
  crypto.usd = usd;
  crypto.variationValide = cours["chf_24h_change"].is<double>() &&
                          isfinite(cours["chf_24h_change"].as<double>());
  crypto.variation24h = crypto.variationValide ? cours["chf_24h_change"].as<double>() : 0.0;
  crypto.sourceTimestamp = timestamp;
  crypto.recuMs = receptionMs;
  crypto.valide = true;
  return true;
}

void signalerEchecCrypto(uint32_t delaiImposeMs) {
  cryptoErreurReseau = true;
  if (cryptoEchecs < 3) cryptoEchecs++;
  cryptoDelaiTentativeMs = delaiImposeMs ? delaiImposeMs :
    (cryptoEchecs >= 3 ? CRYPTO_RETRY_DELAY_MS : CRYPTO_ERROR_RETRY_MS);
  Serial.printf("CoinGecko : prochain essai dans %lu secondes.\n",
                (unsigned long)(cryptoDelaiTentativeMs / 1000));
}

bool requeteCryptoAutorisee(uint32_t maintenantMs) {
  return !cryptoTentativeFaite ||
    maintenantMs - cryptoDerniereTentativeMs >= cryptoDelaiTentativeMs;
}

// Une seule requete pour toutes les fenetres actives, meme si display = 10 s.
bool recupererCryptos() {
  uint32_t debut = millis();
  if (!requeteCryptoAutorisee(debut)) return false;

  char ids[MAX_CRYPTOS * CRYPTO_ID_MAX] = "";
  for (uint8_t i = 0; i < nombreCryptos; i++) {
    if (cryptos[i].dureeMs == 0) continue;
    if (ids[0]) strlcat(ids, ",", sizeof(ids));
    strlcat(ids, cryptos[i].id, sizeof(ids));
  }
  if (!ids[0]) return false;
  cryptoTentativeFaite = true;
  cryptoDerniereTentativeMs = debut;

  if (!assurerWiFi(5000) || !assurerHeure(8000)) {
    strlcpy(cryptoEtat, "RESEAU / HEURE", sizeof(cryptoEtat));
    signalerEchecCrypto(0);
    return false;
  }

  WiFiClientSecure client;
  client.setCACert(CA_ISRG);
  HTTPClient http;
  http.setConnectTimeout(8000);
  http.setTimeout(8000);
  char url[560];
  snprintf(url, sizeof(url),
    "https://api.coingecko.com/api/v3/simple/price"
    "?ids=%s&vs_currencies=chf,usd&include_24hr_change=true"
    "&include_last_updated_at=true&precision=full", ids);
  if (!http.begin(client, url)) {
    strlcpy(cryptoEtat, "ERREUR HTTPS", sizeof(cryptoEtat));
    signalerEchecCrypto(0);
    return false;
  }
  const char* entetes[] = {"Retry-After"};
  http.collectHeaders(entetes, 1);
  int codeHTTP = http.GET();
  if (codeHTTP != HTTP_CODE_OK) {
    Serial.printf("CoinGecko : echec HTTP (%d).\n", codeHTTP);
    snprintf(cryptoEtat, sizeof(cryptoEtat), "HTTP %d", codeHTTP);
    uint32_t delaiMs = 0;
    if (codeHTTP == 429) {
      long secondes = http.header("Retry-After").toInt();
      // Un Retry-After absent/non numerique impose une pause de 10 minutes.
      if (secondes <= 0) secondes = CRYPTO_RETRY_DELAY_MS / 1000;
      if (secondes < 60) secondes = 60;
      if (secondes > 3600) secondes = 3600;
      delaiMs = static_cast<uint32_t>(secondes) * 1000;
    }
    http.end();
    signalerEchecCrypto(delaiMs);
    return false;
  }
  String charge = http.getString();
  http.end();
#if ARDUINOJSON_VERSION_MAJOR >= 7
  JsonDocument doc;
#else
  DynamicJsonDocument doc(8192);
#endif
  DeserializationError erreur = deserializeJson(doc, charge);
  if (erreur || !doc.is<JsonObject>()) {
    Serial.println("CoinGecko : reponse JSON invalide.");
    strlcpy(cryptoEtat, "JSON INVALIDE", sizeof(cryptoEtat));
    signalerEchecCrypto(0);
    return false;
  }

  time_t maintenant = time(nullptr);
  uint8_t recus = 0;
  uint8_t attendus = 0;
  for (uint8_t i = 0; i < nombreCryptos; i++) {
    Crypto& crypto = cryptos[i];
    if (crypto.dureeMs == 0) continue;
    attendus++;
    if (!appliquerCoursCrypto(crypto, doc[crypto.id].as<JsonObjectConst>(),
                             maintenant, millis())) {
      Serial.printf("%s : cours absent, invalide ou trop ancien.\n", crypto.id);
      continue;
    }
    recus++;
    Serial.printf("CoinGecko %s : %.8f CHF / %.8f USD ; source=%lu ; age=%lu s.\n",
                  crypto.id, crypto.chf, crypto.usd,
                  (unsigned long)crypto.sourceTimestamp,
                  (unsigned long)ageCoursCrypto(crypto, maintenant));
  }
  if (recus == 0) {
    strlcpy(cryptoEtat, "COURS INVALIDES", sizeof(cryptoEtat));
    signalerEchecCrypto(0);
    return false;
  }
  cryptoEchecs = 0;
  cryptoErreurReseau = recus != attendus;
  strlcpy(cryptoEtat, recus == attendus ? "OK" : "REPONSE PARTIELLE", sizeof(cryptoEtat));
  cryptoDelaiTentativeMs = CRYPTO_REFRESH_MS;
  return true;
}

void afficherStatutCrypto(const Crypto& crypto) {
  char texte[40];
  // Efface uniquement le statut pour actualiser l'age sans scintillement.
  tft.fillRect(64, 217, 112, 8, HUD_FOND);
  uint32_t age = ageCoursCrypto(crypto, time(nullptr));
  const char* statut = cryptoErreurReseau ? "CACHE" : age > 120 ? "RETARD" : "COURS";
  if (age < 120) {
    snprintf(texte, sizeof(texte), "%s %lu S", statut, (unsigned long)age);
  } else {
    snprintf(texte, sizeof(texte), "%s %lu MIN", statut, (unsigned long)(age / 60));
  }
  afficherTexteCentre("COINGECKO", 205, 1, HUD_GRIS);
  afficherTexteCentre(texte, 217, 1, age > 120 || cryptoErreurReseau ? HUD_ROUGE : HUD_CYAN);
}

void afficherCrypto(Crypto& crypto) {
  dessinerCadreHUD("MARCHE / CRYPTO", crypto.couleur);
  texteHUD(crypto.nom, 47, HUD_BLANC, &FreeSansBold9pt7b, 178);

  // Embleme en anneaux : le symbole et sa couleur restent configurables.
  tft.drawCircle(120, 83, 17, HUD_GRILLE);
  dessinerArcHUD(120, 83, 19, 205, 350, crypto.couleur);
  dessinerArcHUD(120, 83, 19, 25, 170, HUD_MAGENTA);
  texteHUD(crypto.symbole, 77, crypto.couleur, &FreeSansBold9pt7b, 27);
  tft.drawFastHLine(70, 83, 22, HUD_GRILLE);
  tft.drawFastHLine(148, 83, 22, HUD_GRILLE);

  char montant[24];
  char texte[40];
  formaterMontant(crypto.chf, montant, sizeof(montant));
  texteHUD(montant, 113, HUD_BLANC, &FreeSansBold18pt7b, 152);
  afficherTexteCentre("CHF", 145, 1, HUD_CYAN);
  formaterMontant(crypto.usd, montant, sizeof(montant));
  snprintf(texte, sizeof(texte), "%s USD", montant);
  afficherTexteCentre(texte, 160, 1, HUD_GRIS);

  uint16_t tendance = !crypto.variationValide ? HUD_GRIS :
    (crypto.variation24h >= 0.0 ? HUD_VERT : HUD_ROUGE);
  tft.fillRoundRect(53, 177, 134, 21, 5, HUD_GRILLE);
  tft.drawRoundRect(53, 177, 134, 21, 5, tendance);
  if (crypto.variationValide) {
    snprintf(texte, sizeof(texte), "24H  %+.2f %%", crypto.variation24h);
  } else {
    snprintf(texte, sizeof(texte), "24H  --");
  }
  afficherTexteCentre(texte, 184, 1, tendance);
  afficherStatutCrypto(crypto);
}

void afficherCryptoIndisponible(const Crypto& crypto) {
  dessinerCadreHUD("MARCHE / CRYPTO", crypto.couleur);
  texteHUD(crypto.nom, 47, HUD_BLANC, &FreeSansBold9pt7b, 178);
  texteHUD("--", 113, HUD_GRIS, &FreeSansBold18pt7b, 152);
  afficherTexteCentre("COURS INDISPONIBLE", 160, 1, HUD_ROUGE);
  afficherTexteCentre(cryptoEtat, 184, 1, HUD_GRIS);
  afficherTexteCentre("COINGECKO", 205, 1, HUD_GRIS);
}

void afficherCryptoTransition(Crypto& crypto, uint32_t dureeMs) {
  if (!config.wifiConfiguree || dureeMs == 0) return;
  recupererCryptos();
  bool disponible = cryptoDisponible(crypto);
  if (disponible) afficherCrypto(crypto);
  else afficherCryptoIndisponible(crypto);

  // Poll local uniquement : recupererCryptos gere le quota global d'appels.
  uint32_t debut = millis();
  uint32_t dernierAffichageMs = debut;
  while (millis() - debut < dureeMs) {
    if (boutonTactilePresse()) return;
    bool nouveauCours = recupererCryptos();
    bool encoreDisponible = cryptoDisponible(crypto);
    if (nouveauCours || encoreDisponible != disponible) {
      if (encoreDisponible) afficherCrypto(crypto);
      else afficherCryptoIndisponible(crypto);
      disponible = encoreDisponible;
      dernierAffichageMs = millis();
    } else if (disponible && millis() - dernierAffichageMs >= 1000) {
      afficherStatutCrypto(crypto);
      dernierAffichageMs = millis();
    }
    delay(TOUCH_POLL_MS);
  }
}

// ============================================================
// Recherche des GIF sur la carte SD
// ============================================================

bool estFichierGIF(const char* nom) {
  size_t longueur = strlen(nom);

  if (longueur < 5 || longueur >= GIF_NAME_MAX) {
    return false;
  }

  // Ignorer les fichiers caches et ressources macOS (._eye.gif, etc.).
  if (nom[0] == '.' || nom[0] == '_') {
    return false;
  }

  const char* extension = nom + longueur - 4;

  return extension[0] == '.' &&
         (extension[1] == 'g' || extension[1] == 'G') &&
         (extension[2] == 'i' || extension[2] == 'I') &&
         (extension[3] == 'f' || extension[3] == 'F');
}

// Tri alphabetique : l'ordre de passage des GIF est stable entre deux
// redemarrages de l'ESP32-S2.
void trierGIFs() {
  for (uint8_t i = 1; i < nombreGIFs; i++) {
    char temporaire[GIF_NAME_MAX];

    strncpy(temporaire, listeGIFs[i], GIF_NAME_MAX);
    temporaire[GIF_NAME_MAX - 1] = '\0';

    int8_t j = i - 1;

    while (j >= 0 && strcmp(listeGIFs[j], temporaire) > 0) {
      strncpy(listeGIFs[j + 1], listeGIFs[j], GIF_NAME_MAX);
      listeGIFs[j + 1][GIF_NAME_MAX - 1] = '\0';
      j--;
    }

    strncpy(listeGIFs[j + 1], temporaire, GIF_NAME_MAX);
    listeGIFs[j + 1][GIF_NAME_MAX - 1] = '\0';
  }
}

void scannerGIFs() {
  nombreGIFs = 0;

  File racine = SD.open("/");

  if (!racine) {
    Serial.println("ERREUR : impossible de parcourir la carte SD.");
    return;
  }

  File entree;

  while (nombreGIFs < MAX_GIFS && (entree = racine.openNextFile())) {
    if (!entree.isDirectory()) {
      const char* nom = entree.name();

      // Certains cores renvoient le chemin complet : garder le nom seul.
      while (*nom == '/') {
        nom++;
      }

      if (estFichierGIF(nom)) {
        listeGIFs[nombreGIFs][0] = '/';
        strncpy(listeGIFs[nombreGIFs] + 1, nom, GIF_NAME_MAX - 2);
        listeGIFs[nombreGIFs][GIF_NAME_MAX - 1] = '\0';
        nombreGIFs++;
      }
    }

    entree.close();
  }

  racine.close();

  if (nombreGIFs == MAX_GIFS) {
    Serial.printf(
      "ATTENTION : liste limitee a %u GIF (dossier SD trop charge).\n",
      MAX_GIFS
    );
  }

  trierGIFs();
}

void afficherListeGIFs() {
  Serial.printf("%u GIF trouve(s) sur la carte SD :\n", nombreGIFs);

  for (uint8_t i = 0; i < nombreGIFs; i++) {
    Serial.printf("  [%u] %s\n", i, listeGIFs[i]);
  }
}

// ============================================================
// Ouverture et demarrage de l'animation
// ============================================================

bool lancerGIF(const char* chemin) {
  if (!gif.open(
        chemin,
        ouvrirFichierGIF,
        fermerFichierGIF,
        lireFichierGIF,
        positionnerFichierGIF,
        dessinerGIF
      )) {
    Serial.printf("ERREUR : impossible d'ouvrir %s.\n", chemin);

    // Si le fichier a ete ouvert mais que le GIF est invalide, le fermer
    // pour liberer le descripteur avant de passer au suivant.
    if (gifFile) {
      gifFile.close();
    }

    gifActif = false;
    return false;
  }

  int16_t largeur = gif.getCanvasWidth();
  int16_t hauteur = gif.getCanvasHeight();

  Serial.printf(
    "GIF charge : %s (%d x %d, %u octets)\n",
    chemin,
    largeur,
    hauteur,
    static_cast<unsigned int>(gifFile.size())
  );

  if (largeur > tft.width() || hauteur > tft.height()) {
    Serial.println("ATTENTION : le GIF depasse 240 x 240 et sera coupe.");
  }

  gifOffsetX = (tft.width() - largeur) / 2;
  gifOffsetY = (tft.height() - hauteur) / 2;

  if (gifOffsetX < 0) {
    gifOffsetX = 0;
  }

  if (gifOffsetY < 0) {
    gifOffsetY = 0;
  }

  tft.fillScreen(GC9A01A_BLACK);

  gifActif = true;
  Serial.println("Animation lancee en SPI materiel.");

  return true;
}

// Passe au GIF suivant de la liste. Les fichiers illisibles sont ignores.
bool afficherGIFSuivant() {
  if (nombreGIFs == 0) {
    return false;
  }

  if (gifActif) {
    gif.close();
    gifActif = false;
  }

  uint8_t essais = 0;

  while (essais < nombreGIFs) {
    indexGIF = (indexGIF + 1) % nombreGIFs;
    essais++;

    if (lancerGIF(listeGIFs[indexGIF])) {
      bouclesGIF = 0;

      Serial.printf(
        "GIF suivant (%u/%u).\n",
        (unsigned int)(indexGIF + 1),
        (unsigned int)nombreGIFs
      );
      return true;
    }

    Serial.printf("GIF ignore : %s\n", listeGIFs[indexGIF]);
  }

  Serial.println("ERREUR : aucun GIF lisible sur la carte SD.");
  afficherErreur("ERREUR", "Aucun GIF lisible");

  return false;
}

// ============================================================
// Initialisation
// ============================================================

void setup() {
  Serial.begin(115200);
  delay(3000);

  Serial.println();
  Serial.println("====================================");
  Serial.println(" GC9A01 + SD + GIF + TOUCH - SPI MATERIEL");
  Serial.println("====================================");

  initialiserBoutonTactile();

  pinMode(TFT_CS, OUTPUT);
  pinMode(SD_CS, OUTPUT);

  // Aucun peripherique selectionne au demarrage.
  digitalWrite(TFT_CS, HIGH);
  digitalWrite(SD_CS, HIGH);

  // Bus SPI materiel partage par l'ecran et la carte SD.
  SPI.begin(
    SPI_SCLK,
    SPI_MISO,
    SPI_MOSI
  );

  Serial.println("Initialisation du GC9A01 a 40 MHz...");

  tft.begin(TFT_FREQUENCY);
  tft.setRotation(0);
  tft.fillScreen(GC9A01A_BLACK);

  tft.setTextWrap(false);
  tft.setTextColor(GC9A01A_CYAN);
  tft.setTextSize(2);
  tft.setCursor(42, 110);
  tft.println("Chargement...");

  Serial.println("Initialisation de la carte SD a 10 MHz...");

  if (!SD.begin(SD_CS, SPI, SD_FREQUENCY)) {
    Serial.println("ERREUR : carte SD inaccessible.");
    afficherErreur("ERREUR", "Carte SD inaccessible");
    return;
  }

  Serial.println("Carte SD initialisee.");

  chargerConfiguration();
  demarrerWiFi();

  scannerGIFs();
  afficherListeGIFs();

  if (nombreGIFs == 0) {
    Serial.println(
      "ERREUR : aucun fichier .gif a la racine de la carte SD."
    );
    afficherErreur("ERREUR", "Aucun GIF sur la SD");
    return;
  }

  // Adafruit_GFX utilise les valeurs RGB565 natives de l'ESP32.
  gif.begin(LITTLE_ENDIAN_PIXELS);

  indexGIF = 0;

  if (!lancerGIF(listeGIFs[0])) {
    afficherErreur("ERREUR", "GIF incompatible");
  }
}

// ============================================================
// Lecture en boucle infinie
// ============================================================

void loop() {
  if (!gifActif) {
    delay(1000);
    return;
  }

  // Un appui sur le bouton tactile passe au GIF suivant.
  if (boutonTactilePresse()) {
    Serial.println("Bouton tactile : changement de GIF.");
    afficherGIFSuivant();
    return;
  }

  int delaiFrame = 0;

  // false : ne pas bloquer, le delai est gere plus bas pour pouvoir
  // surveiller le bouton tactile entre deux images.
  if (!gif.playFrame(false, &delaiFrame)) {
    gif.close();
    gifActif = false;

    bouclesGIF++;

    // Le GIF a ete joue entierement : passer au suivant apres
    // le nombre de lectures configure (animetedGif), sinon le relancer.
    if (bouclesGIF >= config.bouclesParGif) {
      Serial.printf(
        "%u lectures terminees : passage automatique au GIF suivant.\n",
        (unsigned int)bouclesGIF
      );

      // Fenetres crypto, dans l'ordre du tableau "cryptos" de
      // /config.json, puis meteo entre deux GIF ; chaque fenetre peut
      // etre ecourtee par un appui tactile.
      for (uint8_t i = 0; i < nombreCryptos; i++) {
        afficherCryptoTransition(cryptos[i], cryptos[i].dureeMs);
      }

      afficherMeteoTransition();
      afficherHeureTransition();

      afficherGIFSuivant();
      return;
    }

    Serial.printf(
      "Lecture %u/%u terminee, redemarrage du GIF.\n",
      (unsigned int)bouclesGIF,
      (unsigned int)config.bouclesParGif
    );

    delay(GIF_RESTART_DELAY_MS);

    if (!lancerGIF(listeGIFs[indexGIF])) {
      afficherErreur("ERREUR", "Redemarrage GIF impossible");
    }

    return;
  }

  uint32_t echeance = millis() + delaiFrame;

  while ((int32_t)(millis() - echeance) < 0) {
    // Pendant l'attente entre deux images, surveiller le bouton tactile.
    if (boutonTactilePresse()) {
      Serial.println("Bouton tactile : changement de GIF.");
      afficherGIFSuivant();
      return;
    }

    delay(TOUCH_POLL_MS);
  }
}
