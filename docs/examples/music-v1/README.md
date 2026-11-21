# Proposed music v1 package fixture

This minimal contract fixture loads in the AM1 standalone audition. The game
manifest parser rejects its experimental `music.define` and `assets` extension.
See [the draft contract](../../MUSIC_PLUGIN_V1_PROPOSAL.md).

`main.lua` generates two arrangements from one motif at load time. `bank.json` declares
bounded synth voices; it is data constructed through the backend API, not a native library
or an opaque SunVox project. `plugin.json` records the exact bank byte length and SHA-256.
An intentional bank edit requires updating both identity fields. This is an illustrative
composition, with no listening or musical acceptance claimed.
