# Shards development checks

The default CEdev 15 build (`make`) creates the compressed program `bin/SHARDS.8xp`. For a separate copy that CEmu's autotester can launch, use

```sh
make APPLICATION=NO OBJDIR=obj/test BINDIR=bin/test
```

Use the matching CE libraries (GraphX 14, FileIOC 8, KeypadC 2). The two builds share ShrdA11 and ShrdB11. Older ShrdA10, ShrdB10, ShrdA09, ShrdB09 and ShrdGrid checkpoints cannot describe the unlocked Firewall door. They are not loaded, and Clear deletes them. Clear saves the current map, objects and player. Chase and inactivity timers restart on launch. Both endings clear the checkpoint. The original Shards save is separate.

## Controls and smoke tests

- Up and Down walk forward and backward at five tiles per second, moving by the time elapsed each frame. A tap moves a quarter tile. Every half tile walked counts as one step. Walking into the edge of a doorway eases the player sideways through it; a flat wall still stops them. Left and Right rotate through 32 headings, repeating after 150 ms at 12 per second, and steer while walking. Quick taps of the arrows register even if they end mid-frame. Enter uses an object within about two tiles and 45 degrees of the view center. A short prompt appears when one is in reach and no story caption is showing. A tap of Enter is remembered even if it ends mid-frame.
- From New Game walk straight through the doorway to the coffee machine. Press Enter, turn around, return through the doorway and press Enter at the desk. You step back from the desk so it fills most of the view with the cubicle around it. Watch the steaming cup, the figure in the window and the empty cup. Movement is locked for 5.2 seconds. A save during the glance replays the glance on Continue.
- Walk back through the doorway. Check that the clock reads ERR where the brewer was, the lights flicker and the wallpaper moves. At the back wall, turn four taps left to face the relocated brewer, press Enter, turn twelve more taps left and walk through the glitching door.
- Verify the viewport fills the screen and captions disappear after five seconds even without input. No compass, location, chase gap or counters should appear. The terminal lists query costs.
- In Level 0 leave the keypad untouched for 60 seconds to enter the Library. Verify “The Terminal will set you free” appears. Approach the computer and press Enter. The terminal says it is a cryptogram, the first word is CODE, the key has four repeating letters, digits follow Z, and the method dates to 1553. Choose Exit to reach The End. Those five hints appear on The End's terminal as clues marked TRUE. Any key restarts the timer. Blocked movement and turns do not count as steps.
- Alternatively walk 512 steps (256 tiles), for example back and forth. Verify “The fluorescent hum grows louder.” at step 384 and a new floor at step 512. Walk onto a cyan shard to collect it. Each time a shard is lost, the new floor opens with a passing thought of the player's own, chosen at random from eight and never the same twice in a row, and then the floor's name. The final pickup takes precedence over a step fracture.
- Each of the 16 floors has a profile. On entry it rolls a layout (modules, maze, hall, cave, atrium or warren) from weighted choices, a light setting (lit, dim, gloom, optionally flickering) and a threat. Floors keep their own palettes. Level 0, Pump Room, Still Water, The Atrium, Night Shift, Pool Rooms and The Annex are endless; the rest have walls at their ends. The intro, the Library, The End and The Firewall are always bounded. Level 0 allows 512 steps. Other floors allow 1,024 plus 256 per missing shard on entry, up to 2,816 on Level !. Each floor warns once at three quarters of its allowance. When the allowance runs out you freeze where you stand with a thought of your own. Glitch lines then creep over the view until they fill it, the floor changes behind them, and they clear on the next floor, which names itself. Input waits until the lines are gone, and Clear does nothing meanwhile. Being caught by an occupant, or walking into one, tears the floor away the same way, without the pause, in reds and oranges; the thought and the new floor's name follow on arrival. A clue page opened on that last step only closes. The ceiling lamps tell you what shares the floor. With no occupant, none of them stutter. While the occupant waits (an Observer you are watching, a Listener that hears nothing, a Mimic out of range), one lamp in every four stutters. While it hunts, two in every four do. Which lamps stutter changes every few seconds. The lamps carry no other mark, and nothing hangs from the ceiling. Collecting shards leaves the current budget unchanged. Each ordinary floor has one threat, Shadow, Observer, Listener or Mimic, weighted by the floor. Losing shards shortens movement intervals, lengthens noise memory and expands the mimic trigger radius. Occupants move a tile at a time but are drawn sliding across it, and every object grows smoothly as it nears.
- On the seventh missing shard, Level ! starts a pursuit in a hallway three tiles wide, closed by a glitching door at each end. The chaser starts fourteen tiles behind you and stands still until you either run about four tiles or look at it. Run forward to the first corner, turn right, follow the corridor and turn right again. Eight desks, filing cabinets and office chairs are woven across the hall: two in the first stretch, two down the side, four along the last, each in a different lane from the one before, a few tiles apart, so a lane is always open. Their places change every time. Recover all seven during the chase to reach The End. Being caught fractures sanity normally. Recovering all pieces on ordinary floors still returns you to Zero.
- At The End, a terminal stands in the hall. Press Enter beside it to see the glitching ciphertext and every recovered clue. Up and Down scroll the clues. TRUE or FALSE appears only beside clues verified at the Library. The door at the far end leads to The Firewall.

### The Void

Losing the eighth shard, a third wrong code at The Firewall, or a fatal verdict in the Library leads to the Void. The office lights go out as before, then the Void opens: an endless, unlit floor whose walls keep flickering between the surfaces of different floors while the colours drift. Walk freely; nothing is counted and nothing can be found. The fog stands close and closes in. The light fails in ten steps about four seconds apart, each faltering first. At four fifths dark the poem fades in over what is left. About four seconds after full darkness the poem fades and Game over appears; a few seconds later the title menu returns. The checkpoint is erased on arrival, and Clear in the Void quits without saving.

