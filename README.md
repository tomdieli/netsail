# NetSail

NetSail is a standalone C99 multiplayer implementation workspace.

## Layout

- `include/netsail/`: interface for the server/client transport.
- `src/protocol.c` and `src/protocol_messages.c`: length-prefixed transport
  and versioned JSON message encoding/decoding.
- `src/client/ui/input/`: curses prompt and command collection.
- `src/client/ui/display/`: curses panels, map, status, and log rendering.
- `src/client/ui/inspect/`: read-only ship reports shared by preview and client.
- `src/shared/`: battle model and reusable movement rules shared by the server
  and client.
- `src/shared/game_session.c`: session-level player records and ship ownership
  assignments, independent of scenario nationality.
- `data/source/scenarios.c`: vendored original Sail scenario catalog; this is
  the source of truth.
- `data/source/sail.h`: minimal legacy type and enum definitions required to
  compile the catalog importer.
- `data/scenarios/`: JSON scenarios generated from the catalog for the preview,
  client, and server.
- `tools/scenario_import.c`: deterministic JSON generator for the full catalog.
- `src/client/command/`: command state machine and combat rules split into
  geometry, targeting, damage, and resolution modules.
- `src/client/shared/`: client-side battle helpers.
- `src/server/`: authoritative server process, turn-phase state, and
  simultaneous movement-order resolution.
- `src/shared/scenario.c`: generic JSON scenario loader and validation.
- `tests/fixtures/`: mock battle data used only by tests and the local preview.
- `tests/preview/`: curses preview UI controller and local rule emulation.
  This is demo code, not the production network client.
- `tests/`: protocol and command state-machine tests.

The preview executable uses mock data and does not connect to the server.
Movement input is parsed and applied to a private local copy of the mock battle
so the map can preview successful moves. The movement simulation follows Sail's
ship-class and wind-effect table, rigging, sail setting, movement allowance,
and turning allowance. `wind_from` uses Sail's convention: the heading is the
direction the wind comes from. Fire and load commands also update the private
preview: fired broadsides become empty, and loading immediately selects new
ammunition. Other controls remain descriptive previews and do not change game
state. Completed command summaries are added to the local message log.

The network server runs Unfouling before Movement. Players with fouled contacts
submit a yes/no decision for each contact they can attempt to clear; players
with no such contacts submit nothing. Each attempted unfouling succeeds on a
roll of 1 or 2. Movement orders are required only from ships able to move, so a
ship that remains fouled does not need to submit a pass or a movement order.
The server validates and stages all required movement orders, then replays them
simultaneously by notation step. It resolves collisions using Sail's hull-range
geometry and gun-strength push rule; a collision stops both ships and fouls
them on a roll of 1–3. The server broadcasts ship positions and symmetric foul
contacts after Unfouling and Movement resolution. During Grappling, each
eligible ship/contact pair receives a grapple or ungrapple decision; ships
without eligible contacts submit nothing. Attempts succeed on a roll of 1 or 2,
and same-country attempts succeed automatically. Grappled ships are snagged
and cannot move. Combat follows Grappling: each loaded broadside with a legal
target can fire or hold, and the server resolves shots and broadcasts damage
and ammunition updates. Empty broadsides
with guns and crew can be reloaded with grape, chain, round, or double shot
during Combat; reloads are applied before shots resolve, and a broadside cannot
both fire and reload in the same Combat phase. Players with no legal shots or
reloads are told Combat is being skipped for them; they submit no pass. Melee
and wind-change phases remain placeholders skipped between movement rounds.

The original Sail catalog is kept inside `netsail/` and is the source of truth.
`make scenario-data` compiles the vendored catalog with the small compatibility
header and generates JSON files in `data/scenarios/`. The generic loader
validates scenario metadata and ship movement/combat profiles; both network
processes load the same generated JSON. The session and protocol support
scenarios with one to 256 ships and ownership splits from one player to one
player per ship. Generated scenarios preserve the original fleet and scenario
data, including wind-change settings and each ship's total gun count. `make`
and `make check` regenerate this data; the generated files can also be
refreshed directly with `make scenario-data`.

Game-session ownership is separate from scenario data: every ship is assigned
to one player, and each player must own at least one ship. A session supports
from one player up to one player per ship. The server validates ownership on
each submitted unfouling, movement, or combat order. Players are not asked to
pass when their ships have no legal action in the current phase.

