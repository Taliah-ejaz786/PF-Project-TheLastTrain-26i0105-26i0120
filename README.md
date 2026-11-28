
# The Last Train - Programming Fundamentals Project

CS-1002: Programming Fundamentals (AI & DS)

A deterministic, text-based rescue game in C++. The player explores a 5-floor building
(20 rooms), rescues an injured passenger and a stranded cat, finds clue digits to open a
security cabinet for the Train Key, repairs Lift 2, and prepares the final train before
Energy or Time runs out.

The project is written in procedural C++ with no structs and no classes. All state is kept
in `int`, `char` and `bool` variables and in 1D, 2D and 3D arrays.

## Project structure

```
include/   config.h, state.h, level.h, simulator.h, physics.h, switches.h,
           logger.h, util.h, viewer_iface.h
src/core/  main_core.cpp, level.cpp, simulator.cpp, physics.cpp, switches.cpp,
           logger.cpp, util.cpp, viewer_iface_core.cpp
data/      building.txt (map), initial-state.txt (start values), test input files
out/       savegame.txt and game_summary.txt (written by the game)
docs/      Project_Diagram.jpg, Flowchart.png, ConsoleUI.png
```

## Build

```bash
g++ -std=c++17 -Wall -Wextra -Iinclude src/core/*.cpp -o last_train
```

The build must give no errors and no warnings.

## Run

Run from the project folder, because the program reads `data/building.txt`
using a relative path.

```bash
./last_train
```

1. Type a starting room, for example `1 1` (or type `load` to resume a saved game).
2. Type commands at the `Command:` prompt.

| Command | Meaning |
|---|---|
| `move <floor> <room>` | Move to another room, e.g. `move 2 1` |
| `inspect` | Search the room (reveals clue digits) |
| `collect <symbol>` | Pick up an item, e.g. `collect <` |
| `use <symbol>` | Use an item, e.g. `use *`. `use ^` prepares the train in F5-R2 |
| `unlock <code>` | Open the cabinet in F5-R1 |
| `map` | Show the building |
| `goals` | Show the objectives checklist |
| `save` / `load` | Save or resume the game (`out/savegame.txt`) |
| `help` / `quit` | Show help / leave the game |

Rejected or invalid actions cost no Energy and no Time.

## Run from a file (input test)

A file with one command per line can be fed to the game:

```bash
./last_train < data/test_det.txt
```

## Verify deterministic output

Run the same input twice and compare the results. No output from `diff` means identical.

```bash
./last_train < data/test_det.txt > out/run1.txt
cp out/game_summary.txt out/summary_run1.txt
cp out/savegame.txt out/save_run1.txt

./last_train < data/test_det.txt > out/run2.txt
cp out/game_summary.txt out/summary_run2.txt
cp out/savegame.txt out/save_run2.txt

diff out/run1.txt out/run2.txt && echo "Console output: IDENTICAL"
diff out/summary_run1.txt out/summary_run2.txt && echo "Summary: IDENTICAL"
diff out/save_run1.txt out/save_run2.txt && echo "Save file: IDENTICAL"
```

The summary report contains no date or time, so the same commands always give the same files.

## Output files

- `out/savegame.txt`: snapshot of position, Energy, Time, score, inventory, remaining
  emergency trips, objective flags and the items left in every room.
- `out/game_summary.txt`: final report written when the game ends in victory or defeat.

## Authors

Roll numbers: 26i0105, 26i0120