### Endless floors

An endless floor keeps the 32 × 32 map as a window onto a world generated tile by tile from a seed. Walk in any direction: within eight tiles of the window's edge it slides eight tiles, and new rooms appear ahead. Walls fade into haze about seven tiles out, where the window ends. Turn back and the same rooms are still there. Shards, the hunter, a printed clue and task objects that fall out of the window turn up again somewhere in view; an unfinished task starts over. Endless floors use modules, halls and atria only. Clear saves the window position and the world seed. Every wall you bump into is drawn: walking in each direction, including north, never leaves a strip of haze inside the window.

### Fixtures and lamps

The window, desk, coffee machine, clock, doors and keypad are painted onto their wall faces as the rays strike them, so they keep their place and perspective as you turn. Ceiling lamps are flat panels fixed to the ceiling, long side east to west. Check that none of them turns to face the player.

### The Firewall

A small room with a glitching door, a keypad and three ceiling lights. The door does not open by hand. Press Enter at the keypad to open it. Left and Right select a digit, Up and Down change it, Enter submits, and 2nd closes the panel. The correct code unlocks the door: ACCESS GRANTED, and it stops glitching. Walk to it and press Enter. The same glitch lines carry you back to your desk: "Am I back? The coffee is still warm." The view fades slowly to black, "You escaped" appears, and after a few seconds the title menu returns. Each wrong code puts out the lit lamp furthest from the keypad. The third wrong code goes to the Void. Clear saves the panel, entry and lamps.

The message reads “CODE IS” followed by four digits. It uses a repeating four-letter key over A–Z followed by 0–9. Add shifts modulo 36 to encrypt, subtract to decrypt. Spaces do not advance the key. The opening word CODE exposes all four shifts, and the Library's secret path states it. One possible clue names the key, and its false twin names a wrong one. A new game chooses a key from 16 words and a random code.

## Correctness and timing

### Tasks, clues and the Library

Each ordinary floor sets one of 32 tasks, eight families of four variants: pulsing lights, a mirror, standing still, switches, a phone, a terminal, a blackout and a lone door. The floor name appears on arrival. A hint follows after five seconds and repeats every 45 seconds until the task is done. Most tasks reveal a clue at once. Terminal tasks print it elsewhere on the floor. Walk onto the note to record it. The phone rings for four seconds every fourteen. For "Let it ring three times. Then answer.", each burst within earshot counts as one ring. Nothing counts them for you. Answer any time after the third, in the silence or during the fourth ring. Answering sooner hangs up, and the count starts over. The chance of truth is (held shards minus one) divided by six. Duplicate clues share a journal entry and a verdict.

Enter takes you to the Library. Down dismisses the note. Once the task is done, Enter can revisit the Library from that floor. Walk to the computer and press Enter to consult it. The original floor and hunter stay suspended. Up and Down choose a category, Left and Right select a record, and Enter confirms. Disconnect returns to the suspended floor.

Each record costs 12 steps. Evaluating a Trace costs 30 steps and has a one-in-four fracture risk. Spending the last step always fractures sanity. A single request causes at most one fracture. The answer remains visible until acknowledged, including on the way to the Void. If picking up a Trace spends the last step, the note stays in the journal for the next Library visit.

### Running tests

`make check-game` uses the host compiler with address and undefined behavior sanitizers. It substitutes a C rectangle fill for the assembly carver. It checks connectivity and placements on 640 generated floors, solves each of the 32 tasks with negative cases, decrypts the cipher, plays The End and The Firewall, and checks progression, four threat behaviors and chase outcomes. A mock FileIOC store tests interrupted writes, corruption and fallback to the earlier checkpoint. The renderer and calculator I/O require separate emulator tests.

`make benchmark` builds `bin/bench/SHARDS.8xp`. Run it in isolation. It reports ticks for 32 seeded map generations and 32 forced renders at the final spawn, turning each frame with seven missing shards. Divide the generation ticks by 1048.576 for average milliseconds per map. Divide 1048576 by the frame ticks for frames per second. This measures redraw throughput including buffer waits. It excludes startup, input handling and pursuit. Normal play redraws on changes.

The active assembly is src/asm/grid.s. The older .asm files are historical experiments excluded from the build. The fixed-point ray walker uses 128 units per tile, four-pixel strips, a 32 by 32 map with solid outer walls and a walkable player position. Keep those invariants when adding layouts.

## Artist integration

Replace individual 16 × 16 RGBA PNGs in `art/sprites/` with the same filenames and colors from `art/shards.gpl`. CEdev runs convimg automatically when the inputs change. No Python or separate graphics AppVar is required for a game build.

- `make gfx` generates constant C arrays under `obj/gfx/` from `art/convimg.yaml`. Each frame has 128 bytes, no dimension prefix, high nibble first and index zero transparent.
- `make check-art` optionally uses Python 3 and Pillow to compare each packed pixel against its source.
- `make package` builds both targets. Inspect bright and dark backgrounds, cup placement, the glitching door and the clock overlay. Distant objects use separate 8 × 8 silhouettes.

Surface patterns in `src/materials.c` use 32 columns of 32 color indices. Rays return a projected half-height and a texture coordinate with the high bit selecting the wall axis. Walls below 16 pixels in half-height use a flat shade. The ground grain is cached in RAM and tile seams are projected per frame. Run `make check-game` to verify scanline counts, material bounds and game logic.
