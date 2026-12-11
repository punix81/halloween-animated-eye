#pragma once
#include "models.h"

// Etat partage des fenetres ; aucun objet materiel dans ce module.
extern Configuration config;
extern char configErreur[80];
extern Meteo meteo;
extern FuseauHoraire fuseau;
extern uint8_t echecsMeteo;
extern bool meteoTentativeFaite;
extern uint32_t meteoDerniereTentativeMs;
extern uint32_t meteoDelaiTentativeMs;
extern Crypto cryptos[MAX_CRYPTOS];
extern uint8_t nombreCryptos;
extern bool cryptoTentativeFaite;
extern bool cryptoErreurReseau;
extern uint32_t cryptoDerniereTentativeMs;
extern uint32_t cryptoDelaiTentativeMs;
extern uint8_t cryptoEchecs;
extern char cryptoEtat[24];
