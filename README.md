# Circuit Relay

**[Install on Windows with CLion](docs/windows-clion.md) · [Read the player guide](docs/game-guide.md) · [Download source ZIP](https://github.com/Mohammadmsh84/OOPproject/archive/refs/heads/main.zip)**

![Circuit Relay title screen in a neon city](docs/screenshots/welcome.jpg)

Circuit Relay is a turn-based card duel built in C++17 and Qt 6. You have four actions each round to place cards along a 21-block lane. A five-block attack can win a round, but a well-placed shield can break its first two hits. Decide whether to defend a dangerous column or race to land the first lethal hit.

Play against someone on the same computer, put local game coins on the outcome or take on a five-stage solo campaign. The graphical and terminal editions share a match engine, catalogue, local accounts and progression.

**Project team** · Mohammad Mahdi Shamsaei · Mehrsa Dokhanchi

## How to play

1. **Create account** and solve the arithmetic challenge to receive 20 starter cards and 400 coins. A second local account is required for two-player modes.
2. Open **Play → Local duel**, **Coin wager** or **Solo campaign**. For solo play, choose **New campaign**, select your character, press **Start campaign**, then **Continue campaign**.
3. **Hover over a card in hand** to see its portrait, ability and affinity bonus below the board. The panel occupies its own space. Played blocks are inspected with a click. The computer's hand stays hidden.
4. **Click or drag** an attack, shield or heal onto your lane. Use **1–6** to select a hand slot and **Cast selected spell** for instant effects. **Pass** becomes available when no legal move remains.
5. The timeline resolves from left to right. When the strike prompt names you, press **Space** or click **Strike** at **75–90%** for **12 damage**. Reduce the opponent to zero HP or finish the final round ahead.
6. In **Cards & shop**, select a portrait to inspect stats, preview its individual sound, buy the card or upgrade it. Open **Edit deck** to equip exactly 20 distinct owned cards with at least 11 attacks.

![Local duel with the lower ability panel showing Scout Beacon and the Vanguard damage bonus](docs/screenshots/battle.jpg)

Each of the four characters adds 4 damage to attacks from their faction. The starter catalogue includes 24 attacks and seven special cards in Qt, plus three terminal-only spells. Every default card has a portrait and a distinct sound design. The Qt version plays the corresponding cue after each successful card play.

| Explore the game | What you will find |
| --- | --- |
| [Board and controls](docs/game-guide.md#read-the-board) | Hover previews, placement, clashes, turn order and strike timing |
| [Character abilities](docs/game-guide.md#characters-and-affinity) | Vanguard, Current, Foundry and Signal bonuses |
| [Attack statistics](docs/game-guide.md#attack-cards) and [special abilities](docs/game-guide.md#special-cards) | All 34 cards, costs, restrictions and tactical uses |
| [Campaign](docs/game-guide.md#solo-campaign) | Checkpoints, each opponent and The Overseer |
| [Deck building](docs/game-guide.md#collection-and-deck-building) and [rewards](docs/game-guide.md#rewards-and-levels) | Upgrades, XP, coins, wagers and progression |
| [Profile and settings](docs/game-guide.md#profile-history-settings-and-saves) | Account recovery, match history, two themes, soundtracks and volume controls |
| [Terminal and clan wars](docs/game-guide.md#terminal-edition-and-clan-wars) | Text commands, additional spells, matchmaking and clan rewards |

## Screenshots

These captures come from the running Qt Widgets application. Select any image to view it at full size.

| Main menu | Cards & shop | Campaign map |
| --- | --- | --- |
| [![Home screen with level, XP and game sections](docs/screenshots/menu.jpg)](docs/screenshots/menu.jpg) | [![Card collection and upgrade preview](docs/screenshots/shop.jpg)](docs/screenshots/shop.jpg) | [![Campaign opponents and stage progress](docs/screenshots/campaign.jpg)](docs/screenshots/campaign.jpg) |

## Build and run

The source ZIP needs **Qt 6.4 or newer** with **Core, Gui, Widgets, Network and Multimedia**, a C++17 compiler and CMake 3.21 or newer. Keep the `assets` directory beside `src`. CMake embeds the artwork in the executable. Sound effects are synthesized at runtime.

### Windows and CLion

Follow the **[step-by-step Windows guide](docs/windows-clion.md)** for Qt Online Installer or Maintenance Tool, MinGW, Ninja, CMake profiles, DLL deployment and startup troubleshooting. The example uses Qt 6.11.1 and MinGW 13.1.0 64-bit. Set the profile's CMake option to your installed kit root and build **circuit_relay**.

```text
-DCMAKE_PREFIX_PATH="C:/Qt/6.11.1/mingw_64"
```

### Qt Creator

Open the root [CMakeLists.txt](CMakeLists.txt), select a Desktop Qt 6 kit with Multimedia, configure the project and run **circuit_relay**. Select **circuit_relay_cli** for the Phase 1 terminal application. Close one edition before opening the other because both use the same save.

### Linux and command line

On Debian or Ubuntu with supported Qt packages, install the development dependencies.

```sh
sudo apt install build-essential cmake qt6-base-dev qt6-multimedia-dev qt6-qpa-plugins
```

From the repository root, configure the project, build both editions and run the checks.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/circuit_relay
```

For a separately downloaded kit, add `-DCMAKE_PREFIX_PATH=/path/to/your/kit` when configuring CMake. For a multi-configuration generator, supply `--config Release` to the build command and `-C Release` to CTest.

## Local data

Game data lives in `players.json` in the Qt application data directory. Typical locations are `~/.local/share/CircuitRelay/CircuitRelay/players.json` on Linux and `%APPDATA%\CircuitRelay\CircuitRelay\players.json` on Windows. Set `CIRCUIT_RELAY_DATA` to an absolute file path for an isolated save. The file stores accounts, inventory, decks, the catalogue, history, coin reservations, campaign checkpoints and clan wars. Audio and theme preferences use Qt settings.

### Administrator tools

Run `./build/circuit_relay_cli --init-admin` once and choose a password. Close the terminal program and sign in as `admin` in Qt to add, edit or remove catalogue cards, choose artwork and list players. Administrator actions are also available in the terminal. Deleting a card replaces it in affected active decks. The catalogue retains at least 20 eligible attacks for starter packs.

## Development and coursework

- [Design report (PDF)](docs/phase-zero.pdf) and [report source](docs/phase-zero.md)
- [Shared game logic](src/match.cpp), [card catalogue](src/cards.cpp) and [local storage](src/store.cpp)
- [Qt screens](src/window.cpp), [battle UI](src/arena.cpp), [portrait rendering](src/art.cpp), [audio synthesis](src/audio.cpp) and [art assets](assets)
- [Terminal edition](src/cli.cpp) and [automated checks](tests)

CTest runs the core rules suite and an offscreen Qt smoke test. The latter checks all 34 portrait and sound signatures, hand previews, hidden cards, shop navigation, placement and wager refunds. Set `CIRCUIT_RELAY_SCREENSHOTS` to an existing absolute directory before running `relay_gui_smoke` to capture five screens with temporary test accounts.

To produce a single C++ translation unit for either edition, use Python 3.

```sh
python tools/amalgamate.py cli --output build/Proj_Group.cpp
python tools/amalgamate.py qt --output build/Proj_GroupQt.cpp
```

The combined Qt source embeds the artwork. Both generated programs still link to their corresponding Qt modules.
