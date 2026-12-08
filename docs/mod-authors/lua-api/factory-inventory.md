---
title: Factory and inventory
parent: Lua API
grand_parent: Mod authors
nav_order: 13
---

# Factory and inventory

Two optional modules, installed by `mscore.lua` when their file loads: `MSCore.inv` (`mscore_inv.lua`) and `MSCore.factory` (`mscore_factory.lua`). Native wrappers that the factory module uses are in `MSCore.factory_native`, which is the same table as `MSCore.factory.native`. Every name is in the [API index]({{ site.baseurl }}{% link mod-authors/api-index.md %}).

Station and inventory writes change what the player owns. Read [Inventories, refunds and builds]({{ site.baseurl }}{% link mod-authors/game-internals/inventories-refunds-builds.md %}) first.

## MSCore.inv

Slot records: `{ item = name or nil, amount = n, max = stack size }`. An empty slot has `amount` 0.

| Function | Args | Returns | Notes |
|---|---|---|---|
| `inv.slots(inv)` | Inventory object | list of slot records | Native read first (`factory_native.read_inventory` by `inv.ID`), Lua `ItemSlots` read as fallback. Empty list when `inv` is invalid. |
| `inv.total(inv, item)` | Inventory, item name | number | Sum of `amount` for that item name. |
| `inv.free_space(inv, item, amount)` | Inventory, item object or name, number | `fits, room` | Slot math only. Uses `MaxStackSize` (not `StackMultiplier`), so it is conservative. |
| `inv.room_from_slots(slots, item, max)` | slot list, name, stack size | number | Pure. Free part of the stacks of `item` plus empty slots x `max`. |
| `inv.stack_multiplier(inv)` | Inventory | `m, pct` or `nil` | Read only. `pct = (m - 2) * 50`; `m = 2` is +0 %. |
| `inv.find_container(parent_id, class_name)` | number, class name | object or `nil` | One `FindAllOf` per call. Matches `ParentID` and class name. |
| `inv.stage_moves(slots, shortfall)` | slot list, number | `picks, remaining` | Pure. Whole slots in order until `shortfall` is covered. `remaining` 0 = covered. |
| `inv.moveout_slots(slots, items)` | slot list, `{ {item=, amount=}, ... }` | `picks, short` | Pure. Whole slots per item, each slot used once. `short` lists what is still missing. |

Pure functions run in any Lua 5.4 state, so they can be tested without the game.

### Example

```lua
local MSCore = require("mscore")
MSCore.require(3)

local inv = MSCore.inv
local slots = inv.slots(player_inventory)   -- player_inventory: an Inventory object you already hold
local have = inv.total(player_inventory, "Iron Ore")
local fits, room = inv.free_space(player_inventory, "Iron Ore", 50)
print(("iron %d, room for 50: %s (%d)"):format(have, tostring(fits), room))
```

`player_inventory` is a placeholder. Get the real object from your own code. Not yet run in game.

## MSCore.factory

Loaded by `mscore.lua` through `load_optional("mscore_factory")`. Parsers turn the native text into tables. The natives behind them are listed under `factory_native` below.

| Function | Args | Returns | Notes |
|---|---|---|---|
| `factory.parse_station(text)` | `read_station` text | `blocks, machines` | `B` lines: `class, gx, gy, h, rot, path, bid, mids`. `M` lines: `id, cls, x, y, h, rot, cfg`. `cfg` is `nil` when unreadable, `""` when empty, else raw bytes. |
| `factory.parse_docks(text)` | `read_docks` text | rows `{machine_id, block_id, parent_id, class, name, raw_id}` | |
| `factory.parse_block_class(text)` | `read_block_class` text | `info` or `nil, err` | `info`: `station`, `ship` (booleans), `machines`, `min`, `max` (`{x,y,z}`), `cost` (`{ {item, amount}, ... }`). |
| `factory.parse_inventory(text)` | `read_inventory` text | slots `{item, amount, max}` | `item` is `""` for an empty slot. |
| `factory.recipes()` | - | list `{name, obj}` | One `FindAllOf("Recipe")`, cached while every entry is valid. An empty result is not cached. |
| `factory.recipe_by_name(name)` | recipe asset name | `{name, obj}` or `nil` | Uses the cache; rebuilds on a miss. |
| `factory.recipes_reset()` | - | - | Clears the recipe cache. |
| `factory.footprint(dat, rot)` | machine DAT name, rotation | footprint `{w, h}` | Table `factory.tables`; odd rotation swaps `w` and `h`. |
| `factory.layer(h)` | height | number | `(h or 0) // 8`. |
| `factory.floor_rects(blocks, tbl)` | block list, `factory.block_floor` table | floor rectangles | Layout helper. Signature only; not described further here. |
| `factory.validate_place(floors, existing, m)` | floors, existing machines, machine | check result | Layout check before a place. Signature only; read the source comment before use. |
| `factory.encode_cfg(c)`, `factory.decode_cfg(b)` | config table / raw bytes | bytes / table | `MachineConfigData` encoding. Signature only. |
| `factory.encode_splitter(c)`, `factory.encode_ug(len, mk)` | config | bytes | Splitter and underground belt config. Signature only. |
| `factory.cfg_hex(hex)`, `factory.to_hex(b)` | hex string / raw bytes | raw bytes / hex string | Conversion helpers. |
| `factory.install(MSCore)` | `MSCore` | module | Sets `MSCore.factory`. |

