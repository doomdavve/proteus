# Lofoten range promotion

The user approved the full v2 range for default Lofoten. Keep seed 22, world identity
in the registry, music and navigation. The pack content digest changes.
The offline bake is complete. Packaging, regression checks and verification remain.
Done when ordinary Lofoten matches the approved replay and the preview workflow still works.
Next task is P2.
The [open loops](README.md) for G5j, TW2c, villages and shores remain separate.

| Step | Scope | State |
| --- | --- | --- |
| P1 | Bake the v2 range from the ordinary recipe. Preserve explicit control bakes and preview guards. | Done |
| P2 | Ship the pack and matching atlas, add regression coverage and close the contract in the guides. | Open |
| Verify | Run the build, full and worldgen suites, compare captures and check a demo. | Open |

## P1 evidence, 2026-12-18

On macOS arm64, the [recipe commands](PROCEDURAL_WORLD.md#reproducing-and-comparing-worlds)
reproduced the pre-promotion control byte for byte with `--legacy-terrain`. Two ordinary
bakes had identical packs (content SHA-256
`577c6d4d8a821e3726211a208c2938fdbe8c1b7905a8f7a4a0832f30ee72180b`), scenery and
headers. The pack scenery and ground matched `scenery.bin` and `life.h`.
`compare_terrain.py` found 12,063 raised vertices, 27,351 recoloured faces and 3,713
changed ground samples. Navigation, settlements, water and all other pack records matched.
The control atlas and range export reproduced their existing bytes. The six targeted
CTest cases for recipes, packs and terrain passed against the pre-promotion asset.
P2 must exercise preview guards with the promoted pack and keep valid preview checks
on the original base. The helper requires a little-endian host. Cross-toolchain byte
identity and visual verification remain untested here.
