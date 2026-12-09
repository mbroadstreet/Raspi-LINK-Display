# PiTouch Desktop canonical release 0.4.0-desktop.2

Status: PiTouch Phase 1 accepted, including Owner confirmation of clock rendering and cursor hiding at idle on the 3.5-inch screen. This source closeout does not rebuild the accepted ELF or change the installed payload. Do not push, merge or tag without separate Owner approval.

## Source and artifact identity

- Source base: `4b862029e7eadc6a92918d2b0c6c92605fb032f4`.
- Accepted native ELF SHA-256: `fe995cbaf8c048f2da8ff9d505410342ecbfd7f80c345f73f1aba7b46ebc674e`.
- Installed `link-displayctl` SHA-256: `ff841941d0be0149b0d477c39dbeb3a134770d4e6cac1669ff281187180dbe5a`.
- [Exact installed manifest](releases/0.4.0-desktop.2.json) SHA-256: `0db3abc37cda9da6c4ff710b1775b718a0957255263a9ccd8b72a62979f36139`. Runtime package SHA-256: `97d2cc5c5a14f79bf87cbb3c6f5af1fe0bc043fed5ed03e40c1b9fe03a215a77`.

The clean Bullseye ARMv7l `-j1` build reproduced the tested ELF byte-for-byte. Its authentic selection and receipt agree on 1,807 unchanged build inputs (56 source-side files and 1,751 dependency files). The final shipping helper and launcher tests are a post-build overlay, not inputs retroactively attributed to the ELF. Two compressed test fixtures preserve the exact original provenance bytes for the new trusted registry entry. The manifest is preserved byte-for-byte; it does not accept external overrides of the registry or identify this later commit as the as-built source.

The accepted source deduplicates Config handling, bounds the renderer texture cache to 11 replaceable slots, and adds read-only `status --is-active` without changing ordinary status output. The R1 fix rejects invalid `start --desktop --is-active` combinations before desktop error presentation or lifecycle effects. The immutable `BOUNDED_ACCEPTED_BUILDS` registry authenticates the exact desktop.1 and desktop.2 receipt pairs and preserves the prior release's proof compatibility.

## PiTouch verification

| Native suite | Passed |
| --- | ---: |
| Config parser | 294 |
| Font transactions | 188 |
| Renderer cache | 31 |
| Runtime instance guard | 44 |
| Launcher (final registry) | 144 |

The font suite passed with Bullseye's default SDL behavior; renderer creation and destruction balanced at 190 textures each. Guard and launcher fixtures passed under a private runtime sibling after the original unsafe-ancestor refusals were preserved. These tests are separate from live application acceptance.

The installed helper captured genuine release-bound proof. Owned stop and inactive Link status returned exit `0` and silent exit `3`, respectively. The attended cycle proved clock idempotence, clock-to-Link teardown (Chromium, `:0` cursor helper and clock state removed), Link window mapping on `:0` with genuine proof, and Link-to-clock return with a fresh private clock record. PiTouch was left in `mode=clock` at 59.1°C with no throttling. The Owner confirmed correct rendering and cursor hiding at idle. Clock and Studio scripts are separately maintained and are not part of this repository delta.

On PiTouch, `current` selects `releases/0.4.0-desktop.2` and `~/.local/bin/link-displayctl` resolves through it. The previous [desktop.1 closeout](CANONICAL-RELEASE-0.4.0-desktop.1.md) and manifest remain historical records; runtime proofs are audit evidence, not restoration authority. Pihole remains deferred. Exceptional START recovery and its full-driver/exact55 acceptance remain deferred, not passed.
