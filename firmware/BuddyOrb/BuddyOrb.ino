// Buddy Orb — ESP32-S2 / GC9A01 / microSD / TTP223.
// Point d'entree Arduino : orchestration materielle uniquement.
#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include "app.h"
#include "hardware.h"

void setup() {
  Serial.begin(115200);
  delay(3000);

  Serial.println();
  Serial.println("====================================");
  Serial.println(PROJECT_NAME);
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

  initialiserGIFs();
}

void loop() { jouerAnimations(); }
