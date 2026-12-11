# Buddy Orb — compagnon d’affichage ESP32-S2

Buddy Orb affiche des animations GIF et des informations utiles sur un écran rond GC9A01 de 240 × 240 pixels : cryptomonnaies, météo et heure locale.
Les animations sont lues depuis une carte microSD sous forme de fichiers GIF, un bouton tactile permet de passer d’un GIF à l’autre, et des fenêtres d’informations s’affichent entre les GIF : les cours des cryptomonnaies configurées (Bitcoin et Ethereum par défaut) puis la météo et l’heure locales.

## Aperçu

Le sketch :

- initialise un écran TFT rond GC9A01 en SPI matériel ;
- initialise une carte microSD sur le même bus SPI ;
- recherche automatiquement tous les fichiers `.gif` à la racine de la carte SD ;
- décode les GIF avec la bibliothèque `AnimatedGIF` ;
- joue chaque GIF entièrement `5` fois, puis affiche les fenêtres des cryptomonnaies configurées (Bitcoin et Ethereum par défaut), puis la météo et un cadran horaire, avant de passer au suivant ;
- change aussi de GIF à chaque appui sur le bouton tactile TTP223 branché sur `GPIO 6` ;
- se connecte au WiFi et récupère la météo avec l’API Open-Meteo (sans clé) et les cours des cryptomonnaies avec CoinGecko (sans clé).

## Matériel nécessaire

- 1 carte compatible ESP32-S2
- 1 écran rond TFT GC9A01 240 × 240 pixels
- 1 module lecteur de carte microSD SPI
- 1 module bouton tactile capacitif TTP223
- 1 carte microSD formatée en FAT32
- Fils Dupont
- Alimentation USB ou alimentation 5 V adaptée à la carte ESP32-S2

## Connexions

Le code utilise un bus SPI matériel partagé entre l’écran et la carte SD.

| Signal | Broche ESP32-S2 | Périphérique |
|---|---:|---|
| MOSI | GPIO 11 | TFT + microSD |
| SCLK | GPIO 12 | TFT + microSD |
| MISO | GPIO 13 | microSD |
| TFT DC | GPIO 9 | écran GC9A01 |
| TFT RST | GPIO 8 | écran GC9A01 |
| TFT CS | GPIO 10 | écran GC9A01 |
| SD CS | GPIO 34 | module microSD |
| Bouton tactile OUT | GPIO 6 | module TTP223 |

Notes importantes :

- L’écran et la carte SD partagent `MOSI`, `SCLK` et, si présent côté écran, `MISO`.
- Chaque périphérique doit avoir son propre `CS`.
- Le module TTP223 est alimenté en `3,3 V` : `VCC` → `3,3 V`, `GND` → `GND`, `OUT` → `GPIO 6`.
- Vérifier la logique de tension de vos modules. La plupart des modules ESP32-S2 utilisent du 3,3 V.
- Si votre module microSD ne fonctionne pas sur GPIO 34, choisissez une autre broche libre et modifiez `SD_CS` dans `firmware/BuddyOrb/settings.h`.

## Bibliothèques Arduino

Installer ces bibliothèques depuis le gestionnaire de bibliothèques Arduino :

- `Adafruit GFX Library`
- `Adafruit GC9A01A`
- `AnimatedGIF` par Larry Bank
- `ArduinoJson` **7.4.3** par Benoît Blanchon

Les bibliothèques suivantes sont généralement incluses avec le support ESP32 Arduino :

- `SPI`
- `SD`

## Préparation de la carte microSD

1. Formater la carte microSD en `FAT32`.
2. Copier un ou plusieurs fichiers GIF à la racine de la carte.
3. Garder l’extension `.gif` ; les noms de fichiers sont libres :

```text
/eye.gif
/eye_angry.gif
/eye_sleepy.gif
```

Au démarrage, le sketch parcourt la racine de la carte et charge tous les fichiers dont l’extension est `.gif`. Ils sont triés par ordre alphabétique, le premier est lu en boucle et chaque appui sur le bouton tactile passe au GIF suivant. Après le dernier fichier, la sélection revient au premier.

Recommandations pour chaque GIF :

- taille idéale : `240 × 240 px` ;
- format : GIF animé ;
- éviter les fichiers trop lourds pour garder une lecture fluide ;
- si le GIF dépasse `240 × 240 px`, il sera coupé par le sketch ;
- maximum `32` GIF à la racine (les dossiers et fichiers cachés type `._eye.gif` sont ignorés).

