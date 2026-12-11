#include <Arduino.h>
#include <SD.h>
#include <AnimatedGIF.h>
#include "app.h"
#include "hardware.h"

namespace {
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


static uint16_t lignePixels[240];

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

void dessinerGIF(GIFDRAW* dessin) {
  uint8_t* source = dessin->pPixels;
  uint16_t* palette = dessin->pPalette;

  int16_t positionX = dessin->iX + gifOffsetX;
  int16_t positionY = dessin->iY + dessin->y + gifOffsetY;
  int16_t largeur = dessin->iWidth;

  if (largeur <= 0 || positionY < 0 || positionY >= tft.height()) {
    return;
  }

  if (positionX < 0 || positionX >= tft.width()) {
    return;
  }

  if (positionX + largeur > tft.width()) {
    largeur = tft.width() - positionX;
  }

  // Disposal method 2 : restaurer la couleur de fond.
  if (dessin->ucDisposalMethod == 2 && dessin->ucHasTransparency) {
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

      if (nomGIFValide(nom)) {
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

} // namespace

void initialiserGIFs() {
  scannerGIFs();
  afficherListeGIFs();
  if (nombreGIFs == 0) {
    afficherErreur("ERREUR", "Aucun GIF sur la SD");
    return;
  }
  gif.begin(LITTLE_ENDIAN_PIXELS);
  indexGIF = 0;
  if (!lancerGIF(listeGIFs[0]) && !afficherGIFSuivant()) {
    afficherErreur("ERREUR", "Aucun GIF lisible");
  }
}

void jouerAnimations() {
  if (!gifActif) {
    if (boutonTactilePresse()) initialiserGIFs();
    delay(TOUCH_POLL_MS);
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
  int resultat = gif.playFrame(false, &delaiFrame);
  if (resultat < 0) {
    Serial.println("GIF : erreur de decodage, passage au suivant.");
    afficherGIFSuivant();
    return;
  }
  // Respecte aussi la duree de la toute derniere image avant la transition.
  uint32_t debutFrame = millis();
  while (millis() - debutFrame < static_cast<uint32_t>(delaiFrame > 0 ? delaiFrame : 0)) {
    if (boutonTactilePresse()) { afficherGIFSuivant(); return; }
    delay(TOUCH_POLL_MS);
  }
  if (resultat == 0) {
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
      bool annule = false;
      for (uint8_t i = 0; i < nombreCryptos && !annule; i++) {
        annule = afficherCryptoTransition(cryptos[i], cryptos[i].dureeMs);
      }
      if (!annule) annule = afficherMeteoTransition();
      if (!annule) afficherHeureTransition();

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
      afficherGIFSuivant();
    }

    return;
  }

}