The battle map represents each ship with a bow character and a stern
character, positioned for any of the eight compass headings. The bow indicates
nationality/status; the stern character is the ship's number within its
nationality. The narrow right-side status panel shows the turn, wind, and
active ship's condition beside the wind compass. The fleet panel gives each
ship a single row with its symbol and abbreviated name, highlighting the
active ship and marking rigging damage; wider terminals show additional ship
condition details. The battle map follows the active ship, showing one chart
coordinate per terminal cell so movement directions remain consistent with
the chart. The map occupies the left side, with the message log below it. Pane
sizes adapt to the terminal, and the map uses the remaining width. In the fleet
panel, `!` after a ship's symbol indicates that it is fouled.

## Build, test, and run

Requires a C99 compiler, ncurses and JSON-C development files, and `pkg-config`.
Run these commands from the `netsail/` directory:

```sh
make
make check
make scenario-data
./build/netsail-preview
```

Sources compile to separate objects under `build/`, with generated header
dependencies, so incremental builds only recompile affected modules.

The shared domain code is grouped by responsibility: `src/shared/battle/`
contains battle state, contact, geometry, and random helpers, while
`src/shared/rules/` contains the movement and combat rules. These rule modules
are used by both the authoritative server and the curses client; client input,
display, and command handling stay under `src/client/`.
The curses display is split into a layout/orchestration module,
`curses_display_map.c`, `curses_display_status.c`, and
`curses_display_log.c`; `curses_display.h` remains the public display API.
Curses input is divided into command-phase collection, reusable prompt
primitives, text and target collection, and help/fire-aim prompts;
`curses_input.h` remains its public API.

The preview requires a terminal at least 70 columns wide and 23 rows high.
At startup, use Up/Down (or `j`/`k`) to choose from the generated Sail
scenarios and press Enter. Page Up/Down scrolls longer lists; `q` exits the
selector. To use another scenario directory, pass it as the optional argument:
`./build/netsail-preview path/to/scenarios`. Press `?` for a controls summary
after selection. Press `q` to quit; Esc cancels an active prompt. Each command
prompt identifies the current turn and country to move. In the preview, `]`
advances through Unfouling, Movement, Fouling, Grappling, Combat, Melee, and
Wind change; the current phase is shown in the status line. The game-status
panel shows the selected scenario's local preview state.

### Player inputs

- `m`: enter a movement string (`l`/`r` turn, `1`-`7` forward, `b` backward,
  `d`/`0` drift alone), then Enter. Movement strings can combine steps, such as
  `1l1` (forward, turn, forward); consecutive turns are not allowed.
  Successful movement updates the active ship's heading and map position in
  the local mock simulation. Submit it during the Movement phase; collision
  resolution follows when advancing to Fouling.
- `i`: report the nearest active other-player ship(s), including range, relative
  bearing, target heading (HDT), hull, crew, rigging, guns, and loaded
  ammunition.
  Equally close ships owned by other players are all reported. `I` lists all
  other-player ships ordered by range with a compact combat summary.
- `f`: resolve eligible loaded broadsides; the log names the ammunition,
  target, range, aim, rake status, hit modifier, damage categories, and damage
  roll. Result shorthand: H hull, G guns, C crew sections, R rigging. Raking
  fire uses the improved rake hit table (stern rakes get a further +1
  modifier). Fired broadsides are unloaded and can be reloaded.
- `l`: load an empty left/right broadside (`l`/`r`) with ammunition (`r`ound,
  `d`ouble, `c`hain, `g`rape). In the preview the load takes effect
  immediately; loaded broadsides must be fired before they can be loaded again.
- `u`: during Unfouling, choose a fouled ship and attempt to unfoul (`y`/`n`).
- `g`: during Grappling, choose a target and attempt to grapple/ungrapple
  (`g`/`u`). Collisions can create fouling during movement resolution.
- `b`: during Melee, choose a target fouled or grappled with the active ship,
  then assign boarding and defensive crew sections (`0`-`3`). `B` recalls
  boarding parties in that phase.
- `c`: confirm sail change (`y`/`n`); `r`: choose hull/guns/rigging repair
  (`h`/`g`/`r`).
- `s`: type a signal; `F`: find other-player ships by their two-character code:
  `a?` finds every other-player ship with bow symbol `a`; `a0` finds one ship.
  Wildcard searches list matching ships; an exact code shows range, relative
  bearing, heading, position, movement, condition, crew, rigging, guns,
  carronades, and ammunition.
