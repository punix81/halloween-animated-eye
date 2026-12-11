#include <SPI.h>
#include <SD.h>
#include <Adafruit_GFX.h>
#include <Adafruit_GC9A01A.h>
#include <AnimatedGIF.h>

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
    // GIF_LOOPS_PER_FILE lectures, sinon le relancer.
    if (bouclesGIF >= GIF_LOOPS_PER_FILE) {
      Serial.printf(
        "%u lectures terminees : passage automatique au GIF suivant.\n",
        (unsigned int)bouclesGIF
      );

      afficherGIFSuivant();
      return;
    }

    Serial.printf(
      "Lecture %u/%u terminee, redemarrage du GIF.\n",
      (unsigned int)bouclesGIF,
      (unsigned int)GIF_LOOPS_PER_FILE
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
