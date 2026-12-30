# Changelog

## 1.3.0

- **Works with GWToolbox++ 8.35.** That version changed how plugins are loaded and rejects every plugin
  built before it. This release needs Toolbox 8.35 or newer; on an older Toolbox, keep 1.2.1.
- Your existing files and settings are kept.
- **Name any portal.** "Exit names" now lists every portal of the map, even those the plugin has no name
  for yet, so you can type a name without walking through. Emptying the box removes a name.
- Update every account at the same time.

## 1.2.1

- **Drops the logging account missed are now logged.** Sometimes the game never shows the logging
  account a party member's chest drop, so that item had no row (and later showed up as "identified not
  from a logged chest"). The account that opened the chest always sees its own drop: when it finds no
  row for it, it now adds the row itself, in the same run and chest, with its `picked_up` value. The
  row goes at the end of the file, and its lockpick columns stay empty.
- For this, **load the plugin on every account** (logging stays ticked on one only). The window of
  each account shows how many rows it added.
- Update every account at the same time.

## 1.2.0

- **New `picked_up` column (yes / no).** Sometimes you open a chest but have no time to pick up the
  loot. The game client of the player who opened the chest now watches its drops and writes `yes` once
  the item is picked up, or `no` if it is left on the ground. A `no` row never gets mods.
- **Stricter mod matching.** An identified item now fills a row only when every mod it showed when it
  dropped is still on it. Look-alike items that did not come from a logged chest (monster drops, for
  example) no longer fill a chest row.
- **Exit names in the window.** A new "Exit names" section lists the exits of the current map. Type the
  right name and press Enter to fix a wrong guess. Names you type are kept and never replaced by later
  guesses or walks.
- **Entrances without a portal.** Some maps are entered from a town without a portal next to you
  (Bukdek Byway from Kaineng Center, for example). The plugin now records where you arrive as the exit
  to the map you came from, and the spawn map shows it.
- `maps\exits.csv` is now safe with several game clients: each one locks it, reads it, makes its change
  and writes it back, so clients no longer overwrite each other's exits.
- When an update adds columns, your existing CSV gets the new columns in place instead of being renamed
  `_old_`. Only a CSV with columns the plugin does not know is still moved aside.
- **Update every account at the same time.** An older version that is logging would see the new columns
  and move the CSV aside as `_old_`.

## 1.1.0

- **Catch up items identified without the plugin.** "Identify & log" now also picks up blue, purple
  and gold items in bags 1–4 that were already identified while the plugin was not loaded, and fills
  in their mods. An item is caught up only when every mod it showed at the drop is still on it, and an
  item that is already logged is never written twice.
- The window shows how many items were caught up, next to "Mods logged".

## 1.0.0

- First public release: chest logging per map, identified mods, spawn map pages.
