# F-Zero Forever

*The most tracks, most cups, split screen, up to 4p multiplayer, HD mode 7, for F-Zero.*

**F-Zero Forever is a modern PC conversion of the original SNES anti-gravity racer.**

**Rather than a predictable port of the game, our ambition was to push the game to new heights, with overwhelming amounts of modes and content, and all the technical improvements we could throw at it.**

Our team consists of veteran developers from the RetroPortingToolkit team, and F-Zero modders from the F-Zero Community Grand Prix team. For this special game, we spent over 7 weeks working on new features, daily.

## Android

Install the signed APK from the [Android and Linux release](https://github.com/RetroPortingToolKit/F-ZeroForever/releases/tag/v2.1.0),
then choose your own unmodified F-Zero (USA) `.sfc` or `.smc` ROM. No ROM is included.

The Android launcher has native Home, Settings and Mods pages, touch controls
and standard gamepad support. **Fit to screen** and adaptive widescreen default
on, with saved choices retained. Android Back opens pause, quick save/load and
return to launcher. Portable HD rendering is optional and defaults off on
Android. See [Android features and building](android/README.md).

## F-Zero Forever includes:

## 85 races. 17 cups.

We worked with the community and combined several of the highest quality rom hacks for the game, including: **Community Grand Prix, Astra Velocity, Bower, and MAX**. You can even bring your own rom hacks and create your own races. This is the largest combination of tracks EVER for F-Zero.

> All bundled ROM hack content is included with explicit permission from its authors and creators. AI was not used in any way to modify the ROM hacks or their content. The inclusion of their work in this project should not be taken as a statement of their views on AI.

We made sure to preserve every custom feature that was built for each GP, including **CGP's magnets, jumps, and gravity changes**, with selectable gameplay rules and **Legend difficulty** for another challenge.

<img src="docs/screenshots/11-Bower-Red-Canyon-III.png" width="100%" alt="11 Bower Red Canyon III">

*Bower · Red Canyon III*

<img src="docs/screenshots/12-MAX-Metal-Forest.png" width="100%" alt="12 MAX Metal Forest">

*MAX · Metal Forest*

<img src="docs/screenshots/15-CGP-Rainbow-Road.png" width="100%" alt="15 CGP Rainbow Road">

*CGP · Rainbow Road*

## Twelve cars.

Choose from **twelve CGP machines**: eight additional vehicles and CGP versions of the original four, each with its authored artwork, handling, energy boosts, and exhaust. Explore separate vehicle packs and original-car rebalances, or enable the optional Satellaview machines!

All twelve cars are enabled by default for fresh single-player settings. Existing
profiles keep their saved choices; enable **Mods > CGP vehicles** to add the eight
extra cars. Local and online VS always offer all twelve.

<img src="docs/screenshots/16-CGP-Dragon-Bird.png" width="100%" alt="16 CGP Dragon Bird">

*Dragon Bird · CGP roster*

<img src="docs/screenshots/02-Satellaview-Blue-Thunder.png" width="100%" alt="02 Satellaview Blue Thunder">

*Blue Thunder · Satellaview roster*

## Introducing split-screen and netplay.

We have also added multiplayer! You can play with 2 players via local split-screen, or up to 4 players via online netplay. Each player can compete with their own vehicle, and we made sure that player collisions, bumper traffic, minimaps and race positions work correctly. Configure your players in the launcher, enable **Local Multiplayer**, then choose **VS MODE** on the title screen.

**Multiplayer supports rollback netcode**, LAN discovery, Direct IP, and online lobbies

## So many HD settings.

**HD Mode 7** reconstructs the track perspective with finer sampling at **2×, 4×, or 8× detail**, optional edge smoothing, and GPU rendering for every local player. Start at 2× when tuning performance; higher settings are more demanding.

Pair it with **16:9, 21:9, 32:9, or Fit** widescreen modes, or keep the classic 4:3 view. Presentation rates from **60 to 360 FPS** give high-refresh displays smoother motion, independently of the HD Mode 7 setting.

<img src="docs/screenshots/bs-forest-iii-race.png" width="100%" alt="bs forest iii race">

*Room to see the next corner: Forest III in widescreen.*

[HD Mode 7 options and performance →](docs/HD_MODE7.md)

Visuals are upgraded too: it supports any aspect ratio (including 16:9, 21:9, 32:9), unlimited frame rates, and HD Mode 7. It's the prettiest the game has ever looked.

<img src="docs/screenshots/05-Local-split-screen-ranks-and-minimaps.png" width="100%" alt="05 Local split screen ranks and minimaps">

*Two racers. Two views. One race.*

### Online, with the whole screen to yourself

<img src="docs/screenshots/08-Online-independent-viewport.png" width="100%" alt="08 Online independent viewport">

*Online racing gives each player their own full viewport.*

[Local controls and setup →](docs/LOCAL_CONTROLS_AND_MODS.md) · [Netplay guide →](docs/NETPLAY.md)

## Bring your own races, or make them!

Bring your favorite supported hacks together instead of keeping each in a separate installation. The launcher's **Custom Content importer** accepts **F-Zero Edit projects, ZIP archives, IPS/BPS patches, and supported ROM hacks**, validating and installing compatible content into your library.

Create courses in F-Zero Edit and import them to race, or install a drop-in pack that keeps its **courses, cups, scenery, music, and supported mechanics** together. Track Pack Loader loads compatible installed packs alongside the original courses.

<img src="docs/screenshots/17-Custom-Content-importer.png" width="100%" alt="17 Custom Content importer">

*Import supported content and browse your installed packs.*

**Bring your own soundtrack.** In **Settings > Audio**, choose **Import music
pack...** and select a downloaded ZIP, or **Import music folder...** for an
extracted pack. Stock F-Zero / BS Deluxe MSU-1 packs, including expanded packs
with a different song per course, are supported. Confirm the pack's numbering,
name and whether to use it now, then import. There is no need to rename PCM
files, download a music patch or modify your ROM. The game keeps an installed
copy, so you can delete the download afterward.

The importer also accepts **custom F-Zero Forever packs** using our
`pack.json` format: course packs can include matching music, and music-only
packs can map songs to original and/or custom courses and menu events.
Arbitrary numbering needs these explicit mappings. Choose installed soundtracks
by name in **Settings > Audio**; **Installed pack music** restores the usual
bundled/course-pack choices. Missing songs use SNES music. Explicit menu/event
overrides in Mods are preserved. Imported music packs can be removed in
**Custom Content** without deleting your download, saves or records.

[Music pack format and examples](docs/PACK_FORMAT.md#standalone-soundtracks)

**Already have a compatible pack?** Drop its folder or ZIP into `mods/packs` and restart. BS Satellaview Tracks and Track Pack Loader are mutually exclusive; vehicle options remain separate.

[Installing packs →](mods/README.md) · [Creating and importing content →](docs/PACK_FORMAT.md) · [Supported mechanics and mods →](MODS.md)

## And even more!

- **A soundtrack for every circuit.** Expanded MSU-1 support includes CGP and Astra soundtracks, course music, and menu/event songs in single-player and multiplayer. Missing tracks automatically fall back to SNES music.
- **Records that know what you raced.** Custom-course and vehicle-aware records and ghosts, expanded cup browsing, matching course scenery, and correct vehicle identities.
- **Another shot at that corner.** A save-state browser with thumbnails, twelve numbered slots, a dedicated Quick slot, and bindable keyboard/controller Quick Save and Quick Load shortcuts. Offline rewind lets you step back and try again.
- **Your own combination of mods.** Independent vehicle packs, original-car rebalances, editable gameplay presets, and selectable title-screen artwork.
- **The look you remember—or a new one.** CRT Soft, LCD Grid, Sharp, Warm Composite, and support for custom GLSL shaders.
- **Controls that fit your setup.** SDL gamepad support, configurable keyboard/controller bindings, and host shortcuts.
- **Satellaview on your PC.** Optional BS F-Zero Deluxe courses and vehicles, included with their authors' permission.

<img src="docs/screenshots/09-Save-state-browser.png" width="100%" alt="09 Save state browser">

## A few useful shortcuts

| Action | Keyboard | Gamepad |
| --- | --- | --- |
| Open save-state browser | **F7** | **Select + R** |
| Open offline rewind | **R** | **Select + L** |
| Quick save / quick load | Assign in **Controls → Host Shortcuts** | Assign in **Controls → Host Shortcuts** |

Bindings are customizable. For save slots, shaders, HD Mode 7, music, and configuration details, see the [player guide](docs/PLAYER_GUIDE.md).

## Build something fast

```bash
git clone --recurse-submodules https://github.com/retroportingtoolkit/FZeroSNESRecomp.git
cd FZeroSNESRecomp
git submodule update --init --recursive
```

Source builds use the engine entry from a recursive checkout and the original
**F-Zero (USA)** image. The shared recipe generates both stock and BS Deluxe
native modules, applies the committed permissioned patch in memory and builds
the content importer from source. It never rewrites the input image.

```sh
python snesrecomp/tools/build_game.py --title . --rom /path/to/fzero.sfc --build-dir /path/to/build --cache /path/to/cache --profile quick --jobs 2
```

Use `snesrecomp/tools/package_game.py --help` for the shared release entry.
Generated code, helper binaries, caches and captures belong outside the checkout.
This migration is source-only; desktop release qualification follows integration.
Android source remains present; shared Android packaging is not qualified here.

[Build and validation instructions →](docs/BUILDING.md) · [Contributing →](CONTRIBUTING.md) · [Conversion notes →](CONVERSION.md)

## Help improve the next lap

Found a problem? [Open an issue](https://github.com/retroportingtoolkit/FZeroSNESRecomp/issues) with your build version, platform, enabled mods, and steps to reproduce it.

Reproduce the issue, quit, and run **Collect diagnostics.cmd** (Windows), **Collect diagnostics.sh** (Linux) or **Collect diagnostics.command** (macOS) beside the game. Nothing uploads automatically. Diagnostic archives contain game memory, saves, and local paths; share them privately when appropriate.

[How to collect and replay diagnostics →](docs/DIAGNOSTIC_REPLAY.md)

## The people behind Forever

F-Zero Forever was made primarily as a collaboration between the **RetroPortingToolkit developers** and the creators of the **F-Zero Community Grand Prix ROM hack**.

| Role | Contributors |
| --- | --- |
| **Development** | **GameMaster** — [GitHub](https://github.com/mstan) · [1379.tech](https://1379.tech/) · Discord: `gamemaster` |
| **Design** | **Shokunin** — [GitHub](https://github.com/tetrisgm) · [Twitter](https://twitter.com/tetrisgm) |
| **QA** | **Worthy MF9**, **Fennor**, **MatoLabu** |

Built with **[SNESRecomp](https://github.com/RetroPortingToolKit/snesrecomp)**, **[RetroPortingToolkit](https://retroportingtoolkit.com)**, **[F-Zero CGP](https://romhackplaza.org/romhacks/f-zero-community-grand-prix-cgp-super-nintendo-romhack)**, and **F-Zero VS**. The launcher uses [recomp-ui](https://github.com/RetroPortingToolKit/recomp-ui).

**BS F-Zero Deluxe** is included with permission from **GuyPerfect, Porthor, and PowerPanda**. See [soundtrack attribution](assets/music/CGP_ATTRIBUTION.md) for music credits and provenance. Thank you to the course authors, contributors, and playtesters who help this project grow.

> **Bring your own game.** You need a legally dumped, unmodified **F-Zero (USA)** ROM in `.sfc` or `.smc` format. No ROM is included.

## License

Project code is licensed under the [MIT License](LICENSE), © 2026 Matthew Stanley. Bundled dependencies retain their own licenses, included under `licenses/` in releases. BS F-Zero Deluxe content is included with its authors' permission and is not covered by the project's MIT license.

*F-Zero belongs to Nintendo. No game ROM is distributed with this project.*

Course packs and credits are generated by the shared build from the original
F-Zero image, committed course recipes and the hash-pinned BS Deluxe archive.
BS Deluxe attribution is committed; no BS archive is needed to build. Release packaging uses
`--content-variant with-msu` with the reviewed `cgp` and `astra-velocity` source
archives, or `--content-variant without-msu`. `--package-only` makes the second
edition from the same verified compiled release, without rebuilding.

Existing Android builds use `snesrecomp/tools/build_android.py`; it prepares
generated modules and pinned native sources and accepts a hash-verified
without-MSU desktop package. Existing macOS and Linux AppImage packaging use
the shared packager (`--appimage` on Linux). The game file keeps the product
name **F-Zero Forever** on each desktop platform.

Existing native-domain fixtures remain opt-in with `BUILD_TESTING=ON`.
`FZERO_BUILD_GAME=OFF` keeps the ROM-free units available. Device routing and
global hotkeys are covered by the shared host; local menu tests consume its
canonical seats. The headless domain fixture is a test-only target linked to
the real engine host, not a second shipping launcher.

Included course data is prepared automatically on first Play from the original image selected in the launcher. Releases carry community patches, recordings and credits; no extracted cartridge tiles, palettes or courses are included. Ctrl+F6 cycles the view; Ctrl+F7 cycles presentation rates. Quick save/load bindings are available in Controls.
