# Buddy Orb — GIF assets

Place source GIF animations for the project in this folder.

Runtime requirement:
- Copy all the GIFs you want to play to the root of the microSD card.
- Keep the `.gif` extension; file names are free (for example `eye.gif`, `eye_angry.gif`).
- At startup the sketch scans the card root and sorts the GIFs alphabetically.
- Each GIF is played the configured number of times (`animetedGif`, 5 by default), followed by enabled crypto, weather and clock screens.
- Pressing the TTP223 touch button on GPIO6 skips to the next GIF. A network request in progress can delay the switch.
- Maximum 32 GIF files, names up to 62 bytes including the extension. Folders and file names starting with `.` or `_` are ignored.

Recommended format:
- 240 × 240 px. Smaller GIFs are centered; larger GIFs are cropped, not resized.
- The bundled `eye.gif` is 512 × 365 px. Resize a copy to fit the screen if you want to see the whole image.
- Animated GIF
- Optimized file size for smooth playback from microSD
