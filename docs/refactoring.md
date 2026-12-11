# Buddy Orb : refactoring et validation

Le firmware principal est désormais `firmware/BuddyOrb/BuddyOrb.ino`. Ses 62 lignes initialisent le matériel ; les autres responsabilités sont séparées en modules décrits dans le [guide principal](../README.md#architecture-du-dépôt). Le dossier du sketch correspond à son nom pour l’ouverture dans Arduino IDE.

Corrections couvertes par les tests :

- validation atomique de la configuration, coordonnées numériques finies, durées bornées, doublons crypto ignorés et compatibilité des clés historiques ;
- anti-rebond exigeant 60 ms de stabilité, y compris autour du débordement de `millis()` ;
- tentatives météo et fuseau partagées, cache conservé après une erreur et recul compté sur les appels réels ;
- premier GIF illisible ignoré, erreurs de décodage prises en compte, dernière image affichée pendant la durée demandée et absence de fausse transparence ;
- appui pendant une fenêtre d’information passant au GIF suivant sans dérouler les autres fenêtres ;
- décimales, validité et fraîcheur CoinGecko, changements d’heure en Suisse, décalages fractionnaires et fonctionnement de l’horloge sans météo.

Les cinq exécutables de `tests/run.py` compilent les fichiers de production. Les tests de services simulent uniquement les périphériques et le transport nécessaires. Ils ne reconstruisent plus les fonctions depuis des extraits du sketch.

Le rendu des huit écrans de référence générés sur ordinateur est identique pixel par pixel avant et après extraction du module graphique. L’aperçu d’ensemble porte maintenant le nom Buddy Orb.

La compilation ESP32-S2 / LOLIN S2 Mini passe avec les versions de bibliothèques indiquées dans `platformio.ini`, présentes dans le cache local. L’accès aux archives du registre PlatformIO a renvoyé HTTP 403 dans cet environnement ; la compilation a donc utilisé un fichier de configuration local pointant sur ces mêmes versions déjà disponibles. L’installation depuis un registre vierge n’a pas pu être validée ici.

Sur la carte, le cycle d’affichage et le fuseau `Europe/Zurich` ont été observés après installation ; l’écart du relevé horaire avec l’ordinateur était inférieur à une seconde. La validation ne comprend pas de mesure physique des rebonds du TTP223 : les séquences de rebonds sont testées sur ordinateur.
