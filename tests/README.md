# Shards development checks

The default CEdev 15 build (`make`) creates the compressed program `bin/SHARDS.8xp`. For a separate copy that CEmu's autotester can launch, use

```sh
make APPLICATION=NO OBJDIR=obj/test BINDIR=bin/test
```

Use the matching CE libraries (GraphX 14, FileIOC 8, KeypadC 2). The two builds share ShrdA09 and ShrdB09, with import from ShrdGrid. Clear saves the current map, objects and player. Chase and inactivity timers restart on launch. Both endings clear the checkpoint. The original Shards save is separate.

## Controls and smoke tests

- Up and Down move half a tile forward and backward. Left and Right rotate through 32 headings. Hold either pair to repeat or steer while walking. Enter uses a nearby object in view.
- From New Game walk straight through the doorway to the coffee machine. Press Enter, turn around, return through the doorway and press Enter at the desk. Watch the steaming cup, the figure in the window and the empty cup. Movement is locked for 5.2 seconds. A save during the glance replays the glance on Continue.
- Walk back through the doorway. Check that the clock reads ERR where the brewer was, the lights flicker and the wallpaper moves. At the back wall, turn four taps left to face the relocated brewer, press Enter, turn twelve more taps left and walk through the glitching door.
- Verify the viewport fills the screen and captions disappear after five seconds even without input. No compass, location, chase gap or counters should appear. The terminal lists query costs and the landing door displays its number.
- In Level 0 leave the keypad untouched for 60 seconds to see The End. Any key restarts the timer. Blocked movement and turns do not count as steps.
- Alternatively walk forward and backward 512 times. Verify a new floor. Walk onto the cyan shard to collect it. The final pickup takes precedence over a step fracture.
- The 16 floors combine four room layouts and four openness settings with individual palettes. Level 0 allows 1,024 steps. Add 256 per missing shard on entry, up to 2,816 on Level !. Collecting shards leaves the current budget unchanged. Each ordinary floor has one threat. In floor order, Shadow, Observer, Listener and Mimic repeat four times. Losing shards shortens movement intervals, lengthens noise memory and expands the mimic trigger radius.
- At The End, press Enter to reach landing 000 of the Infinite Staircase. On the seventh missing shard, Level ! starts a pursuit. Run forward to the first corner, turn right, follow the corridor and turn right again. Recover all seven to return to Zero. Being caught fractures sanity normally.

### Infinite Staircase

Up and Down traverse 256 landings in a ring. Down from 000 goes to 255. Enter selects the door and a second Enter commits. Down cancels the prompt. A wrong door goes to the Void. Only the correct door returns to the office. Clear saves the landing, decoder and journal.

Press 2nd to open or close the cipher plate. Left and Right select a key slot. Up and Down change its letter. Enter cycles through the hint and recovered Traces. A Library verdict appears only for verified notes.

The puzzle uses a repeating four-letter key over A–Z followed by 0–9. Add shifts modulo 36 to encrypt, subtract to decrypt. Spaces and punctuation do not advance the key. The opening word EXIT exposes all four shifts, so no Trace is mandatory. A new game chooses a key and a target from 1 through 255. The door at 000 is never safe.

## Correctness and timing

### Traces and the Library

Look for a folded gold note on each ordinary floor. Walk onto the note to record it. The chance of truth at pickup is (held shards minus one) divided by six. Duplicate notes share a journal entry and a verdict.

Enter opens the Library at the Terminal. Down dismisses the note. Enter can reopen the Terminal on that floor. The hunter and movement pause during reading and consultation. Up and Down choose a category, Left and Right select a record, and Enter confirms. Disconnect returns to the suspended floor.

Each record costs 12 steps. Evaluating a Trace costs 30 steps and has a one-in-four fracture risk. Spending the last step always fractures sanity. A single request causes at most one fracture. The answer remains visible until acknowledged, including on the way to the Void. If picking up a Trace spends the last step, the note stays in the journal for the next Library visit.

### Running tests

`make check-game` uses the host compiler with address and undefined behavior sanitizers. It substitutes a C rectangle fill for the assembly carver. It checks connectivity, placements, progression, four threat behaviors and chase outcomes. A mock FileIOC store tests interrupted writes, corruption and fallback to the earlier checkpoint. The renderer and calculator I/O require separate emulator tests.

`make benchmark` builds `bin/bench/SHARDS.8xp`. Run it in isolation. It reports ticks for 32 seeded map generations and 32 forced renders at the final spawn, turning each frame with seven missing shards. Divide the generation ticks by 1048.576 for average milliseconds per map. Divide 1048576 by the frame ticks for frames per second. This measures redraw throughput including buffer waits. It excludes startup, input handling and pursuit. Normal play redraws on changes.

The active assembly is src/asm/grid.s. The older .asm files are historical experiments excluded from the build. The fixed-point ray walker uses 128 units per tile, four-pixel strips, a 32 by 32 map with solid outer walls and a walkable player position. Keep those invariants when adding layouts.

## Artist integration

Replace individual 16 × 16 RGBA PNGs in `art/sprites/` with the same filenames and colors from `art/shards.gpl`. CEdev runs convimg automatically when the inputs change. No Python or separate graphics AppVar is required for a game build.

- `make gfx` generates constant C arrays under `obj/gfx/` from `art/convimg.yaml`. Each frame has 128 bytes, no dimension prefix, high nibble first and index zero transparent.
- `make check-art` optionally uses Python 3 and Pillow to compare each packed pixel against its source.
- `make package` builds both targets. Inspect bright and dark backgrounds, cup placement, the glitching door and the clock overlay. Distant objects use separate 8 × 8 silhouettes.

Surface patterns in `src/materials.c` use 32 columns of 32 color indices. Rays return a projected half-height and a texture coordinate with the high bit selecting the wall axis. Walls below 16 pixels in half-height use a flat shade. The ground grain is cached in RAM and tile seams are projected per frame. Run `make check-game` to verify scanline counts, material bounds and game logic.
