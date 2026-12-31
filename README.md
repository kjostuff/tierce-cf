<p align="center"><img src="docs/banner.png" alt="Tierce, a note above" width="640"></p>

<h3 align="center">A new life for the first-generation HiBy R3</h3>

<p align="center"><b>Tierce CF</b> is a free custom firmware: a new interface and audio player, written in C, on top of the original kernel and drivers.<br>
⚡ <b>Blazing fast</b> · 🎧 native DSD · 📻 radio and streaming · 🎨 22 themes · ↩️ always reversible</p>

<p align="center"><img src="docs/hero.png" alt="Five Tierce CF screens: artist page, suggestions, now playing, radio, queue"></p>

<p align="center"><b><a href="https://kjostuff.github.io/tierce-cf/">Visit the website</a></b> · <a href="#features">Features</a> · <a href="#themes">Themes</a> · <a href="#build-and-install">Install</a> · <a href="#going-back">Going back</a> · <a href="#limitations">Limitations</a> · <a href="#how-it-was-made">How it was made</a></p>

> [!WARNING]
> **Unofficial project**, not affiliated with or endorsed by HiBy. Flashing a firmware can leave your device unusable: you do it **at your own risk**.
> **Only for the "Bar" version** of the first-generation R3: [check yours first](#check-your-version-first).
> This repository contains no HiBy firmware: you build the image yourself from the official one, with one command.

## Why

<img src="docs/photo.jpg" width="230" align="right" alt="A HiBy R3 running Tierce CF">

The R3 is a lovely little player: small, solid, with a good DAC. Tierce CF gives it the software it deserves.

| | |
|---|---|
| ⚡ **Blazing fast** | Browsing, scrolling and switching screens feel clearly snappier than in the stock interface. A 6,000-track test library is scanned in under 5 seconds and reopens in under 1. |
| 🎯 **Made for its screen** | 360×480, large touch targets, no clutter. |
| 🧭 **All your music in one place** | SD card, your own server, free catalogues and radio, side by side. An icon tells where each song comes from. |
| 🪶 **Light** | The device has 57 MB of RAM. In our measurements the stock player left about 5 MB free; Tierce leaves roughly 27 to 37 MB. |
| ↩️ **Reversible** | The original HiBy interface stays on the device, one menu entry away. |

**An SD card is all you need.** Library, artist pages, Mix and Suggestions all work without a server or an account. Sources you have not set up stay out of the menu.

*Tierce* is the French word for a musical third.

## Features

### 🎵 Your library

<p align="center">
<img src="docs/screenshots/library.png" width="200" alt="Library menu">
<img src="docs/screenshots/albums.png" width="200" alt="Albums">
<img src="docs/screenshots/artist.png" width="200" alt="Artist page">
<img src="docs/screenshots/album.png" width="200" alt="Incomplete album, filled in">
</p>

- Artists, albums, genres, years, folders, `.m3u` / `.m3u8` playlists, favourites, history, and one search for everything
- **Artist pages** from [MusicBrainz](https://musicbrainz.org/): styles, a short Wikipedia text in your language, official links as QR codes, and the discography with your own albums first. Pages are kept on the device and can be refreshed one by one, or fetched for your whole library in one go
- **Tags**: browse your artists by style
- **Complete albums**: only a few tracks of an album on the card? The rest of the track list is shown too. Songs found on your Navidrome server play in the same queue; the others can be searched on Jamendo and Audius

### ✨ Mix and Suggestions

<p align="center">
<img src="docs/screenshots/suggestions_dark.png" width="200" alt="Suggestions">
<img src="docs/screenshots/actions_dark.png" width="200" alt="Song actions, with Mix">
<img src="docs/screenshots/suggestions_flamingo.png" width="200" alt="Suggestions, Flamingo theme">
</p>

- **Mix**: from any song, the queue becomes up to 60 songs in the same styles
- **Suggestions**: songs in the styles you listen to, **starting with the ones you play least**; filter by style, or draw again
- Both use your SD card, plus your Navidrome server if you have one. Suggestions also adds Jamendo once its key is set
- Your listening history is a plain text file that stays on your SD card (a Navidrome server also counts the songs it plays, as with any player)

### 📻 Radio and online music

<p align="center">
<img src="docs/screenshots/radio_dark.png" width="200" alt="Radio, Dark Tierce theme">
<img src="docs/screenshots/radio_paradise.png" width="200" alt="Radio Paradise channels">
<img src="docs/screenshots/radio_explore.png" width="200" alt="World radio directory">
<img src="docs/screenshots/navidrome.png" width="200" alt="Albums on a Navidrome server">
</p>

- **Internet radio**: Radio Paradise (FLAC), Radio France, KEXP, NTS, and the worldwide [Radio Browser](https://www.radio-browser.info/) directory. Save the songs you hear
- **[Navidrome](https://www.navidrome.org/), or any Subsonic-compatible server** (API 1.16.1, token login). Tested with Navidrome; others should work, reports welcome. Browse, stream, download, playlists, favourites. Lists you have already opened are kept on the SD card: they show at once, then update from the server
- **WireGuard** to reach your Navidrome server from any Wi-Fi: your own profile on the SD card, one switch
- **[Jamendo](https://www.jamendo.com/)**: stream, and download where the artist allows it, with your own free API key
- **[Audius](https://audius.co/)**: streaming
- **DLNA** servers on your Wi-Fi *(only tested against a simulated server so far)*

### 🎧 Sound

<p align="center">
<img src="docs/screenshots/np.png" width="200" alt="Now playing">
<img src="docs/screenshots/equalizer_dark.png" width="200" alt="Equalizer">
<img src="docs/screenshots/output.png" width="200" alt="Audio outputs">
<img src="docs/screenshots/filters.png" width="200" alt="DAC filters">
</p>

- FLAC, MP3, WAV, AIFF, M4A (AAC, ALAC), AAC, OGG Vorbis, Opus, WMA, APE, DSD (DSF, DFF)
- **Native DSD** on the wired outputs (DSD64 to DSD512); converted to PCM over Bluetooth and coaxial (DSD64 only)
- **Gapless** between tracks that share the same sample rate
- Headphones (3.5 mm and 2.5 mm balanced), line out, coaxial (S/PDIF), Bluetooth
- **Bluetooth codec menu** (SBC, AAC, aptX, LDAC, and LDAC at its maximum bitrate): see what your headset supports and what is in use, or force one
- Navidrome over Bluetooth: FLAC above 48 kHz is fetched as MP3 320 (the Bluetooth link could not carry it anyway), and Wi-Fi downloads in bursts to leave the shared radio to the headset; wired outputs always get the original file
- 6-band equalizer with presets, ReplayGain, DAC digital filter, and an adjustable **volume limit** to protect your ears
- **USB DAC** mode (tested with Windows 10, 44.1 to 384 kHz)

### ⚙️ The device

<p align="center">
<img src="docs/screenshots/settings.png" width="200" alt="Settings">
<img src="docs/screenshots/settings_playback_coral.png" width="200" alt="Playback settings, Coral theme">
<img src="docs/screenshots/settings_library.png" width="200" alt="Library and online settings">
<img src="docs/screenshots/languages.png" width="200" alt="Languages">
</p>

- Wi-Fi and Bluetooth set up on the device, automatic headset reconnection
- Buttons on wired remotes (centre) and Bluetooth headsets
- Sleep timer, resume on boot, USB mass storage
- **8 languages**, with matching keyboards: English, Français, Deutsch, Español, Italiano, Nederlands, 中文, 日本語
- Firmware update from the menu, with checks before anything is written

## Themes

<p align="center"><img src="docs/themes.png" alt="Now playing in six themes: Neon, Candy, Cobalt, Lagoon, Sunset, Zesty"></p>

**22 themes**, light and dark, plus **your own**: pick a background, a text colour and an accent, the rest is computed and checked for readability.

<p align="center">
<img src="docs/screenshots/home_cobalt.png" width="200" alt="Queue, Cobalt">
<img src="docs/screenshots/artist_sunset.png" width="200" alt="Artist page, Sunset">
<img src="docs/screenshots/albums_lagoon.png" width="200" alt="Albums, Lagoon">
<img src="docs/screenshots/theme_editor.png" width="200" alt="Theme editor">
</p>

<sub>Artists, albums and covers in the screenshots are fictional, except the Jamendo songs shown in Suggestions. Station names, artwork and logos belong to their owners.</sub>

## Build and install

### Check your version first

HiBy made two variants of the first R3. In the **original HiBy interface**, open the **About** screen and look at the character between the two numbers on the *Capacity* line:

| Capacity line | Your device | |
|---|---|---|
| `16.4 GB \| 29.7 GB` (vertical bar) | **Bar version** | supported |
| `16.4 GB / 29.7 GB` (slash) | **Slash version** | **not supported, do not flash** |

If you are not sure, do not flash.

### Build your image: one command

One script does everything: it installs the build tools, downloads the **official firmware from HiBy**, checks it, and makes your `r3.upt`. The first run takes a while (libraries are compiled).

#### On Windows 10 or 11

No Linux knowledge needed. Windows can run a small Debian inside itself (this is called *WSL*).

1. Open the Start menu, type **PowerShell**, right-click it and choose **Run as administrator**.
2. Paste this line, press Enter, then restart the computer if asked:
   ```
   wsl --install -d Debian
   ```
3. Open **Debian** from the Start menu. The first time, choose a user name and a password. Nothing shows while you type the password: that is normal.
4. In that window, paste this line (a right-click pastes) and press Enter:
   ```
   sudo apt update && sudo apt install -y git && git clone https://github.com/kjostuff/tierce-cf ~/tierce-cf && ~/tierce-cf/scripts/build.sh
   ```
5. Answer `yes` to the question about your R3, and type your password if asked.
6. When it says *Done*, open your Windows **Downloads** folder, then **TierceCF**:
   - `r3.upt` is Tierce CF;
   - `original-HiBy\r3.upt` is HiBy's firmware: keep it, it lets you go back.

If WSL refuses to install, virtualisation is probably disabled in your computer's BIOS settings.

#### On Linux (Debian)

```sh
sudo apt install -y git
git clone https://github.com/kjostuff/tierce-cf && cd tierce-cf && ./scripts/build.sh
```

The image is `out/r3.upt`.

> Tested on Debian 13 and on **Windows 10** with WSL.

### Put it on your player

1. Keep a copy of the official `r3.upt` somewhere safe.
2. Copy the Tierce `r3.upt` to the **root** of the SD card (not inside a folder).
3. Charge the battery (50 % or more) and take your headphones off.
4. In the HiBy menu, start the firmware update. Do not touch anything until the player reboots.

### The official firmware

The script downloads it for you. It is no longer linked from HiBy's website, but it is still on [HiBy's Google Drive (V3.7 folder)](https://drive.google.com/drive/folders/1og_LFbAfs0Xk2latWTlWytrUib3XKZ1L). If the automatic download fails, get `r3.upt` from the **`Bar version`** folder and pass it to the script: `./scripts/build.sh /path/to/r3.upt`.

Its SHA-256 is below. Any other file is refused.

```
38f646749055c640f65c959770dbf8b0244623a9d5f677cf3b552e20fae46dd1
```

## Going back

- **Without flashing**: Settings → *Original HiBy interface*, or hold **Previous** while booting. A file named `hiby_stock` on the SD card keeps the HiBy interface.
- **Automatic**: if Tierce crashes three times in two minutes, the device falls back to the HiBy interface.
- **Completely**: flash the official `r3.upt`.
- **Recovery mode**: device off, hold **Volume +** and press **Power**. It installs the `r3.upt` found on the SD card. (The key combination is verified; installing from that screen has not been tried yet.)

## Settings you may want

- **Station logos**: Radio France, KEXP and NTS logos are not included. Put your own images in `radio_logos/<id>.png` (or `.jpg`) on the SD card; the ids are in [`app/radio.c`](app/radio.c).
- **Jamendo** needs a free `client_id` from [devportal.jamendo.com](https://devportal.jamendo.com): Settings → Online.
- **Navidrome**: enter your server address and account in Settings → Online. They are stored in clear text on the device.
- **WireGuard** (to reach Navidrome away from home):
  1. On your WireGuard server, create a profile **for the player only** and download its `.conf` file.
  2. Copy it to the **root** of the SD card, named `wireguard.conf`.
  3. Keep the server address in Tierce CF's Navidrome settings as it is on your home network (for example `http://192.168.1.10:4533`): the tunnel takes you there.
  4. Turn on **WireGuard** in the Wi-Fi screen. The line under it says whether the server answers.

  The profile holds a private key and is stored in clear text on the card: if you lose the card, revoke that profile. If your home has no fixed public address, use a dynamic DNS name as the `Endpoint`, or the profile stops working the day the address changes.

## Limitations

Please read these before flashing.

- **One device only**: HiBy R3, first generation, **Bar version**, built on top of official firmware **3.7**. The *Slash version* uses a different kernel: **do not flash it**. Do not flash it on an R3 Pro, R3 II or any other model either.
- Tested on a **single unit**.
- Translations were written by the AI and have not been reviewed by native speakers.
- Wired remote: volume + and − do not work (disabled in the stock kernel).
- Bluetooth: aptX HD and aptX Low Latency are not available (the stock Bluetooth stack cannot send them). The codec menu has been verified with two headsets.
- Wi-Fi: 2.4 GHz only; no WPA3, no hidden networks, no channels 12 or 13.
- Artist pages and complete albums need Wi-Fi the first time. The first opening of a page often takes 5 to 20 seconds, and can take over a minute when MusicBrainz is busy: the screen then counts down to the next try. The page is then kept on the device.
- Mix and Suggestions are as good as the genres in your files: without genres or artist pages, they fall back to a random draw.
- WireGuard is **not a system-wide VPN** (the stock kernel cannot do that): only the connection to your Navidrome server goes through the tunnel; radios and everything else go out directly. IPv4, one peer. Tested with one server (wg-easy).
- Not verified yet: Bluetooth with a car, headset reconnection after deep sleep, DLNA with a real server, native DSD with real-world files (test signals only).
- The boot fallbacks (holding **Previous**, `hiby_stock` file, three crashes) are tested with a simulation script, not on a real boot.
- DSD512 shows a slight noise at high volume.
- Battery life has not been measured against the stock firmware.
- Line out and coaxial play at full level: **never** use line out with headphones.
- Most source comments and development scripts are in French.

## How it was made

**Claude**, Anthropic's AI model (Sonnet 5.5, then Opus 5.6 since version 3.10), wrote all of Tierce CF's own code in Claude Code: the interface, the audio engine, the build scripts, the translations, the themes, the logo and this README.

It did so **under the direction of the R3's owner**, who decided what to build, judged the design, tried it on the real device and sent it back until it was right. It took long conversations and a lot of testing.

From the project's own logs, 6 to 11 December 2026:

| What | How much |
|---|---|
| Messages from the human director | more than 200 |
| Actions by Claude (commands, file reads and edits, checks) | more than 5,000 |
| Text produced by Claude (code, reasoning, notes, replies) | more than 5 million tokens |
| Commits during development | more than 150 |
| Tierce CF's own code | about 24,000 lines of C and shell |

## For developers

Once `./scripts/build.sh` has run, the libraries are in `deps/` and you can work on the code:

```sh
make -C app -j4                               # build the app only
HIBY_HOST=root@<device> app/tools/deploy.sh   # run a test build without installing it
```

For a root shell over Wi-Fi (key authentication only), pass your public SSH key instead of `-`:

```sh
./tools/build_upt.sh out/official-r3.upt ~/.ssh/id_ed25519.pub out/r3.upt "$(mktemp -d)"
```

Without a key, **no remote access is started**. With one, be aware that the SSH host keys come from the HiBy firmware and are therefore not unique to your device.
The image script only **adds** files to the official root filesystem and fails if anything else differs.

The app is a single static MIPS32 binary (LVGL 9.2, tinyalsa, FFmpeg, Mbed TLS). Boot logic is in [`boot/player`](boot/player).

## Thanks

- **[FW-tool](https://github.com/snoopy112/FW-tool) by snoopy112**: it is how this project started. We used it to unpack the R3 firmware and understand how it is put together, and the build script uses the same filesystem parameters. FW-tool is not included in this repository.
- The Head-Fi community, where the recovery key combination was reported.
- The authors of [LVGL](https://lvgl.io/), [FFmpeg](https://ffmpeg.org/), [Mbed TLS](https://github.com/Mbed-TLS/mbedtls), [tinyalsa](https://github.com/tinyalsa/tinyalsa), [dr_libs](https://github.com/mackron/dr_libs), [stb](https://github.com/nothings/stb) and [TJpgDec](http://elm-chan.org/fsw/tjpgd/), and the people behind [Radio Browser](https://www.radio-browser.info/), [MusicBrainz](https://musicbrainz.org/), the [Cover Art Archive](https://coverartarchive.org/), Wikidata and Wikipedia.

## License

Tierce CF's own code is released under the [MIT License](LICENSE). Third-party components keep their own licenses, see [THIRD_PARTY.md](THIRD_PARTY.md).
HiBy, R3 and other product names belong to their owners.
