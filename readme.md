# Shards CE · 1.0

A first-person game for the TI-84 Plus CE by Anthony Cagliano. The game incorporates some horror themes and some puzzle-solving themes. Discretion advised.

**Content warning**: Horror themes, pursuit and darkness.

**Photosensitivity warning**: The game contains flickering and flashing lights. All effects are kept below three flashes per second, but players with photosensitive epilepsy should use caution.

"You left your desk to make coffee. How long have you been gone?"

## Installation

1. Back up your calculator, including any existing SHARDS program and saves.
2. Download the [CE libraries](https://github.com/CE-Programming/libraries). Transfer the library group `clibs.8xg` with [TI Connect CE](https://education.ti.com/en/customer-support/knowledge-base/sofware-apps/product-usage/11492) or load it into CEmu. This build requests GraphX 14, FileIOC 8 and KeypadC 2 through LibLoad.
3. Transfer **SHARDS.8xp**. Launch SHARDS in a CE environment that supports native assembly programs. If your installation cannot run those programs, use CEmu with your own compatible ROM.

No ROM or third-party libraries are bundled.

## Controls

| Key | Action |
| --- | --- |
| Up / Down | Select a menu item or walk forward / backward |
| Left / Right | Turn 11.25° per tap or change a selection |
| Enter | Confirm or interact with the object directly ahead |
| Clear | Save and quit during play, cancel or quit at the title |

Hold any arrow to keep walking or turning. You can steer while walking. Eight taps make a quarter turn. Each walking step covers up to half a tile. Brief messages fade after five seconds. Watch the room for changes.

## Saving

Continue loads the checkpoint in the AppVar `ShrdSav`; back it up to keep your run. A save interrupted partway may leave a `ShrdTmp` AppVar, which the game picks up on its next launch. Checkpoints from earlier versions are not loaded. A failed save offers retry or resume. Timers restart on launch. New Game asks before starting over if there is a checkpoint. Both endings clear the run.

## Building from source

With CEdev 15 on PATH, run `make release` to build SHARDS.8xp and pack it with this readme and ATTRIBUTION.md into `bin/shards.zip`; this needs zip and unzip. `make check-game` runs the host tests, which need a host C compiler with address and undefined behavior sanitizers. See `tests/README.md` for developer checks and spoilers.
