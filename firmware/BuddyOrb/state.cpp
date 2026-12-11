#include "state.h"

Configuration config;
char configErreur[80] = "non chargee";
Meteo meteo;
FuseauHoraire fuseau;
uint8_t echecsMeteo = 0;
bool meteoTentativeFaite = false;
uint32_t meteoDerniereTentativeMs = 0;
uint32_t meteoDelaiTentativeMs = 30000;
Crypto cryptos[MAX_CRYPTOS];
uint8_t nombreCryptos = 0;

// Le quota et le delai de reessai sont partages par toutes les cryptos.
bool cryptoTentativeFaite = false;
bool cryptoErreurReseau = false;
uint32_t cryptoDerniereTentativeMs = 0;
uint32_t cryptoDelaiTentativeMs = CRYPTO_REFRESH_MS;
uint8_t cryptoEchecs = 0;
char cryptoEtat[24] = "ATTENTE RESEAU";
