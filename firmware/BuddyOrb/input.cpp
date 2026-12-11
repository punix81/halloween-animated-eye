#include <Arduino.h>
#include "app.h"

namespace { BoutonAntiRebond bouton; }

void initialiserBoutonTactile() {
#if TOUCH_ACTIVE_LEVEL == TOUCH_ACTIVE_HIGH
  pinMode(TOUCH_PIN, INPUT_PULLDOWN);
#else
  pinMode(TOUCH_PIN, INPUT_PULLUP);
#endif
  bouton.initialiser(digitalRead(TOUCH_PIN) == TOUCH_ACTIVE_LEVEL, millis());
  Serial.printf("Bouton tactile pret sur GPIO%d.\n", TOUCH_PIN);
}

bool boutonTactilePresse() {
  return bouton.lire(digitalRead(TOUCH_PIN) == TOUCH_ACTIVE_LEVEL, millis());
}
