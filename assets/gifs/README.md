# Buddy Orb — GIF assets

Place source GIF animations for the project in this folder.

Runtime requirement:
- Copy all the GIFs you want to play to the root of the microSD card.
- Keep the `.gif` extension; file names are free (for example `eye.gif`, `eye_angry.gif`).
- At startup the sketch scans the card root and sorts the GIFs alphabetically.
- Each GIF is played the configured number of times (`animetedGif`, 5 by default), followed by enabled crypto, weather and clock screens.
- Pressing the TTP223 touch button on GPIO6 switches to the next GIF immediately.
- Maximum 32 GIF files, names up to 62 characters; folders and hidden files (`._...`) are ignored.

Recommended format:
- 240 x 240 px
- Animated GIF
- Optimized file size for smooth playback from microSD
