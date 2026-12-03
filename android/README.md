# F-Zero Forever for Android

Native SDL runner and Android launcher, using the same structure as the Sonic
Android ports. The game consumer pins snesrecomp and recomp-ui as submodules;
there is no second engine copy in this project. Android 9 or newer, arm64 or
x86-64, OpenGL ES 2.0. No ROM is bundled.

Install the signed APK and choose your own unmodified F-Zero (USA) `.sfc` or
`.smc`. The importer verifies SHA-256 before atomically replacing the installed
copy and accepts a 512-byte copier header. No broad storage permission is used.

Home, Settings and Mods use native Android widgets with large touch targets.
Fit to screen and adaptive widescreen default on. The portable HD renderer is
available in Mods and defaults off to limit mobile CPU and battery cost.
Crash diagnostics and replay recording default on; the independent Mods switch
remembers an explicit opt-out. Performance diagnostics are separately opt-in.
The desktop GL4 HD backend, desktop shader presets and online lobby UI are not
exposed by this Android launcher.

Touch controls support steering while accelerating/boosting/leaning. Standard
SDL gamepads work alongside touch. Android Back or the upper-right menu pauses
the game and offers resume, quick save, quick load and return to launcher.
The game runs in a separate app process so returning to the launcher and
starting again cannot reuse stale native global state. Native saves and
settings stay in the app's private files directory across APK updates.
Uninstalling the app removes that data, as with other Android apps.

## Build

The shared engine package entry currently supports Windows and Linux. Android
source is retained, but its dependency staging and APK packaging are not wired
to that entry and are not qualified by this migration.
