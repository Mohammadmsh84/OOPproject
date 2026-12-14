---
title: "Circuit Relay"
subtitle: "Object-Oriented Programming · Design Report"
author:
  - "Mohammad Mahdi Shamsaei"
  - "Mehrsa Dokhanchi"
geometry: margin=0.8in
fontsize: 10pt
colorlinks: true
---

# 1. Board and timeline

The board holds two lanes of 21 indexed cells. Each cell tracks the placed card index, its share of player damage, and whether a clash broke it. A separate gap index prevents placement on a randomly chosen cell. Placement validates all cells of the span before changing the board. A three-block card beginning at cell 11 claims cells 11, 12, and 13.

An attack with damage `D` and duration `L` applies `floor(D/L)` to each cell. The first `D mod L` cells each carry one more damage. Only facing cells clash. The lower-power cell breaks, and equal-power cells both break. Healing cells survive clashes. Shields break facing attacks without carrying player damage.

Each player takes four turns per round. Two surviving lanes advance from column 1 to 21. At each column the engine computes both HP changes and applies them simultaneously. A lethal step ends the match immediately, including a draw if both players reach zero. The terminal resolves the steps in a loop and the Qt client advances the same engine with a timer. The Qt strike meter provides a timed bonus after a completed sweep. A match with both players still standing after the fourth round uses remaining HP to determine the result. A shortening spell can remove a future round.

# 2. Card designs

The shipped catalogue contains 24 attacks and 10 spells. The following 15 attacks and five spells form the initial design set. A dash in the power column means the spell resolves through a special effect.

| Card | Character affinity | Power | Blocks | Damage / healing | Effect |
|---|---|---:|---:|---:|---|
| Scout Beacon | Vanguard | 22 | 1 | 14 | Compact attack |
| Rampart | Vanguard | 64 | 2 | 14 | Defensive two-block attack |
| Sun Lance | Vanguard | 42 | 3 | 25 | Mid-length attack |
| Shieldline | Vanguard | 75 | 2 | 12 | High-power defense |
| Rail Rider | Vanguard | 35 | 4 | 36 | Wide strike |
| Daybreak | Vanguard | 29 | 5 | 44 | Wide damage with low power |
| Slipstream | Current | 34 | 1 | 13 | Compact counter |
| Breakwater | Current | 58 | 2 | 17 | Balanced defense |
| Riptide | Current | 46 | 3 | 26 | Mid-length attack |
| Vortex | Current | 28 | 4 | 34 | Wide strike |
| Undertow | Current | 73 | 2 | 13 | High-power defense |
| Cloudburst | Current | 39 | 5 | 42 | Wide attack |
| Arc Hammer | Foundry | 58 | 2 | 16 | Balanced strike |
| Iron Gate | Foundry | 82 | 1 | 10 | Concentrated defense |
| Kiln Burst | Foundry | 35 | 3 | 29 | Mid-length damage |
| Hardlight | Vanguard | 101 | 2 | 0 | Breaks facing attack blocks |
| Field Medic | Current | — | 1 | 18 | Restores HP on timeline |
| Overclock | Foundry | — | 0 | — | Boosts one surviving allied tile |
| Fault Shift | Signal | — | 0 | — | Moves the lane gaps to open cells |
| Patch Crew | Vanguard | — | 0 | — | Repairs existing gaps |

Clock Cut shortens the match and Signal Jam weakens opposing hand cards. The terminal adds Intercept, Mirror Cache, and Blackout, which transfer, duplicate, or conceal hand cards. A matching character affinity adds four damage to an attack. Each affinity also changes the odds of strengthening a matching center card in an odd-sized hand.

# 3. Classes, methods, and frontends

| Type | Responsibility |
|---|---|
| `Card`, `Effect` | Card metadata, artwork index, affinity, effect type, and level-adjusted values |
| `Cell`, `Tile`, `Combatant` | Individual lane cells, placed cards, and combatant state |
| `Match` | Validates moves, resolves spells and clashes, advances turns and the timeline, chooses an AI move, and resolves a strike |
| `Store` | Loads and commits local state, authenticates roles, edits accounts and card data, and settles match results |
| `Window`, `Arena` | Qt navigation, account and shop forms, battle input, card rendering, and timers |
| `Terminal` | Console menus and board renderer using the same store and match classes |

