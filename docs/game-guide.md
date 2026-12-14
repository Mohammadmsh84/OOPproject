# How to play Circuit Relay

[Project home](../README.md) · [Windows installation](windows-clion.md) · [Characters](#characters-and-affinity) · [Attack cards](#attack-cards) · [Special cards](#special-cards) · [Campaign](#solo-campaign) · [Rewards](#rewards-and-levels)

**Win by reducing your opponent to zero HP or finishing the final round with more HP.** A match normally lasts four rounds. Each round gives you four actions to arrange cards across a 21-block lane. The game then reads the board from left to right. A strong card near the end can be wasted if you lose all your HP before its column resolves.

## Start a game

1. Choose **Create account**. Pick a unique username of 1–32 English letters, digits or underscores, a nickname of up to 48 characters and an email ending in `.com`. Usernames ignore case. The name `admin` is reserved.
2. Enter and confirm a password of 8–256 characters with an uppercase letter, a lowercase letter and a symbol. Choose a recovery question, enter its answer twice and solve the arithmetic challenge. Use a password specific to this local game.
3. You start at **level 1** with **100 HP**, **400 coins** and **20 different cards** already equipped. The random starter pack contains at most five special cards. You can play immediately.
4. Choose **Play** and a mode below. To add another local account, use **Log out → Create account**.

![Main menu with starter pack confirmation, player level, coins and six game sections](screenshots/menu.jpg)

| Mode | How it works |
| --- | --- |
| Local duel | Two players share one device. The second player signs in with a different account. Both choose characters before the first turn. Both hands are visible. |
| Coin wager | A local duel with the same positive stake taken from each wallet before play. Both must have enough coins. The winner receives the pool. A draw, exit or interrupted match refunds both stakes. Outstanding reservations are recovered on the next launch. Only in-game coins are used. |
| Solo campaign | One account faces four computer opponents and a final boss. Choose **New campaign**, a character and **Start campaign**, then **Continue campaign** on the map. The computer's hand stays face down. |
| Clan war | Available in the terminal edition. Members play scheduled local duels against another clan. [See the clan rules](#terminal-edition-and-clan-wars). |

## Read the board

![Local duel showing two lanes, both hands, a broken clash and Scout Beacon's affinity bonus in the lower panel](screenshots/battle.jpg)

The portraits at the left show the two characters, their HP, projected damage from surviving attacks and remaining plays. The top player uses the **upper** lane and the bottom player uses the **lower** lane. The banner names the current player.

| Control or mark | Meaning |
| --- | --- |
| Hover over a visible hand card | The fixed panel below the hands shows its portrait, faction, ability and applicable bonus. It never covers a card. Leaving the card restores the current selection or the phase instructions. |
| Click a hand card or press **1–6** | Select a card from the active player's hand. The small number at the top right shows its shortcut. |
| Click a starting block or drag the card there | Place an attack, shield or heal. It extends to the right for the displayed number of blocks. |
| **Cast selected spell** | Use an instant effect such as Overclock. These cards do not require a starting block. |
| Click an occupied block | Inspect a card already played and check if the block is broken. Moving across the board does not open a hover panel for placed cards. |
| **Pass** | Spend an action only when the hand has no legal placement or spell. |
| **Strike** or **Space** | Stop the meter during your strike window in the graphical edition. |
| **Exit match** | Confirm to abandon the current battle. No match rewards are awarded. A campaign resumes from the start of its saved stage. |
| Power / DMG / BLK | Power determines clashes. DMG is the total damage if every block survives. BLK is how many consecutive cells are required. |
| Small number above another on a lane | The upper value is power. The lower value is that block's share of damage or healing. `S` denotes a shield and `?` hides boss damage. |
| `×`, gray zeros and highlighted column | A gap prevents placement, a broken block is spent and the moving highlight marks the column currently resolving. |

## How a round works

1. **Draw.** The opening player is chosen at random and alternates each round. Each normal lane gets one random gap. Both players draw five cards. Draws use replacement, so a unique deck can produce repeated faces. With a normal five-card hand, once there are two special cards the remaining draws are attacks.
2. **Take turns.** Each player gets four actions. A valid play removes the card, applies its effect and refills the hand. A rejected move costs no action. A card must fit entirely inside your lane without crossing a gap or another card, including a broken block.
3. **Resolve clashes immediately.** Opposing attacks compare power one column at a time. Higher power breaks the weaker block. A tie breaks both. Other parts of a long card can still survive. Shields beat attacks and tie with other shields. Healing blocks coexist with the opposing block. Broken blocks stay occupied until the round ends.
4. **Read the timeline.** After all eight actions, columns 1–21 resolve in order. Attacks damage the other player. Healing restores its owner. Changes in one column are applied together, bounded by zero and maximum HP. Reaching zero ends the match immediately, even with unused columns ahead. Simultaneous knockouts are a draw.
5. **Time the strike.** If both players survive the timeline, the graphical game randomly assigns one strike. The meter moves back and forth for about 3.5 seconds. The computer handles its own strike. The terminal edition skips this step.
6. **Reset or finish.** HP carries forward. A new round clears the lanes, redraws hands, resets the normal hand size to five and generates fresh gaps. After the last round, higher remaining HP wins and equal HP gives a draw.

| Meter when stopped | Damage |
| --- | ---: |
| 75–90% inclusive | 12 |
| 55–74% or 91–100% | 5 |
| Below 55% or timeout | 0 |

**Worked example.** Sun Lance has 42 power and deals 25 damage over three blocks, split **9 / 8 / 8**. An opposing 64-power Rampart covering the last two blocks breaks those two parts. Sun Lance still delivers 9 damage from its first block. The engine divides damage evenly, assigning leftover points to the leftmost cells. Placement order cannot change a power tie.

**Full-card bonus.** Break the last live block of an enemy card while your own block survives to earn one random reward. A 40% roll increases a five-card hand to six for the round and draws immediately. The next 35% gives 5 XP and the remaining 25% gives 8 coins. If the hand cannot expand, the first outcome also gives 5 XP. The boss cannot draw an extra card.

## Characters and affinity

Choose a character whose faction matches several of your attacks. The passive adds **4 total damage** to each matching attack before the damage is divided across blocks. The graphical hand and preview include this bonus. A card from another faction is still playable. Special cards receive no extra damage from your character.

| Character | Card color | Passive and example | Matching center chance |
| --- | --- | --- | ---: |
| Vanguard | Gold | +4 to Vanguard attacks. Scout Beacon deals 18 in one block. | 20% |
| Current | Cyan | +4 to Current attacks. Riptide deals 30 across three blocks. | 25% |
| Foundry | Red | +4 to Foundry attacks. Iron Gate delivers 14 behind 82 power. | 30% |
| Signal | Violet | +4 to Signal attacks. Longwave reaches 52 across five blocks. | 35% |

**Center bonus.** After refilling an odd-sized hand, the game compares the center card with the card just played. If they share a faction, that faction's chance above applies. Success gives the center card **+3 power** and, for an attack, **+2 damage**. The roll uses the played card's faction regardless of your chosen character. Six cards have no single center. Temporary bonuses stay with that copy in hand.

## Attack cards

These are the 24 default level-one attacks before affinity or temporary bonuses. Each attacks across its listed width using the same clash rules. **Buy** is the unlock cost in coins. **First upgrade** shows the minimum player level and coin cost for upgrading from card level 1 to 2. Purchasing a card only requires enough coins.

| Card | Faction | Power | Blocks | DMG | Buy | First upgrade | Suggested use |
| --- | --- | ---: | ---: | ---: | ---: | --- | --- |
| Scout Beacon | Vanguard | 22 | 1 | 14 | 75 | Lv 1 · 45 | Fit early damage into one open block. |
| Rampart | Vanguard | 64 | 2 | 14 | 80 | Lv 2 · 48 | Break two medium-power blocks. |
| Sun Lance | Vanguard | 42 | 3 | 25 | 85 | Lv 3 · 51 | Take the leftmost 9 damage before a clash. |
| Shieldline | Vanguard | 75 | 2 | 12 | 90 | Lv 1 · 54 | Stop a strong two-block threat. |
| Rail Rider | Vanguard | 35 | 4 | 36 | 95 | Lv 2 · 57 | Deal 9 per open block. |
| Daybreak | Vanguard | 29 | 5 | 44 | 100 | Lv 3 · 60 | Claim a long unopposed stretch late in placement. |
| Slipstream | Current | 34 | 1 | 13 | 105 | Lv 1 · 63 | Fill a small opening beside a gap. |
| Breakwater | Current | 58 | 2 | 17 | 110 | Lv 2 · 66 | Counter both blocks of Relay Spike. |
| Riptide | Current | 46 | 3 | 26 | 115 | Lv 3 · 69 | Outpower Sun Lance over the same width. |
| Vortex | Current | 28 | 4 | 34 | 120 | Lv 1 · 72 | Spread damage across a quiet lane. |
| Undertow | Current | 73 | 2 | 13 | 125 | Lv 2 · 75 | Beat Night Signal by one power. |
| Cloudburst | Current | 39 | 5 | 42 | 130 | Lv 3 · 78 | Contest low-power long attacks. |
| Arc Hammer | Foundry | 58 | 2 | 16 | 135 | Lv 1 · 81 | Cancel Breakwater on a tie. |
| Iron Gate | Foundry | 82 | 1 | 10 | 140 | Lv 2 · 84 | Break a critical high-power block. |
| Kiln Burst | Foundry | 35 | 3 | 29 | 145 | Lv 3 · 87 | Land 10 damage in each of the first two cells. |
| Bellows | Foundry | 30 | 4 | 36 | 150 | Lv 1 · 90 | Cover four blocks of Daybreak. |
| Forge Crane | Foundry | 66 | 2 | 15 | 155 | Lv 2 · 93 | Remove an opposing Rampart. |
| Rebar | Foundry | 49 | 3 | 23 | 160 | Lv 3 · 96 | Beat Riptide across three blocks. |
| Phase Ping | Signal | 25 | 1 | 16 | 165 | Lv 1 · 99 | Deliver a concentrated early hit. |
| Relay Spike | Signal | 45 | 2 | 22 | 170 | Lv 2 · 102 | Deal 11 per surviving cell. |
| Static Trap | Signal | 54 | 3 | 24 | 175 | Lv 3 · 105 | Counter Rebar and other mid-power cards. |
| Night Signal | Signal | 72 | 2 | 12 | 180 | Lv 1 · 108 | Defend against Forge Crane. |
| Echo Array | Signal | 32 | 4 | 38 | 185 | Lv 2 · 111 | Overlap Bellows with higher power. |
| Longwave | Signal | 38 | 5 | 48 | 190 | Lv 3 · 114 | Reserve five spaces for the largest base attack. |

## Special cards

Hardlight and Field Medic go on the lane. The other special cards use **Cast selected spell** or the terminal command `cast`. The first seven entries are available in both editions. The last three belong to the terminal ruleset.

| Card | Faction | Buy | Action and limits |
| --- | --- | ---: | --- |
| Hardlight | Vanguard | 130 | Place a two-block shield. Each block breaks an opposing attack regardless of its power. Two shields break each other. It deals no damage. |
| Field Medic | Current | 138 | Place one healing block. Restore 18 HP when its column resolves. The opposing attack can still deal damage. First upgrade costs 70 at player level 2. |
| Overclock | Foundry | 146 | A random surviving allied card gains 8 power. An attack also gains 5 total damage. You need a live card on the board. Broken blocks stay broken. |
| Fault Shift | Signal | 154 | Move each existing gap to another random empty position on its lane if possible. At least one gap must remain when casting. |
| Patch Crew | Vanguard | 162 | Remove both gaps for this round. The opponent gains the extra space too. Requires a gap on at least one lane. |
| Clock Cut | Current | 170 | Remove one future round. The current round always finishes. Cannot be cast in the last round. |
| Signal Jam | Signal | 186 | Reduce a random opposing hand card's damage by 7 and another's power by 10, with a floor of zero. Requires an opposing hand. |
| Intercept · terminal | Foundry | 178 | Steal a random opposing hand card. Your limit becomes six and theirs drops by one. Requires room on your side and an opposing hand limit above three. |
| Mirror Cache · terminal | Vanguard | 194 | Copy another card from your hand and set the hand limit to six. Give the second card's slot as the target. |
| Blackout · terminal | Current | 202 | Shuffle and conceal the opposing hand next round. There must be a future round. |

## Solo campaign

![Five campaign stages and character portraits, ending with The Overseer](screenshots/campaign.jpg)

Each win saves the next stage. **Continue campaign** starts the current stage from its opening board. Losing or drawing resets the checkpoint to stage 1. Starting a new campaign replaces the checkpoint and lets you choose a new character.

| Stage | Opponent | HP | What to expect |
| ---: | --- | ---: | --- |
| 1 | Outer Ring | 85 | Vanguard with level-one cards. Learn to compare power before committing a long card. |
| 2 | Current Station | 95 | Current with level-one cards. Keep a strong short counter available. |
| 3 | Foundry Gate | 105 | Foundry with level-two attacks and healing. Check actual power before matching columns. |
| 4 | Signal Tower | 115 | Signal with level-two attacks and healing. Use shields against the highest-damage cells of Longwave. |
| 5 | The Overseer | 125 | A fortified boss lane with hidden individual damage. |

The first four opponents draw attacks from their faction plus short attacks from other factions and eligible specials, excluding Clock Cut. They evaluate placements, damage, defenses and healing automatically.

**The Overseer** begins each round without a gap. Five three-block attacks start at blocks **2, 6, 10, 14 and 18**. The boss reinforces up to two surviving cards by one power on its first action each round, then holds position. It has no hand to weaken. Use high-power counters on dangerous columns and attack through the openings. Defeating the boss grants an extra **100 XP and 200 coins** and completes the campaign.

## Collection and deck building

![Cards and shop showing Sun Lance's current stats, upgrade price and sound preview](screenshots/shop.jpg)

- **Cards & shop** lists locked and owned cards. Select a row to inspect the portrait, ability and price, then choose **Buy selected card** or **Upgrade selected card**. The cost column switches from purchase to upgrade price after unlocking.
- **Preview card sound** plays the card's individual cue. In battle, the Qt edition plays the cue on successful human and computer plays. Hovering, rejected placements and passing are silent.
- **Edit deck** lets you select exactly **20 distinct owned cards**, with **at least 11 attacks**. Choose **Save deck** to apply your changes. Buying a card leaves the current deck unchanged. Qt filters terminal-only effects and fills vacant slots from eligible owned cards.
- Each upgrade adds **5 power and 3 damage** to an attack, or **3 healing** to Field Medic. Other special effects are fixed. The maximum card level is **5**.
- For current card level `L`, a paid upgrade needs the first required player level plus `L − 1`. Its price is the first price multiplied by `1.25^(L − 1)` and rounded up. For example, Rampart costs 48 coins to reach level 2 and 60 to reach level 3.
- Mix short, high-power counters with longer attacks. Leave space on both sides of your gap. Use Overclock while only your preferred card is alive to guarantee the target. A heal placed after a lethal column will never trigger.

## Rewards and levels

The result screen reports the outcome and progression. The table gives base rewards before card-break bonuses, campaign bonuses, level-ups or stakes. `D` is the damage you dealt and `E` is the opponent's damage. Round each division down independently.

| Result | XP | Coins |
| --- | --- | --- |
| Win | `45 + floor(D / 3) + floor(E / 10)` | `35 + floor(D / 4)` |
| Draw | 25 | 12 |
| Loss | 12 | 0 |

- A win also upgrades the first eligible attack or heal you played that you own below level 5. This free upgrade costs no coins.
- At player level `L` the next level costs `100 + 50 × (L − 1)` XP. Surplus XP carries forward. Each level adds 10 maximum HP and awards `20 × new level` coins.
- Match history reports **net** coin movement. For a wager of 25, the winner gains 25 and the loser loses 25 before ordinary rewards. A draw returns both stakes.

## Profile, history, settings and saves

- **Profile** edits the username, nickname or email. Changing a password requires the current password and the arithmetic check. If locked out, use password recovery from the login screen, load the saved question and answer it. Incorrect passwords or recovery answers increase the delay by five seconds per failure, up to ten minutes.
- **Match history** shows local time, result, opponent, level, mode, XP and net coins. Sort by date, result, opponent or opponent level, choose ascending or descending order and page through ten matches at a time.
- **Settings** offers Night teal and Amber plum themes, Station pulse and Signal drift music, independent volume controls and separate music and effect switches. Connect an audio output before starting the game.
- The two editions use the same local save. Close one before opening the other. See [local data and administrator tools](../README.md#local-data) for file locations and catalogue management. Administrator edits can change the default values in this guide.

## Terminal edition and clan wars

Run `circuit_relay_cli`. The terminal displays available commands at each prompt and uses one-based hand and block numbers. It shares the card engine and local progression with Qt. Its interface is text-only and omits the timed strike, audio and mouse previews.

| Command during placement | Action |
| --- | --- |
| `play 2 7` | Place the second hand card beginning at block 7. |
| `cast 3` | Cast the third hand card as an instant spell. |
| `cast 3 2` | Use Mirror Cache in slot 3 to copy slot 2. |
| `inspect 2 7` | Inspect the seventh block of player 2. |
| `pass` or `exit` | Pass when no legal move remains or leave the match. |

Go to **clans**. Use **list**, **create** or **join** to find a group. Creating one costs 100 coins and produces a six-digit code. A player can belong to one clan. A leader uses **start-war** with another clan's code. Neither clan can already have an active war.

Random pairings are limited to the size of the smaller clan. Use **play-war** and sign in with the scheduled opponent. The side with more wins takes the war. A tie schedules one leader duel, and another tie ends in a draw. The winning clan earns three points. Its distinct participants each receive `floor(300 / participant count)` coins.