- `L` / `B`: request unloading / recall of boarding parties; `v`: version.
- `C`, `U`, `D`/`N`, `H`, `J`, `S`, Ctrl-L: view/redraw commands. In this
  preview they report the input but do not change the view.

The right-side fleet panel shows one full-detail card for each ship assigned to
the client, one card at a time; use Up/Down to browse. Cards include heading
and position (compact form `H<heading>@x,y`), hull, crew, guns, carronades,
rigging, and loaded ammunition.
Movement, loading, fire, and the fouling, grappling, and boarding previews
update a private local mock battle; information commands write reports about
other players' ships to the log. Contact state is tracked for the active ship
and its targets, while other ships remain stationary. Fouling checks final
positions after movement; the preview does not resolve simultaneous movement,
collision pushing, or server-authoritative melee. Other accepted commands
remain previews and do not change game state. Page Up/Down scrolls through
longer reports. Movement prompts show available movement and turns for the
active ship's current heading. The simulator rejects commands that exceed its
changing wind-dependent speed allowance. Combat reports show the hit-table
result, not a server-confirmed result.

### Networked multiplayer game

Start the server:
```sh
./build/netsail-server
```

The server defaults to `127.0.0.1:4040` and accepts an optional bind address,
port, scenario file, and ship-owner list. By default it loads
`data/scenarios/00-ranger-vs-drake.json`, uses two players when the scenario
has at least two ships (one otherwise), and alternates ships between those
players in scenario order. An explicit owner list overrides this default and
contains one zero-based player ID per ship. IDs must be contiguous, and each
player must own at least one ship. For example, `0,0` assigns both ships in
the default scenario to one player; `0,1` gives one ship to each of two
players. The first client to connect is player 0, the next is player 1, etc.
The existing movement rules still restrict ship positions to the 0–100 chart;
some imported historical scenarios contain off-chart coordinates (for example,
`02-arbuthnot-and-des-touches.json`) and need separate coordinate handling
before those ships can submit valid movement orders.
In separate terminals, start the server and clients:

```sh
./build/netsail-client
```

The client also accepts an optional server address, port, and scenario file.
If a ship has fouled contacts, the client asks whether to attempt to unfoul
each one before movement. For every ship able to move, press `m`, enter
movement notation, and press Enter to submit; ships unable to act are skipped
automatically, and `q` quits. A player owning multiple movable ships enters an
order for each one. While choosing an order, `i` reports the nearest other
ships, `I` lists all other-player ships, and `F` searches by ship code; these
read-only reports use the latest server-synchronized battle state and return
to the movement prompt. After movement, the client asks whether to attempt to
grapple or ungrapple each eligible contact; a declined attempt is recorded as
skip, while players with no eligible contacts send nothing. Combat then prompts
each legal loaded broadside for an aim (`h` hull / `r` rigging), or a fire/hold
decision when aim selection does not apply. An empty broadside that can reload
prompts for `r` to reload or
`n` to skip, then lets the player choose ammunition. The server validates and
resolves reloads before shots, then broadcasts combat reports and updated
damage and ammunition. If a player has no legal shots or reloads, the client
reports that Combat is being skipped and waits without submitting an order.
The server runs one game at a time. Disconnecting any client ends that game.
To select a different scenario, pass the same scenario-file path to the server
and each client:

```sh
./build/netsail-server 127.0.0.1 4040 data/scenarios/00-ranger-vs-drake.json
./build/netsail-client 127.0.0.1 4040 data/scenarios/00-ranger-vs-drake.json
```

For custom ownership, pass the comma-separated owner IDs after the scenario:

```sh
./build/netsail-server 127.0.0.1 4040 data/scenarios/00-ranger-vs-drake.json 0,0
```

Generated filenames start with the original catalog index and then a readable
scenario-name slug.

Messages are JSON objects with protocol version `v: 6`, carried inside the
existing four-byte network-byte-order length prefix. Welcome messages include
the player ID and its assigned ship IDs. Message types include `join`,
`welcome`, `unfouling_order`, `unfouling_resolved`, `movement_order`,
`order_ack`, `grappling_started`, `grappling_order`, `grappling_event`,
`grappling_resolved`, `combat_started`, `combat_order`, `reload_order`,
`combat_event`, `combat_resolved`, and `error`.
