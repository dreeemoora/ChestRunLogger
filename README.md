# Chest Run Logger

A [GWToolbox++](https://github.com/gwdevhub/GWToolboxpp) plugin for Guild Wars that records every locked
chest you and your party open during a chest run, with the chest's position on the map, and turns your
logs into a **spawn map** page you can open in any browser.

It only reads what the game client already shows you and writes files on your own PC.
It never plays for you, sends anything online, or changes the game.

- [Installing](#installing)
  - [Checking the DLL](#checking-the-dll)
- [How it works](#how-it-works)
  - [Recording](#recording)
  - [Identified mods](#identified-mods)
  - [Spawn maps](#spawn-maps)
- [Files it writes](#files-it-writes)
- [Compiling it yourself](#compiling-it-yourself)
- [Changelog](CHANGELOG.md)

---

## Installing

Needs **GWToolbox++ 8.35 or newer** (for an older Toolbox, use release 1.2.1).

1. If an older version is loaded in Toolbox, unload it first (Toolbox > Settings > Plugins).
2. Download `ChestRunLogger.dll` from the latest release on the
   [Releases page](https://github.com/dreeemoora/ChestRunLogger/releases/latest) and copy it into your
   Toolbox plugins folder:
   `Documents\GWToolboxpp\<your Toolbox profile>\plugins\`
3. In game, open Toolbox > Settings > Plugins and load it (or restart Toolbox).
4. Open the **Chest Run Logger** window from the Toolbox main window.

### Checking the DLL

The DLL is never built on a personal PC: GitHub builds it from the source in this repository with the
public [build script](.github/workflows/build.yml), and publishes it with the build log.
You can check this in two ways:

- **It was built by GitHub from this source:** each release carries a build attestation signed by GitHub.
  With the [GitHub CLI](https://cli.github.com/) installed, run in the folder holding the DLL:
  ```
  gh attestation verify ChestRunLogger.dll -R dreeemoora/ChestRunLogger
  ```
  It shows the exact commit and build run that produced your file. Any other file fails the check.
- **Your download is intact:** compare its SHA-256 with the one in the release notes (also in
  `ChestRunLogger.dll.sha256`). In PowerShell:
  ```
  Get-FileHash ChestRunLogger.dll -Algorithm SHA256
  ```

Or compile it yourself, see [Compiling it yourself](#compiling-it-yourself).

---

## How it works

### Recording

- **"Logging active" starts unticked every time you launch the game**, on purpose.
  Nothing is written while it is off.
- Tick it on **one** account. If you multibox, that one account records the chest loot of the
  whole party (everyone in compass range), with who opened each chest.
- A **run** starts when you enter an explorable area with logging on and ends when you leave it
  (or untick logging). Each run gets an id like `20261212-135138`.
- **One row per item** that came out of a chest: date, time, run id, map, NM/HM, party size,
  Favor of the Gods, chest number in the run, chest name, chest coordinates (x, y, z), who opened it,
  then the item: name, quantity, value, rarity, type (Armor, Wand, Staff…), profession,
  requirement, damage, dye and raw mods.
- Lockpicks before/after and "lockpick broke" are filled in only for the logging account
  (the game does not show other accounts' inventories).
- Locked chests you saw but did not open get one row with the item columns empty, so you can see
  the chests you skipped.
- **`picked_up`** (last column): `yes` once the item was picked up, `no` if it was left on the ground.
  The game client of the player who opened the chest writes it, so that account needs the plugin loaded
  (logging can stay off there). Empty means unknown.
- **Drops the logging account missed:** sometimes the game never shows the logging account a party
  member's chest drop. The account that opened the chest always sees its own drop, so when it finds no
  row for it, it adds the row itself, in the same run and chest. For this, load the plugin on every
  account (logging stays ticked on one only). The window of that account says how many rows it added.
  Lockpick columns stay empty in those rows, and the logging account's session counts do not include
  them.
- The window shows, for the current run and the whole session: chests opened per player, value and
  gold count per player, items per rarity, your lockpick use and retention, the chests on this map
  (opened by whom, or not opened), and the loot.
- If the CSV is open in Excel when the plugin wants to write, the lines are kept and written as soon
  as Excel closes it (a red line in the window tells you).

![The plugin window: session stats per player and the loot of each chest](images/plugin-window.png)

### Identified mods

Items drop unidentified, so their mods are unknown when the chest opens. Three columns
(`identified_name`, `identified_mods`, `identified_raw_mods`) are filled in later, when the item is
identified. `inscribable` is corrected at the same time.

- **"Identify & log"** identifies every unidentified item in bags 1–4 (not storage), one at a time,
  superior identification kits first, the kit with the fewest uses left first. If you run out of kits,
  buy one and press it again: it carries on with what is left.
- Items you identify yourself (by hand, or with Toolbox's own Identify all) while the plugin is loaded
  are logged too.
- **Identified without the plugin loaded?** Press "Identify & log" anyway: blue, purple and gold items
  already identified in bags 1–4 are caught up too, but only when every mod the item showed when it
  dropped is still on it (the drop's raw mods are its fingerprint). An item that is already logged is
  never written twice.
- **Multibox:** load the plugin on every account but tick "Logging active" on one only. Each account
  fills in the rows of its own drops whenever it identifies them, even days later.
- **Matching:** an identified item goes to a row of its own account that has no mods yet, with the same
  model, skin, type, rarity, requirement and maximum damage, and only if every raw mod the item showed
  when it dropped is still on it (they survive identification exactly, which makes a strong
  fingerprint). Rows marked `picked_up` = `no` are never used, rows marked `yes` come first. If several
  rows still fit, the newest drop is used: your bags hold your latest drops, older rows are often items
  sold or salvaged unidentified. Bag slots are never used, so items moving around in your inventory do
  not matter.
- Items that did not come out of a logged chest are identified but not logged.
- Several game clients can write at the same time: each one locks the file and waits its turn.

### Spawn maps

- **Map shape:** at the start of your first logged run on a map, the plugin saves the walkable area and
  the portals to `maps\<map name>.json` ("Export map shape" does it by hand).
- **Exit names:** when you enter an explorable area, the plugin guesses where each portal leads from the
  game's world map. When you walk through a portal (or arrive next to one), the real destination replaces
  the guess. Where a map is entered without a portal next to you (Bukdek Byway from Kaineng Center, for
  example), the place you arrive at is recorded as the exit to the map you came from.
  **"Exit names"** in the window lists every portal of the map, even those without a name: type the
  right name and press Enter. A name you type is never replaced; empty the box to remove it. Everything is kept in `maps\exits.csv`.
- **"Make spawn map":** choose a map and press the button. It reads `runs\<map name>.csv`, writes
  `maps\<map name>.html` and opens it in your browser. The page works offline and is a single file.
  It shows:
  - the real outline of the map, north up, with the exits and their names;
  - every chest you opened, grouped into **spots** (chests within 800 units of each other); bigger,
    darker circles = a chest was there in more runs, with the % of runs;
  - **Show:** switch everything between all runs, normal mode only and hard mode only;
  - **Normal mode vs hard mode:** runs, chests per run, golds and purples per run, gold and purple
    rates, lockpick breaks, with the hard mode difference in %;
  - **Mods on identified weapons:** one block per weapon type, with inherent mods
    (none / single / dual for wands, offhands and shields), every mod with how many items had it,
    and the base stats; click a line for the values seen and the skins;
  - **Requirements:** per type and requirement: items, golds, purples and "At max %" (items with the
    best damage, energy or armor of that type); click a line for every value seen;
  - sortable lists: **Drops by item type**, **Skins and their drop rate**, **Spots** and
    **Drops by location** (click a circle on the map to see only what dropped there).
- **Skins that share a name** get the Guild Wars wiki skin in brackets, for example
  *War Hammer (ram)*. 41 shared names are known in advance; they are listed in `maps\skin_names.csv`,
  which you can edit. A skin not on that list shows its number.
- **Your own notes** are kept in your browser for that map, and stay when you remake the map:
  draw your route, pin notes on the map, a free text box. **"Save a copy to share"** downloads the page
  with your route and notes stored inside it.
- How to read the %: runs with a chest at that spot / runs you logged on that map. Only opened chests
  are logged, so spots you never walk past look emptier than they are. The numbers start to mean
  something after roughly 20–30 runs on a map.

![Spawn map of Skyward Reach: chest spots over 88 runs, with exits and a hand-drawn route](images/spawn-map.png)

| Normal vs hard mode, notes, drops by item type | Mods on identified weapons | Requirements |
|---|---|---|
| ![Normal mode vs hard mode, My notes and Drops by item type](images/nm-hm-notes-item-types.png) | ![Mods on identified weapons, shield block open](images/mods-on-weapons.png) | ![Requirements, sword block open](images/requirements.png) |

### Notes

- Favor of the Gods: if Toolbox's own Favor tracker is turned off, the plugin types `/favor` in chat
  about once a minute to know whether favor is active.
- Chests opened out of the logging account's compass range are not seen and not recorded.

---

## Files it writes

Everything goes to `Documents\GWToolboxpp\<your Toolbox profile>\plugins\ChestRunLogger\`
("Open log folder" opens it):

| File | Content |
|---|---|
| `runs\<map name>.csv` | One row per chest item (or unopened chest). Starts with a `sep=` line so Excel splits the columns whatever your Windows language. |
| `maps\<map name>.json` | Map outline and portals. |
| `maps\<map name>.html` | The spawn map page. |
| `maps\exits.csv` | Learned, guessed and typed exit names. |
| `maps\skin_names.csv` | Names for skins that share an item name. |

Two maps with the same name get ` (<map id>)` added to the file name.
If a plugin update adds columns, your CSV gets them in place. A CSV with columns the plugin does not know
is renamed `_old_<date>` and a new one is started. Use the same plugin version on every account.

---

## Compiling it yourself

The plugin is built inside a GWToolbox++ source checkout and uses the GWCA library that comes with it.

**Requirements** (the same as GWToolbox++ itself, see its README)
- Python 3.9+ and [Node.js](https://nodejs.org/) (Toolbox builds its launcher page with it).
- CMake 3.29+ and Ninja: `bootstrap.bat` installs them with winget when they are missing.
- Git.

**Steps** (in PowerShell)

1. Get GWToolbox++:
   ```
   git clone https://github.com/gwdevhub/GWToolboxpp.git
   cd GWToolboxpp
   ```
2. Copy the `ChestRunLogger` folder of this repository to `GWToolboxpp\plugins\ChestRunLogger\`.
3. Open `GWToolboxpp\cmake\gwtoolboxdll_plugins.cmake` and add this line at the end, after the
   `add_tb_plugin(ExamplePlugin)` block:
   ```cmake
   add_tb_plugin(ChestRunLogger)
   ```
4. Install the compiler (llvm-mingw, into the checkout) and configure, then build only the plugin:
   ```
   .\bootstrap.bat
   cmake --build build\Windows\relwithdebinfo --target ChestRunLogger
   ```
   If the configure stops with an error in `cmake/launcherpage.cmake`, change `NAMES npm npm.cmd` to
   `NAMES npm.cmd npm` in that file and run `bootstrap.bat` again.
5. The DLL is in `bin\RelWithDebInfo\ChestRunLogger.dll`. Install it as described in
   [Installing](#installing).

**Source files**

| File | Content |
|---|---|
| `ChestRunLogger.h` / `.cpp` | The plugin: recording, identifying, CSV files, map shape and exits, the Toolbox window. |
| `SpawnMapTemplate.h` | The spawn map web page (HTML, CSS, JavaScript), stored as raw string chunks under 16 KB each. The plugin fills in the data and writes the `.html` file. |

The release DLLs are built against GWToolbox++ commit
[`860d11c`](https://github.com/gwdevhub/GWToolboxpp/commit/860d11c611a9c5ff19a2c29b35d251bef682aaf5)
(release 8.35, 29 December 2026); [`.github/workflows/build.yml`](.github/workflows/build.yml) does exactly
the steps above on a GitHub machine. If a newer Toolbox changes the plugin interface or GWCA, the plugin
may need small changes to compile.
