#include <SPI.h>
#include <SD.h>
#include <Adafruit_GFX.h>
#include <Adafruit_GC9A01A.h>
#include <AnimatedGIF.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>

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
const char* CONFIG_PATH = "/config.json";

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

// Backoff en cas d'echecs repetes (WiFi absent, API injoignable).
uint8_t echecsMeteo = 0;
uint32_t meteoProchaineTentativeMs = 0;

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
  DynamicJsonDocument doc(2048);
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

  strlcpy(config.ssid, ssid, sizeof(config.ssid));
  strlcpy(config.motDePasse, motDePasse, sizeof(config.motDePasse));
  strlcpy(config.lieu, lieu, sizeof(config.lieu));

  config.latitude = latitude;
  config.longitude = longitude;
  config.bouclesParGif = static_cast<uint8_t>(boucles);
  config.dureeMeteoMs = static_cast<uint32_t>(meteoSecondes) * 1000;
  config.wifiConfiguree = (config.ssid[0] != '\0');

  if (config.wifiConfiguree) {
    strlcpy(configErreur, "ok", sizeof(configErreur));
  } else {
    strlcpy(configErreur, "wifi_ssid vide", sizeof(configErreur));
  }

  Serial.printf(
    "Configuration : lieu=%s, position=%.4f/%.4f, "
    "boucles=%u, meteo=%u s, WiFi=%s.\n",
    config.lieu,
    config.latitude,
    config.longitude,
    static_cast<unsigned int>(config.bouclesParGif),
    static_cast<unsigned int>(config.dureeMeteoMs / 1000),
    config.wifiConfiguree ? "configure" : "absent"
  );

  if (!config.wifiConfiguree) {
    Serial.println("ATTENTION : wifi_ssid vide, meteo desactivee.");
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

void dessinerNuage(int16_t cx, int16_t cy, uint16_t couleur) {
  tft.fillCircle(cx - 10, cy + 2, 10, couleur);
  tft.fillCircle(cx + 2, cy - 5, 12, couleur);
  tft.fillCircle(cx + 15, cy + 2, 9, couleur);
  tft.fillRect(cx - 10, cy + 2, 25, 10, couleur);
}

void dessinerIconeMeteo(int code, int16_t cx, int16_t cy) {
  // Soleil.
  if (code == 0 || code == 1) {
    tft.fillCircle(cx, cy, 13, GC9A01A_YELLOW);
    tft.drawLine(cx, cy - 24, cx, cy - 17, GC9A01A_YELLOW);
    tft.drawLine(cx, cy + 17, cx, cy + 24, GC9A01A_YELLOW);
    tft.drawLine(cx - 24, cy, cx - 17, cy, GC9A01A_YELLOW);
    tft.drawLine(cx + 17, cy, cx + 24, cy, GC9A01A_YELLOW);
    tft.drawLine(cx - 17, cy - 17, cx - 12, cy - 12, GC9A01A_YELLOW);
    tft.drawLine(cx + 12, cy + 12, cx + 17, cy + 17, GC9A01A_YELLOW);
    tft.drawLine(cx - 17, cy + 17, cx - 12, cy + 12, GC9A01A_YELLOW);
    tft.drawLine(cx + 12, cy - 12, cx + 17, cy - 17, GC9A01A_YELLOW);
    return;
  }

  // Soleil derriere un nuage.
  if (code == 2) {
    tft.fillCircle(cx + 11, cy - 11, 8, GC9A01A_YELLOW);
    dessinerNuage(cx - 2, cy + 4, GC9A01A_WHITE);
    return;
  }

  if (code == 3) {
    dessinerNuage(cx, cy, GC9A01A_WHITE);
    return;
  }

  if (code == 45 || code == 48) {
    for (int8_t i = -1; i <= 1; i++) {
      tft.drawLine(
        cx - 22,
        cy + i * 10,
        cx + 22,
        cy + i * 10,
        GC9A01A_LIGHTGREY
      );
    }
    return;
  }

  // Neige.
  if ((code >= 71 && code <= 77) || code == 85 || code == 86) {
    tft.drawLine(cx - 16, cy, cx + 16, cy, GC9A01A_CYAN);
    tft.drawLine(cx, cy - 16, cx, cy + 16, GC9A01A_CYAN);
    tft.drawLine(cx - 11, cy - 11, cx + 11, cy + 11, GC9A01A_CYAN);
    tft.drawLine(cx - 11, cy + 11, cx + 11, cy - 11, GC9A01A_CYAN);
    return;
  }

  // Orage.
  if (code >= 95) {
    dessinerNuage(cx, cy - 4, GC9A01A_WHITE);
    tft.drawLine(cx + 2, cy + 8, cx - 4, cy + 16, GC9A01A_YELLOW);
    tft.drawLine(cx - 4, cy + 16, cx + 3, cy + 16, GC9A01A_YELLOW);
    tft.drawLine(cx + 3, cy + 16, cx - 3, cy + 24, GC9A01A_YELLOW);
    return;
  }

  // Pluie, bruine et averses.
  dessinerNuage(cx, cy - 4, GC9A01A_WHITE);

  int16_t longueur = (code >= 51 && code <= 57) ? 7 : 12;

  for (int8_t i = -1; i <= 1; i++) {
    tft.drawLine(
      cx + i * 9,
      cy + 10,
      cx + i * 9 - 3,
      cy + 10 + longueur,
      GC9A01A_BLUE
    );
  }
}

void afficherMeteo() {
  tft.fillScreen(GC9A01A_BLACK);
  tft.setTextWrap(false);

  afficherTexteCentre("METEO", 14, 1, GC9A01A_CYAN);

  uint8_t tailleLieu = strlen(config.lieu) > 12 ? 1 : 2;

  afficherTexteCentre(
    config.lieu,
    tailleLieu == 2 ? 30 : 36,
    tailleLieu,
    GC9A01A_WHITE
  );

  dessinerIconeMeteo(meteo.code, 120, 80);

  char texte[32];

  snprintf(texte, sizeof(texte), "%.1f C", meteo.temperature);
  afficherTexteCentre(texte, 112, 4, GC9A01A_WHITE);

  afficherTexteCentre(
    libelleMeteo(meteo.code),
    154,
    1,
    GC9A01A_CYAN
  );

  snprintf(
    texte,
    sizeof(texte),
    "Ressenti %.1f C",
    meteo.ressenti
  );
  afficherTexteCentre(texte, 176, 1, GC9A01A_LIGHTGREY);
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

      // Meteo entre deux GIF, ecourtee par un appui tactile.
      afficherMeteoTransition();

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
