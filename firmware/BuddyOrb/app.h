#pragma once
#include "state.h"
#include "logic.h"

bool chargerConfiguration();
void initialiserBoutonTactile();
bool boutonTactilePresse();
void demarrerWiFi();
bool assurerWiFi(uint16_t delaiMaxMs);
bool heureSynchronisee();
bool assurerHeure(uint16_t delaiMaxMs);
bool recupererMeteo();
bool meteoDisponible();
bool afficherMeteoTransition();
bool afficherHeureTransition();
bool recupererCryptos();
bool afficherCryptoTransition(Crypto& crypto, uint32_t dureeMs);

void afficherErreur(const char* ligne1, const char* ligne2);
void afficherMeteo();
void dessinerFondHorloge();
void actualiserHorloge(const struct tm& locale);
void afficherAttenteHeure(bool heureValide);
void afficherCrypto(Crypto& crypto);
void afficherCryptoIndisponible(const Crypto& crypto);
void afficherStatutCrypto(const Crypto& crypto);

void initialiserGIFs();
void jouerAnimations();
