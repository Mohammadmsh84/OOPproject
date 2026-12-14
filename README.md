# Circuit Relay

Circuit Relay is an original two-lane card game for the Object-Oriented Programming project. The terminal edition and the Qt Widgets edition share the same C++ match engine, catalogue, accounts, and progression.

**Project team**

Mohammad Mahdi Shamsaei · Mehrsa Dokhanchi

- [Design report (PDF)](docs/phase-zero.pdf)
- [Design report source and rules](docs/phase-zero.md)

## Build and run

Install **Qt 6.4 or newer** with Core, Network, Widgets, and Multimedia, a C++17 compiler, and CMake 3.21 or newer. In Qt Creator, open the repository's `CMakeLists.txt`, select a Desktop Qt 6 kit, and choose the **circuit_relay** run target. Use **circuit_relay_cli** for the Phase 1 terminal application. The two programs share one local save, so close one before starting the other.

On Debian or Ubuntu, install the development packages:

```sh
sudo apt install build-essential cmake qt6-base-dev qt6-multimedia-dev qt6-qpa-plugins
```

With a Qt installation available to CMake:

```sh
cmake -S . -B build
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/circuit_relay
```

On Windows with a multi-configuration generator, supply `--config Release` to the build command and run `build\Release\circuit_relay.exe`. To use CMake outside Qt Creator with a downloaded Qt kit, set `CMAKE_PREFIX_PATH` to the kit directory containing `lib/cmake/Qt6`.

## Play

1. Create an account and solve the arithmetic challenge to unlock a random starter deck of 20 cards. Create a second account for local matches.
2. Select **Play** and choose **Local duel**, **Coin wager**, or **Solo campaign**. A local opponent signs in for the match and selects one of four characters.
3. During placement, click or drag a hand card onto your lane. Use **Cast selected spell** for a card that occupies no blocks. The pass button appears during placement and enables if the hand has no legal move. Click an occupied block to inspect its card.
4. The timeline resolves each column from left to right. When the strike meter appears, the named player can press **Strike** or Space. A reading from 75% to 90% deals 12 HP.
5. The results page shows updated XP, level, coin changes, and card upgrades. A wager pays the entire pool to the winner and refunds the stakes on a draw or an abandoned match. Wagers use local game coins.

Use **Cards & shop** to inspect, purchase, and upgrade cards, and **Edit deck** to select any 20 eligible unlocked cards with at least 11 attacks. **Match history** supports sorting and page navigation. **Settings** controls both music tracks, separate music and effect volume, mute toggles, and the theme.

## Terminal edition

Run `./build/circuit_relay_cli`. The current menu lists accepted commands. On the board, `play 2 7` places hand card 2 starting at block 7, `cast 3` plays a free-standing spell, `cast 3 2` names a second card for copy, and `inspect 2 7` inspects player 2's seventh block. The board prints power and damage per block. The terminal includes the three additional Phase 1 spells and the optional clan-war mode.

## Administrator

Run `./build/circuit_relay_cli --init-admin` once and choose a password. Close the terminal program, then log in as `admin` in Qt to add, edit, or delete catalogue cards, select their artwork, and list players. Administrator actions are also available in the terminal. Deleting a card replaces it in affected active decks. The catalogue retains at least 20 eligible attack cards for starter packs.

## Local data

Player data is stored in `players.json` in the Qt application data directory. Set `CIRCUIT_RELAY_DATA` to an absolute path to use a separate save. Defaults are typically `~/.local/share/CircuitRelay/CircuitRelay/players.json` on Linux and `%APPDATA%\CircuitRelay\CircuitRelay\players.json` on Windows. The save records users, inventory, decks, the catalogue, history, coin reservations, campaign checkpoints, and terminal clan wars. Audio and theme preferences use Qt settings.

The campaign saves a completed stage as a checkpoint. Continuing restarts the current battle from that stage's opening. A loss or draw returns the player to stage 1. Stage 5 starts with a fortified boss lane.

## Coursework packaging

For a single translation unit, run one of these commands with Python 3:

```sh
python tools/amalgamate.py cli --output build/Proj_Group.cpp
python tools/amalgamate.py qt --output build/Proj_GroupQt.cpp
```

The generated files still link to Qt. A source ZIP is available from the repository's **Code → Download ZIP** menu. The Phase 2 C++ sources live in [src](src), the build starts from [CMakeLists.txt](CMakeLists.txt), and automated checks live in [tests](tests).