## Installation avec Arduino IDE

1. Installer Arduino IDE.
2. Installer le support ESP32 dans le gestionnaire de cartes.
3. Ouvrir `firmware/BuddyOrb/BuddyOrb.ino` et conserver tous les fichiers de ce dossier ensemble.
4. Sélectionner la carte ESP32-S2 utilisée.
5. Installer les bibliothèques listées plus haut.
6. Brancher l’ESP32-S2 en USB.
7. Sélectionner le bon port série.
8. Téléverser le sketch.
9. Insérer la carte microSD contenant un ou plusieurs `.gif`.
10. Ouvrir le moniteur série à `115200 bauds` pour vérifier le démarrage.

## Configuration principale

Les broches et les valeurs par défaut sont regroupées dans `firmware/BuddyOrb/settings.h`. Les paramètres utilisateur restent lus depuis `/config.json` sur la carte SD.

```cpp
#define SPI_MOSI 11
#define SPI_SCLK 12
#define SPI_MISO 13

#define TFT_DC   9
#define TFT_RST  8
#define TFT_CS  10

#define SD_CS 34

#define TOUCH_PIN 6
#define TOUCH_ACTIVE_LEVEL TOUCH_ACTIVE_HIGH

const uint32_t TFT_FREQUENCY = 40000000;
const uint32_t SD_FREQUENCY  = 10000000;

const uint16_t GIF_RESTART_DELAY_MS = 10;
const uint8_t GIF_LOOPS_PER_FILE = 5;
const uint16_t TOUCH_DEBOUNCE_MS = 60;
const uint32_t METEO_DUREE_MS = 30000;
const uint32_t HEURE_DUREE_MS = 10000;
const uint32_t CRYPTO_DUREE_MS = 30000;
const uint32_t CRYPTO_REFRESH_MS = 60000;
```

Si vous utilisez d’autres broches, modifiez ces valeurs avant le téléversement.

`GIF_RESTART_DELAY_MS` contrôle la petite pause entre la dernière image du GIF et son redémarrage. La valeur `10` garde une boucle quasiment continue.

`GIF_LOOPS_PER_FILE` est la valeur par défaut du nombre de lectures complètes d’un GIF avant le passage automatique au suivant. Elle est remplacée par le paramètre `animetedGif` de `/config.json` (`5` par défaut).

`METEO_DUREE_MS` est la valeur par défaut de la durée d’affichage de la météo entre deux GIF (`30000 ms`, soit 30 secondes). Elle est remplacée par le paramètre `displayMeteo` de `/config.json`.

`CRYPTO_DUREE_MS` est la valeur par défaut de la durée d’affichage d’une fenêtre crypto (`30000 ms`, soit 30 secondes). Elle est remplacée, pour chaque cryptomonnaie, par le paramètre `display` de `/config.json`.

`CRYPTO_REFRESH_MS` fixe le délai minimal entre deux requêtes groupées CoinGecko (`60000 ms`, soit une minute). La première fenêtre active déclenche une requête pour toutes les cryptos ; les fenêtres suivantes partagent le résultat, même avec `display: 10`. Les appels reprennent lorsque ce délai est écoulé et qu’une fenêtre crypto est affichée.

## Défilement des GIF

Chaque GIF est joué entièrement le nombre de fois défini par `animetedGif` dans `/config.json` (`5` par défaut) avant que le sketch ne passe automatiquement au suivant. Après le dernier fichier, la liste reprend au premier.

Un appui sur le bouton tactile passe immédiatement au GIF suivant et remet le compteur de lectures à zéro.

## Cryptomonnaies : fenêtres configurables

Les cours sont récupérés auprès de **CoinGecko** (gratuit, sans clé) et affichés **entre les GIF et la météo** : après les lectures d’un GIF, une fenêtre s’affiche pour chaque cryptomonnaie du tableau `cryptos` de `/config.json`, dans l’ordre du tableau, puis la météo, puis le GIF suivant démarre. Jusqu’à **10 cryptomonnaies** peuvent être configurées.