`Window` derives from `QMainWindow`, `Arena` from `QWidget`, and the custom hand and lane controls from `QPushButton`. The domain classes use composition. Card records share identity, affinity, and economics and have an explicit effect type. This lets a single data representation persist all cards and keeps match behavior in one place. Both clients call `Match::play`, `stepTimeline`, and the same settlement method.

# 4. Persistence and upgrades

The local JSON store uses stable player IDs and separate card IDs. Account records store usernames, nicknames, profile data, salted password and recovery hashes, progression, owned card levels, active deck IDs, and history. Catalogue records store base card values. At match start, the engine receives independent copies of the equipped deck with the player's current card levels applied.

Every update writes a replacement file through `QSaveFile`. A process lock prevents concurrent writes. Coin reservations debit both players together; the result updates balances, XP, history, and the campaign checkpoint together. An interrupted reservation is refunded when the save is reopened. An administrator can remove a catalogue card and the same save repairs affected decks.

# 5. Rewards and progression

A win awards 45 XP plus a contribution from damage dealt and damage received, and 35 coins plus a contribution from damage dealt. A loss awards 12 XP; a draw grants both players 25 XP and 12 coins. Breaking every block of an enemy card can grant an extra draw, five XP, or eight coins. The result also upgrades one eligible card the winner played.

Level 1 starts at 100 HP. Each new player level adds 10 maximum HP, costs 50 additional XP to reach the next threshold, and grants a coin bonus. A purchased upgrade consumes coins and checks the minimum player level. Each upgrade raises the cost by 25% of the previous price before rounding, increasing attack power by five and attack or heal by three as applicable. Cards cap at level 5. A wager applies a separate equal stake, with the full pool going to the winner.

# 6. Authentication and local play

Registration validates username syntax and uniqueness, email, password length and character classes, password confirmation, security question, answer confirmation, and a random arithmetic CAPTCHA. The first authenticated session opens a starter pack. A failed password attempt locks the account for five seconds multiplied by its consecutive failure count. Successful authentication clears the count. Recovery verifies the selected security answer before setting a new password. Profile names and email can change without altering the immutable account ID.

The main player logs in before accessing the application. During local match setup, the opponent authenticates through a separate prompt. Both select character affinities, and the engine rejects matching account IDs. The opponent's authentication is scoped to the current battle. The administrator uses a separately initialized account for catalogue and player-list operations.

# 7. AI and campaign

At each normal placement turn, the AI enumerates legal start cells for all hand cards and scores each candidate. The score weighs expected surviving damage, opposing damage interrupted, available healing, earlier cells, and the board state for free-standing spells. It chooses the highest-scoring legal move. The four challengers use different affinities and increasing health. The boss starts with a preplaced lane, hides individual damage values, and reinforces two surviving cards during its first turn each round.

The campaign saves the selected character and next available stage after each battle. Continuing returns to the saved stage. Defeat or a draw returns the player to stage 1. Clearing stage 5 grants an additional campaign reward.

# Implementation coverage

| Deliverable | Entry point or implementation |
|---|---|
| Phase 1 console accounts, shop, cards, profile, history and admin | `circuit_relay_cli`, `src/cli.cpp`, `src/store.cpp` |
| Phase 1 local duel, wager, solo and clan war | Console mode menu and shared match engine |
| Phase 2 graphics, player setup, in-game inspection and strike meter | `circuit_relay`, `src/window.cpp`, `src/arena.cpp` |
| Phase 2 audio and visual settings | Qt Settings screen and `src/audio.cpp` |
| Phase 2 administrator and solo campaign | Catalogue screen and five-stage campaign map |
| Single-file coursework output | `tools/amalgamate.py` |
