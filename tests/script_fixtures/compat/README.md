# Compatibility fixtures

Golden save/replay inputs used by the C-01 compatibility tests. They are
intentionally stored as fixed bytes/text so format changes cannot silently
rewrite the backward-compatibility baseline.

| File | Format | Notes |
| --- | --- | --- |
| `vhls_v1.bin` | `VHLS` v1 bundle | world (v1 text), script state (`VSS1` with `legacy_value = 7`), RNG (`VRS1` empty); legacy bundle without optional runtime/metadata sections |
| `vrm1_v1.bin` | `VRM1` v1 metadata | 28 bytes: API 2, source hash `0x0123456789abcdef`, tick 4242 |
| `vls1_v1.bin` | `VLS1` v1 blob | live script state before the shop section: values (`legacy_value = 7`), empty RNG streams, empty `VTS1` runtime, `VRM1` v1 metadata |
| `headless_world_v1.txt`..`headless_world_v4.txt` | `VANGERS_HEADLESS` 1..4 | one Courier actor; v4 carries the world name |