- prix en **CHF** (grand format) et en **USD** (secondaire), avec 2 décimales à partir de 1 et 4 à 8 décimales pour les petits cours ;
- variation sur **24 h** (vert si positive, rouge si négative) ;
- interface cyberpunk : anneaux cyan/magenta, emblème de la crypto et chiffres à contours nets ;
- âge du **cours chez CoinGecko** (`COURS … S/MIN`), calculé avec `last_updated_at`, et actualisation groupée au plus une fois par minute pendant les fenêtres crypto ;
- statut `CACHE` après une erreur réseau/API, `RETARD` au-delà de 2 minutes, et `COURS INDISPONIBLE` si aucun cours valide de moins de 15 minutes n’est disponible ;
- variation `24H --` si CoinGecko ne fournit pas de variation, sans inventer un taux nul.

Chaque entrée possède un identifiant CoinGecko (`id`) obligatoire ; `nom`, `symbole`, `couleur` et `display` sont optionnels. Pour les cryptos courantes (Bitcoin, Ethereum, Solana, Cardano, Dogecoin, XRP, Litecoin, Polkadot, Chainlink, BNB, Tether, TRON), le nom, le symbole et la couleur sont fournis automatiquement. Les durées d’affichage se règlent avec `display` (secondes, `30` par défaut, `0` désactive la fenêtre correspondante).

La requête utilise **HTTPS** avec validation des racines Let’s Encrypt (ISRG Root X1/X2) et une synchronisation NTP de l’heure, nécessaire à la vérification du certificat. Aucune donnée personnelle n’est envoyée. La requête `/simple/price` regroupe les identifiants des fenêtres actives, avec `include_last_updated_at=true` et `precision=full`. Les prix non numériques, nuls, négatifs ou datés de plus de 15 minutes sont rejetés. Après une erreur, les cours précédents restent affichables jusqu’à cette limite, avec leur âge réel. Le délai de nouvel essai est de 30 secondes, puis 10 minutes après 3 échecs consécutifs. Une réponse HTTP 429 impose un délai partagé selon `Retry-After` (1 minute à 1 heure ; 10 minutes si absent).

