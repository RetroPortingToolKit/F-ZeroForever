# Building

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
