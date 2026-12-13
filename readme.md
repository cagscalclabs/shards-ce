# Shards CE · 0.9.0 beta

A first-person puzzle game for the TI-84 Plus CE by Anthony Cagliano.

You left your desk to make coffee. How long have you been gone?

## Installation

1. Back up your calculator, including any existing SHARDS program and saves.
2. Download the [CE libraries](https://github.com/CE-Programming/libraries). Transfer the library group `clibs.8xg` with [TI Connect CE](https://education.ti.com/en/customer-support/knowledge-base/sofware-apps/product-usage/11492) or load it into CEmu. This build requests GraphX 14, FileIOC 8 and KeypadC 2 through LibLoad.
3. Transfer **SHARDS.8xp**. Launch SHARDS in a CE environment that supports native assembly programs. If your installation cannot run those programs, use CEmu with your own compatible ROM.

The ZIP also contains **SHARDS.8ek**, an experimental Flash application build for development. Its installation and execution are unverified. Use the program above for beta testing. No ROM or third-party libraries are bundled.

## Controls

| Key | Action |
| --- | --- |
| Up / Down | Select a menu item or walk forward / backward |
| Left / Right | Turn 11.25° per tap or change a selection |
| Enter | Confirm or interact with the object directly ahead |
| 2nd | Toggle the cipher plate when available |
| Clear | Save and quit during play, cancel or quit at the title |

Hold any arrow to keep walking or turning. You can steer while walking. Eight taps make a quarter turn. Each walking step covers up to half a tile. If the compass appears, cyan points to the closest missing shard and gold points to a Trace. Watch the lower line for prompts.

## Saving

Continue loads the newest valid checkpoint. The game alternates between the AppVars `ShrdA09` and `ShrdB09` and can import an older `ShrdGrid` save. Keep both slots when backing up. A failed save offers retry or resume. Timers restart on launch. New Game asks before starting over if there is a checkpoint. Both endings clear the run.

## Beta status

The program has been tested in CEmu. Physical calculator testing is pending. Please report the calculator or emulator version, OS, build, floor and last few actions when reporting a problem. The game contains pursuit, darkness and a glitching doorway.

## Building from source

With CEdev 15 on PATH, run `make package` to run the host tests and create the ZIP in `bin/`. This also requires a host C compiler with address and undefined behavior sanitizers, zip and unzip. See `tests/README.md` for developer checks and spoilers.