Il s’agit d’une interrogation périodique de l’API, dont les réponses sont elles-mêmes mises en cache par CoinGecko, pas d’un flux boursier instantané. [Documentation CoinGecko : fraîcheur des cours](https://support.coingecko.com/articles/7785031254-how-can-i-determine-if-the-pricing-data-for-the-coin-is-outdated-or-stale). La configuration existante, y compris `ripple` pour XRP et `cardano` pour ADA, reste compatible.

## Météo et WiFi

La météo est récupérée auprès d’**Open-Meteo** (gratuit, sans clé) et affichée après les fenêtres crypto, avant le GIF suivant. La durée d’affichage et le nombre de lectures par GIF sont configurables dans `/config.json` (`30 s` et `5` lectures par défaut). Un appui sur le bouton tactile écourte l’affichage et passe immédiatement au GIF suivant.

### Fichier `/config.json`

Le WiFi, la localisation et le rythme de défilement sont lus au démarrage depuis un fichier `config.json` placé **à la racine de la carte microSD** :

```json
{
  "wifi_ssid": "MonReseauWiFi",
  "wifi_password": "MonMotDePasse",
  "latitude": 46.9480,
  "longitude": 7.4474,
  "lieu": "Berne",
  "animetedGif": 5,
  "displayMeteo": 30,
  "displayHeure": 10,
  "cryptos": [
    { "id": "bitcoin", "display": 30 },
    { "id": "ethereum", "display": 30 },
    {
      "id": "solana",
      "nom": "SOLANA",
      "symbole": "S",
      "couleur": "#14F195",
      "display": 20
    }
  ]
}
```

- `wifi_ssid` / `wifi_password` : réseau WiFi **2,4 GHz** (l’ESP32-S2 ne gère pas le 5 GHz).
- `latitude` / `longitude` : coordonnées du lieu (entre -90 et 90 / -180 et 180).
- `lieu` : texte affiché en haut de l’écran (24 caractères maximum).
- `animetedGif` : nombre de lectures complètes d’un GIF avant de passer au suivant (`1` à `255`, défaut `5`). L’alias `animatedGif` est aussi accepté.
- `displayMeteo` : durée d’affichage de la météo en secondes (`0` à `3600`, défaut `30`). `0` désactive l’affichage de la météo.
- `displayHeure` : durée du cadran horaire après la météo, en secondes (`0` à `3600`, défaut `10`). `0` désactive ce cadran. Cette option est indépendante de `displayMeteo`.
- `cryptos` : tableau des cryptomonnaies à afficher, dans l’ordre du tableau, **10 entrées maximum**. Chaque entrée accepte les clés suivantes :
  - `id` (**obligatoire**) : identifiant CoinGecko en minuscules, chiffres et tirets (`bitcoin`, `ethereum`, `avalanche-2`, `usd-coin`, etc.) ;
  - `nom` (optionnel) : nom affiché en haut de l’écran (19 caractères maximum) ;
  - `symbole` (optionnel) : 1 à 3 caractères affichés dans l’emblème à anneaux néon ;
  - `couleur` (optionnel) : couleur au format `#RRGGBB` (ou `0xRRGGBB`) ;
  - `display` (optionnel) : durée d’affichage en secondes (`0` à `3600`, défaut `30`). `0` désactive la fenêtre de cette crypto.
  - Sans `nom`, `symbole` ni `couleur`, des valeurs par défaut sont déduites de l’identifiant (table de cryptos courantes ou initiale du nom).
  - Forme courte acceptée : `"cryptos": ["bitcoin", "ethereum", "solana"]` (durée `30` s par défaut pour chaque crypto). Les deux formes peuvent être mélangées dans le tableau.
- Sans tableau `cryptos`, les clés historiques `displayBitcoin` et `displayEthereum` restent acceptées et produisent les deux fenêtres Bitcoin puis Ethereum. Un tableau `cryptos` vide désactive toutes les fenêtres crypto.

Un modèle est fourni dans le dépôt : `config.example.json`. Copiez-le sous le nom `config.json` à la racine de la carte SD, puis adaptez les valeurs. Ce fichier n’est pas versionné par git.

Si `config.json` est absent ou invalide, le sketch continue à afficher les GIF normalement et les fenêtres d’informations sont simplement désactivées (message dans le moniteur série). Les valeurs hors limites sont ramenées dans les plages autorisées.

### Affichage

- températures en degrés Celsius ;
- condition météo (ciel dégagé, pluie, neige, orage, etc.) avec une icône vectorielle au trait néon ;
- ressenti ;
- nom du lieu et âge du relevé.

Les fenêtres crypto et météo partagent un habillage de viseur circulaire : fond bleu nuit, anneaux segmentés cyan/magenta et repères périphériques. Les noms et les valeurs longues utilisent automatiquement une police plus petite. Le rendu utilise les primitives Adafruit GFX et les polices fournies avec cette bibliothèque, sans image à charger sur la SD ni framebuffer supplémentaire sur l’ESP32.

![Aperçu des fenêtres crypto et météo cyberpunk, avec données fictives](docs/ui-preview/apercu.png)

L’aperçu est produit à partir des fonctions de dessin du sketch, en 240 × 240 pixels. Les données illustrées sont fictives. Pour le régénérer sur ordinateur avec `g++`, Python, Pillow et une copie de la bibliothèque Adafruit GFX :

```bash
python3 tools/ui-preview/preview.py /chemin/vers/Adafruit-GFX-Library
```

Après `pio run`, le script trouve automatiquement ArduinoJson dans `.pio/libdeps/`. L’option `--arduinojson /chemin/vers/ArduinoJson` permet d’utiliser une copie locale. Le script produit aussi les variantes météo et des cas de textes longs dans `docs/ui-preview/`.

La météo est mise en cache 10 minutes : si plusieurs GIF s’enchaînent rapidement, l’API n’est pas appelée à chaque transition. Le dernier relevé reste utilisable jusqu’à 1 heure.

Notes :

- l’ESP32-S2 se connecte en WiFi station au démarrage, en arrière-plan : le premier GIF démarre sans attendre le réseau ;
- la requête météo utilise HTTP vers `api.open-meteo.com` et n’envoie aucune donnée personnelle ; le mot de passe WiFi reste dans `config.json` sur la carte SD ;
- ne partagez pas la carte SD si elle contient vos identifiants WiFi.

## Cadran horaire local

Après la météo, un cadran cyberpunk affiche les aiguilles des heures, minutes et secondes, l’heure numérique au format 24 h, la date en français et le décalage UTC. Le lieu provient de `lieu` dans `/config.json`.

![Cadran horaire cyberpunk, exemple fictif](docs/ui-preview/horloge.png)

Aucun nouveau paramètre de localisation n’est nécessaire : `latitude` et `longitude` servent à résoudre le fuseau via `timezone=auto` d’[Open-Meteo](https://open-meteo.com/en/docs). Avec les coordonnées de l’exemple, le fuseau renvoyé est `Europe/Zurich`. L’horloge système est synchronisée en UTC par NTP ; les règles du fuseau sont appliquées à la conversion d’affichage, sans modifier les timestamps utilisés pour CoinGecko.

La durée se règle avec `"displayHeure": 10`. Les configurations existantes sans cette clé activent automatiquement le cadran pendant 10 secondes. `0` le désactive. Un appui tactile écourte son affichage. Le cadran fonctionne aussi avec `displayMeteo: 0` ou une liste `cryptos` vide.

Les règles POSIX intégrées dans `firmware/BuddyOrb/timezone_rules.h` proviennent de la base IANA **2026f**, dans le domaine public. Elles permettent notamment de passer automatiquement entre CET et CEST, même hors connexion après la première résolution du fuseau. Le fuseau est revalidé toutes les 10 minutes lorsqu’une fenêtre météo ou horaire est présentée. Certaines exceptions politiques/calendaires ne s’expriment pas en POSIX : si la règle locale ne correspond pas au décalage courant de l’API, ce décalage est utilisé temporairement, avec une validité maximale d’une heure. Une absence d’heure NTP ou de fuseau fiable affiche un état d’attente, sans supposer un décalage à partir de la seule longitude.

Pour régénérer la table à partir d’un système Linux disposant de `tzdata` :

```bash
python3 tools/timezones/generate.py /usr/share/zoneinfo
```

Le cadran continue de compter les secondes entre les synchronisations ; aucune requête réseau n’est envoyée à chaque seconde. Seules les aiguilles et les chiffres sont redessinés pendant son affichage.

## Bouton tactile TTP223

Le module TTP223 délivre un niveau `HIGH` tant que le pad est touché. Chaque appui confirmé passe au GIF suivant de la liste alphabétique ; après le dernier fichier, la sélection revient au premier.

- `TOUCH_PIN` : broche du signal `OUT` du module (`6` par défaut).
- `TOUCH_ACTIVE_LEVEL` : `TOUCH_ACTIVE_HIGH` par défaut. Utiliser `TOUCH_ACTIVE_LOW` si le module est configuré en sortie active basse.
- `TOUCH_DEBOUNCE_MS` : anti-rebond, `60 ms` par défaut.
- Le bouton est surveillé entre deux images du GIF : la réaction est rapide même si le GIF contient des images lentes.

Câblage du module :

```text
TTP223 VCC -> 3,3 V
TTP223 GND -> GND
TTP223 OUT -> GPIO 6
```

Les GIF illisibles sont ignorés : le sketch essaie automatiquement le fichier suivant.

## Architecture du dépôt

```text
BuddyOrb/
├── firmware/BuddyOrb/
│   ├── BuddyOrb.ino          # démarrage matériel et boucle Arduino
│   ├── settings.h           # broches, limites et valeurs par défaut
│   ├── models.h             # structures de données sans dépendance matérielle
│   ├── state.h / state.cpp  # état partagé des fenêtres
│   ├── app.h                # interfaces entre les modules
│   ├── logic.h / logic.cpp  # cours, fuseaux, temporisations et anti-rebond
│   ├── config_logic.cpp     # validation atomique du JSON et compatibilité
│   ├── configuration.cpp    # lecture de config.json depuis la SD
│   ├── render.cpp           # dessin des écrans GC9A01
│   ├── gif_player.cpp       # fichiers SD, décodage et défilement
│   ├── input.cpp            # bouton tactile
│   ├── network.cpp          # WiFi et synchronisation NTP
│   ├── weather.cpp          # cache et requêtes météo/fuseau partagés
│   ├── crypto.cpp           # requêtes groupées CoinGecko et transitions
│   ├── clock.cpp            # affichage périodique de l’horloge
│   ├── certificates.h       # racines TLS CoinGecko
│   └── timezone_rules.h     # table IANA vers POSIX générée
├── assets/gifs/             # animations à copier à la racine de la SD
├── docs/ui-preview/         # aperçus avec données fictives
├── tests/native/            # tests compilés contre les vrais modules
├── tools/                   # rendu sur ordinateur et génération des fuseaux
├── platformio.ini           # cible LOLIN S2 Mini et dépendances épinglées
└── config.example.json      # modèle à copier sur la SD
```

Les fonctions de validation, de calcul et d’anti-rebond n’accèdent pas au matériel. Les tests les compilent directement, ainsi que les modules de transition de l’horloge et du lecteur GIF avec des périphériques simulés. Le générateur d’aperçus utilise le même `render.cpp` que l’ESP32.

Le fichier `/config.json` sur la carte SD et les GIF existants restent compatibles. Les alias `animetedGif`/`animatedGif` et les anciennes clés `displayBitcoin`/`displayEthereum` sont conservés. Les coordonnées doivent être des nombres finis ; une configuration invalide ne remplace pas partiellement l’état courant. Les identifiants crypto invalides et les doublons sont ignorés. Les noms de GIF sont limités à 62 caractères pour réserver la place du `/` initial dans le chemin.

L’anti-rebond exige maintenant un signal stable pendant 60 ms. Un appui pendant une fenêtre d’information interrompt toute la séquence restante et passe au GIF suivant. Un premier GIF illisible est ignoré au démarrage et une erreur de décodage fait passer au fichier suivant. Après une absence d’animation lisible, un appui tactile relance le scan de la SD. La météo et le fuseau partagent un délai de nouvel essai de 30 secondes, porté à 10 minutes après trois échecs réels, sans cacher un relevé encore valable.

## Compilation et téléversement avec PlatformIO

```bash
pio run
pio run -t upload --upload-port /dev/ttyACM0
pio device monitor --port /dev/ttyACM0
```

La cible est la **LOLIN S2 Mini**, avec ESP32 Arduino 2.0.14 et C++17. `platformio.ini` fixe les versions du support ESP32 et des bibliothèques utilisées. La première compilation télécharge ces dépendances. Les fichiers de compilation restent dans `.pio/`, ignoré par Git. Aucun mot de passe WiFi n’est compilé dans le firmware.

## Dépannage

### Message : `Carte SD inaccessible`

- Vérifier le câblage `MOSI`, `MISO`, `SCLK` et `SD_CS`.
- Vérifier que la carte est formatée en FAT32.
- Tester une autre carte microSD.
- Réduire `SD_FREQUENCY` à `4000000` si le module SD est instable.

### Message : `Aucun GIF sur la SD`

- Vérifier qu’au moins un fichier `.gif` est à la racine de la carte microSD.
- Vérifier l’extension réelle du fichier (éviter `eye.gif.gif`, fréquent sous Windows si les extensions sont masquées).
- Le fichier doit se trouver à la racine, pas dans un sous-dossier.

### Le bouton tactile ne change pas de GIF

- Vérifier `VCC`, `GND` et `OUT` du module TTP223 (`OUT` sur `GPIO 6`).
- Vérifier dans le moniteur série que la ligne `Bouton tactile pret sur GPIO6` s’affiche.
- Si le module est configuré en sortie active basse, passer `TOUCH_ACTIVE_LEVEL` à `TOUCH_ACTIVE_LOW`.
- Vérifier qu’au moins deux fichiers `.gif` sont présents sur la carte SD.

### Un GIF n’apparaît pas dans la liste

- L’extension doit être `.gif` (minuscules ou majuscules acceptées).
- Les dossiers et fichiers cachés (`._...`) sont ignorés.
- La liste est limitée à `32` GIF et triée par ordre alphabétique.

### Le GIF ne passe pas au suivant automatiquement

- Vérifier `animetedGif` dans `/config.json` (`5` par défaut).
- Le passage n’a lieu qu’à la fin d’une lecture complète du GIF ; un GIF long peut mettre du temps.
- Un appui sur le bouton tactile force immédiatement le passage au suivant.

### La météo ne s’affiche pas

- Vérifier que `/config.json` est à la racine de la carte microSD, avec `wifi_ssid`, `latitude` et `longitude`.
- Vérifier que le réseau WiFi est en **2,4 GHz** et que le signal porte à l’emplacement du montage.
- Consulter le moniteur série : `Configuration chargee`, `WiFi connecte`, `Meteo : ...`.
- Vérifier que `displayMeteo` est supérieur à `0` dans `/config.json` (`0` désactive l’affichage).
- La météo n’apparaît qu’entre deux GIF, après `animetedGif` lectures d’un GIF.
- Un appui sur le bouton tactile passe au GIF suivant sans attendre la météo.
- Vérifier que `config.json` est un JSON valide (virgules, guillemets, pas de commentaires).
- Si le log indique `EmptyInput`, le fichier est vide : recopiez son contenu depuis `config.example.json`.

### Les fenêtres crypto ne s’affichent pas

- Vérifier que le tableau `cryptos` de `/config.json` contient au moins une entrée avec un `id` valide et un `display` supérieur à `0` (`0` désactive la fenêtre concernée).
- Les fenêtres apparaissent entre les GIF et la météo, après `animetedGif` lectures d’un GIF, dans l’ordre du tableau `cryptos`.
- Consulter le moniteur série : `Heure NTP synchronisee`, `BITCOIN : ...`, `SOLANA : ...`, `... : echec HTTP (429)`, et la liste `Cryptos : N fenetre(s)`.
- Une erreur `429` indique une limite temporaire de l’API CoinGecko : attendre quelques minutes (le sketch respecte `Retry-After`, ou patiente 10 minutes si ce délai est absent).
- Vérifier que le réseau WiFi est en **2,4 GHz** et que l’accès Internet fonctionne.
- L’heure doit être synchronisée par NTP pour valider le certificat HTTPS.

### Écran noir

- Vérifier `TFT_CS`, `TFT_DC`, `TFT_RST`, `MOSI` et `SCLK`.
- Vérifier que l’écran est bien un modèle GC9A01.
- Tester une fréquence plus basse pour l’écran, par exemple `27000000`.

### Animation lente ou saccadée

- Utiliser un GIF plus léger.
- Réduire le nombre d’images ou la taille du fichier.
- Utiliser une carte microSD plus rapide.
- Garder le GIF à `240 × 240 px` maximum.

## Notes techniques

- L’écran est initialisé à `40 MHz`.
- La carte SD est initialisée à `10 MHz`.
- Tous les GIF de la racine sont détectés au démarrage et triés alphabétiquement.
- Le bouton TTP223 est lu en digital avec un anti-rebond de `60 ms`.
- Le délai entre deux images est géré par le sketch pour rester réactif au bouton tactile.
- Chaque GIF est relancé à la fin de chaque lecture ; après `animetedGif` lectures, les fenêtres des cryptos configurées s’affichent dans l’ordre du tableau, puis la météo, puis le GIF suivant démarre.
- La configuration WiFi, la position, le nombre de lectures par GIF, la liste des cryptos et les durées d’affichage sont lues dans `/config.json` sur la carte SD au démarrage.
- La météo provient d’Open-Meteo en HTTP (données publiques, aucune clé ni donnée personnelle envoyée) et est mise en cache 10 minutes.
- Les cours des cryptomonnaies proviennent de CoinGecko en HTTPS (racines ISRG Root X1/X2, heure synchronisée par NTP), via une requête groupée au plus par minute pendant les fenêtres crypto. L’âge affiché vient du timestamp CoinGecko ; les valeurs de plus de 15 minutes ne sont plus affichées.
- Le rendu utilise `drawRGBBitmap()` ligne par ligne pour limiter la mémoire utilisée.

## Vérification des cours et de l’heure sur ordinateur

Les tests de régression exécutent le formatage, la validation des réponses JSON, le calcul de l’âge, le délai partagé et le recul après erreur en compilant les modules réels du firmware :

```bash
python3 tests/run.py
# Ou avec une copie locale de la bibliothèque :
python3 tests/run.py --arduinojson /chemin/vers/ArduinoJson
```

Les tests de configuration couvrent les types invalides, la compatibilité des clés historiques, les doublons et les durées bornées. Ceux du lecteur GIF et du bouton couvrent les erreurs de décodage, la dernière image et les rebonds. Les tests du cadran couvrent aussi les changements d’heure en Suisse, les décalages fractionnaires, les fuseaux de l’hémisphère sud, le fonctionnement sans écran météo et l’expiration du décalage de secours.

Ils nécessitent `g++`, Python et ArduinoJson 7. Aucun accès réseau ni matériel n’est utilisé.

## Licence

Ajoutez la licence de votre choix avant de publier le dépôt.  
Pour un projet personnel open source simple, une licence `MIT` est souvent suffisante.
