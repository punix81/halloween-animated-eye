#include <Arduino.h>
#include "app.h"

bool afficherHeureTransition() {
  if (!config.wifiConfiguree || config.dureeHeureMs == 0) return false;
  bool heureValide = heureSynchronisee();
  if (!heureValide && assurerWiFi(5000)) heureValide = assurerHeure(8000);
  uint32_t maintenantMs = millis();
  if (heureValide && (!fuseau.valide || maintenantMs - fuseau.recuMs >= FUSEAU_REFRESH_MS)) {
    // La resolution du fuseau fonctionne meme avec displayMeteo=0.
    recupererMeteo();
  }

  bool disponible = heureValide && fuseauDisponible(millis());
  struct tm locale;
  time_t utc = time(nullptr);
  if (disponible) disponible = localtime_r(&utc, &locale) != nullptr;
  if (!disponible) {
    afficherAttenteHeure(heureValide);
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
    if (boutonTactilePresse()) return true;
    utc = time(nullptr);
    if (disponible && utc != derniereSeconde) {
      if (!fuseauDisponible(millis())) return false;
      if (localtime_r(&utc, &locale)) actualiserHorloge(locale);
      derniereSeconde = utc;
    }
    delay(TOUCH_POLL_MS);
  }
  return false;
}
