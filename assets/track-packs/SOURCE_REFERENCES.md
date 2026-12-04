# Source-referenced course patches

The shipped BPS files encode runs from the original USA image as source references. Community literals remain in the patch. On first Play the included helper reads the player's original image and prepares the course files automatically. The source IPS files remain development inputs and are not included in release assets or the frozen helper. The Deluxe native-module recipe still uses its original, hash-checked IPS input; both formats produce the same image.

Reproduce a BPS from its matching IPS with the shared engine tool:

```text
python snesrecomp/tools/rom_patch_references.py --rom ORIGINAL_USA.sfc --ips assets/track-packs/cgp.ips --out assets/track-packs/cgp.bps
```

For Deluxe, use `patches/bs-deluxe-usa.ips` and `patches/bs-deluxe-usa.bps`. Original USA SHA-256: `bf16c3c867c58e2ab061c70de9295b6930d63f29f81cc986f5ecae03e0ad18d2`. Each result is checked against the original IPS result, with BPS source, target and patch CRC verification. Authorship and permissions remain in the existing pack credits.

| Patch | BPS SHA-256 | Result SHA-256 |
|---|---|---|
| assets/track-packs/astra-front.bps | `c2b6780e3d8e7c2cfdffd243cffaff5ebf8db462bda5bada05050c7f551de7ae` | `cc49efbc6a338acc45bcd0ea36f5e1d0ef9665d46a3c922b2f82de5aefb2c40b` |
| assets/track-packs/astra-velocity.bps | `ab361bc0885ab91db9ceb4f1a913e4e88d69c44d3561172928ee573280182180` | `575c2636adbb1275bc78a6bfcd46870a31e839aeedf4f2ace7b4970fed02a9bc` |
| assets/track-packs/bower-league.bps | `60dfb4b9b6eef2e3c259dded48a04ac16b8dd2257bee8a2592739f93bde64594` | `8def08ded7d1d526bacdc5bf0e7435c3f2732df7bece51596a16c73d79b3ba47` |
| assets/track-packs/cgp.bps | `7c2175b4d5000a71c4b8f764b9cb9b5c26fa3880edba5eca273eeabc6951c72d` | `25383a9090265e6a4f007dc349fa224b6305c028e899c60069d63dc0bfc5ffb7` |
| assets/track-packs/max-league.bps | `8652eaad51b4827b3bda9218ad0382dfdaea626b48d1a45e9ee6c030d8565eff` | `134f208bf946ee6568c0b4714ae6e2a6acbc255844005e67643d5b7584741c44` |
| patches/bs-deluxe-usa.bps | `ac0d2467b4ccf92e7dfd12ae68c9a95d7b61e2e39a2c39e6b0321d4d12109afe` | `552159a19955e88a8337f7c473ccc53e5dcef15b87daab8e89e1894694542fe6` |