`factory.tables`, `factory.block_floor`, `factory.UG_MAX` and `factory.PAD` are data tables. Their values are in the source file.

## factory_native (native writes)

All of these need the DLL and return `true`, or `nil, err` / `false, err`. Each name here is the Lua wrapper in `mscore.lua`. The `MSCoreNative_*` global behind it is in the [native bridge]({{ site.baseurl }}{% link mod-authors/lua-api/native-bridge.md %}) page.

| Function | Args | Returns | Native API | Notes |
|---|---|---|---|---|
| `find_buildable(datName)` | Buildable name, e.g. `DAT_Refinery` | object or `nil` | 4 | Cached per name in Lua; a cached object is reused only while `IsValid`. |
| `place(station, datName, x, y, h, rot, cfgBytes)` | station id, name, grid, rotation, raw cfg | `ok, err` | 4 | cfg above 64 KiB is refused. Build receiver is `0` (world). |
| `disassemble(id, mass)` | target id, mass flag | `ok, err` | 4 | |
| `set_recipe(machine, recipeObj, amount, cfgBytes)` | machine id, Recipe object, amount, `""` or 4 bytes | `ok, err` | 4 | cfg above 64 KiB refused. |
| `port(machine, port)` | machine id, port index | `ok, err` | 4 | Toggles the port. |
| `inv_move(prim, sec, slot, action, receiver)` | inventory ids, slot, action, receiver | `ok, err` | 4 | The C export note says receiver `0` is dropped by the game. Whether the Lua form behaves the same is unverified here. |
| `read_station(stationId)` | station id | `blocks, machines` or `nil, err` | Lua only | Needs native 0.8.0+ (`read_station` global). |
| `read_docks(stationId)` | station id | rows or `nil, err` | Lua only | 0.8.3+. |
| `read_inventory(invId)` | inventory id | slots or `nil, err` | Lua only | 0.7.3+. |
| `read_block_class(classPath)` | full class path | `info` or `nil, err` | Lua only | 0.8.0+. |
| `rename_dock(receiverId, text)` | dock id, text | `true` or `nil, err` | Lua only | 0.8.3 build 3+. |
| `rename_ship(shipId, text)` | ship id > 0, non-empty text | `true` or `nil, err` | Lua only | Same command as `rename_dock`, ship id as receiver. The name shows after the next ship scan. |
| `set_dock_filter(receiverId, index, itemName, bLoading)` | dock id, row, item name, loading flag | `true` or `nil, err` | Lua only | Needs a newer build (the error says so). |
| `inv_split(invId, src, amount, dst)` | inventory id, 0-based slots, amount | `true` or `nil, err` | Lua only | 0.7.6+. Local edit, not a game command: co-op clients do not see it. |
| `add_block(station, classPath, x, y, h, rot)` | station id, class path, grid | `true` or `nil, err` | 5 | 0.8.0+. |
| `remove_block(station, classPath, x, y, h, rot)` | same as `add_block` | `true` or `nil, err` | 5 | Removes the first pending entry matching class and grid. |
| `pending(station, apply, reset, primary, player, editing)` | station id, booleans, inventory ids, block id or 0 | `true` or `nil, err` | 5 | Exactly one of `apply` / `reset`. `apply` needs `primary` and `player` > 0. |

Notes:

- Every write runs on the game thread. Native code must not keep a Buildable pointer across a level or save load. The Lua cache checks `IsValid` for you.
- The mod-side cfg is raw bytes, not a table. Use `factory.encode_cfg` or the parsers above to build it.

Not verified in game: all the factory writes on this page.
