---
title: "Native C API"
---

# Native C API

The native part is `MSCore.dll`, installed as `ue4ss\Mods\MSCore\dlls\main.dll`.
It exports C functions (`MSCore_*`) that other native mods (C++ UE4SS mods) call with `GetProcAddress`.

- **Current native API level: 35.** `MSCore_api()` returns `35`.
- This counter is separate from the Lua API version (3).
- Check `MSCore_api()` before you use an export that a later level added.


## Levels

Each level adds exports. A mod that needs an export checks the level first, for example `MSCore_api() >= 4` for the factory exports.

| API level | Added exports | Where documented |
|---|---|---|
| 3 | `MSCore_scan`, `MSCore_chunk_hold`, `MSCore_chunk_release`, `MSCore_chunk_ready` | [Exports](#exports). A mod that needs them refuses to load below 3. |
| 4 | `MSCore_send_typed`, `MSCore_find_buildable`, `MSCore_build_place`, `MSCore_disassemble`, `MSCore_set_recipe`, `MSCore_port_toggle`, `MSCore_inv_move`. Later additions keep level 4: `MSCore_inv_move_to` (0.7.5) and `MSCore_inv_split` (0.7.6). | [Exports](#exports) and [API 4: factory commands](#api-4-factory-commands) |
| 5 | **Lua only, no new C export.** `add_block`, `remove_block`, `pending`, `read_block_class`. | [API 5: station block commands](#api-5-station-block-commands) |
| 6 | **Lua only, no new C export.** `read_docks`, the block id column of `read_station`, and its 9th column `mids`. | see `msc_station.hpp` |
| 7 | `MSCore_chunk_hold2` (radius 0 or 1) | [Exports](#exports) |
| 8 | `MSCore_class`, `MSCore_scan_rocks` | API 8 section |
| 9 | `MSCore_ship_shields` | API 9 section |
| 10 | `MSCore_ship_flight`, `MSCore_ship_set_throttle`, `MSCore_ship_zero`, `MSCore_ship_console`, `MSCore_actor_loc`, `MSCore_world_paused` | API 10 section |
| 11 | `MSCore_ship_repair`, `MSCore_ship_repair_need` | API 11 section |
| 12 | `MSCore_stations` | API 12 section |
| 13 | `MSCore_fleet_tags`, `MSCore_fleet_ships` | API 13 section |
| 14 | `MSCore_ship_hull` | API 14 section |
| 15 | `MSCore_ship_mining_caps`, `MSCore_presence_step` | API 15 section |
| 16 | `MSCore_rockreg_feed`, `MSCore_rockreg_state`, `MSCore_rockreg_get`, `MSCore_rockreg_box`, `MSCore_rockreg_seg`, `MSCore_rockreg_nearest_n`, `MSCore_rockreg_nearest_surface`, `MSCore_rockreg_area_ready`, `MSCore_rockreg_report` | API 16 section (rock registry) |
| 17 | `MSCore_ship_caps` | API 17 section |
| 18 | `MSCore_enemies_near`, `MSCore_ship_fire`, `MSCore_ship_weapon_range` | API 18 section (combat) |
| 19 | `MSCore_dock_kind` | API 19 section |
| 20 to 24 | `MSCore_spawn_practice_enemy` (20), `MSCore_ship_threat` (21), `MSCore_ship_strafe`, `MSCore_ship_strafe_zero`, `MSCore_strafe_tick` (22), `MSCore_enemy_velocity`, `MSCore_enemy_aim` (23), `MSCore_enemy_motion` (24) | API 10 to 24 section |
| 25 | `MSCore_ship_guns`, `MSCore_sim_rate` | API 25 section (ballistics) |
| 26 | `MSCore_enemy_stations` | API 26 section |
| 27 | `MSCore_floaters` | API 27 section |
| 28 | `MSCore_chunk_stats` | [Exports](#exports) |
| 29 | `MSCore_station_zones` | API 29 section |
| 30 | `MSCore_dock_listed` | API 30 section |
| 31 | `MSCore_heal_ship_dock` | API 31 section |
| 32 | `MSCore_jump_cancel` | API 32 section |
| 33 | `MSCore_ship_inv_ids`, `MSCore_inv_slots` | API 33 section |
| 34 | `MSCore_rockreg_count` | API 34 section |
| 35 | `MSCore_world_key` | API 35 section |

The base exports in the [Exports](#exports) table (`MSCore_api`, `MSCore_add_input`, and the rest of the first group) have no level stated.

## How to use it

Call `MSCore_api()` first. Compare it with the level that added the export you need (see the table above), and stop if it is lower.

### Loading from another native mod

Load the MSCore DLL by path, then resolve the exports you need. MiningBenchMod uses a path relative to its own DLL folder.

```cpp
#include <windows.h>

typedef int (*MSCore_api_fn)(void);
typedef int (*MSCore_view_send_fn)(int, long long, long long, wchar_t*, int);

// dll_path: ue4ss\Mods\MSCore\dlls\main.dll, found from your own DLL folder
HMODULE h = LoadLibraryW(dll_path);
if (!h) return false;

auto api = reinterpret_cast<MSCore_api_fn>(GetProcAddress(h, "MSCore_api"));
if (!api || api() < 3) return false;   // API too old or missing

auto view_send = reinterpret_cast<MSCore_view_send_fn>(GetProcAddress(h, "MSCore_view_send"));
wchar_t err[256] = {0};
if (view_send && !view_send(cid, 0, 0, err, 256)) {
    // err holds the reason
}
```

`cid` is the pilot console id (`ID` property) of the ship's `PilotConsoleObject`.

### From Lua (native bridge)

Lua mods use the native bridge instead of `GetProcAddress`. `MSCore.native.export_ok(name)` returns `true` when the DLL exports `name`. It reads the export table only, so it does not show the API level.

```lua
local MSCore = require("mscore")

-- MSCore.native is nil when the DLL is not loaded
if MSCore.native and MSCore.native.export_ok("MSCore_ship_hull") then
    -- the export exists, so the call is safe to make
end
```

### Conventions

- All exports use the C calling convention and are declared `extern "C"`.
- Pointers are game `UObject*` values, passed as `void*`.
- Chunk and location arrays hold 3 `long long` values in `X, Y, Z` order (`ch3`, `arr3`, `long long[3]`).
- The factory exports (API 4) must be called from the game thread (`ProcessEvent` and `FindAllOf` are not thread-safe). Rock registry calls are game thread only, see API 16.
- Functions that take `wchar_t* err, int errlen` follow the [error convention](#error-convention).
- Use a 256 `wchar_t` buffer for `err` so you get the full reason.

## Exports

Every export, in the order of the groups below. Args are listed without the function name. Chunk = `ch3`, location = `arr3`, both `long long[3]`. `Since` is the API level that added the export, or `base` when the page does not state one.

| Export | Since | Args | Returns | What it does | Status |
|---|---|---|---|---|---|
| `MSCore_api` | base | `void` | `int` (`35`) | Native API version. Check it first. | Not verified in game |
| `MSCore_add_input` | base | `int receiver, void* cmd, wchar_t* err, int errlen` | `int` (1 ok, 0 fail) | Sends `DMSPlayerController.AddInputCommand`. `receiver` = ship id. `cmd` = live input command UObject. Does not apply the ShipMovementInputCommand type id fix that `cmd.send` applies. | In game (MiningBench) |
| `MSCore_view_send` | base | `int cid, long long yaw_raw, long long pitch_raw, wchar_t* err, int errlen` | `int` (1 ok, 0 fail) | Sets the view offset. `cid` = PilotConsole ID. `yaw_raw` and `pitch_raw` are raw values, 65536 per degree. | In game (MiningBench) |
| `MSCore_throttle` | base | `int sid, int delta, wchar_t* err, int errlen` | `int` (1 ok, 0 fail) | Sends one ShipMovementInputCommand with `DeltaThrottle = delta`. `sid` = ship id. | In game (MiningBench) |
| `MSCore_find_item` | base | `const char* res, wchar_t* why, int len` | `void*` (Item UObject, or `NULL`) | Looks up an item. `res` = object name, display name (case-insensitive) or numeric ID as text. `NULL` with `why` set on zero or several matches. | Not verified in game |
| `MSCore_find_dock` | base | `const char* name, wchar_t* why, int len` | `int` (dock id > 0; `-1` none; `-2` several) | Looks up a dock by its in-game name (DisplayName). `why` says which case applies when there is no single match. | Not verified in game |
| `MSCore_new_order` | base | `int receiver, const wchar_t* cls, wchar_t* err, int errlen` | `int` (1 ok, 0 fail) | Creates an order. `cls` = class name without the path, for example a DeliverOrder class name. `receiver` = ship id or parent order id. | Not verified in game |
| `MSCore_update_order` | base | `int oid, int target, void* item, int cmp, int amount, wchar_t* err, int errlen` | `int` (1 ok, 0 fail) | Updates order `oid`. `item` = Item UObject or `NULL`. `target` = dock or `0`. | Not verified in game |
| `MSCore_delete_order` | base | `int sid, int oid, wchar_t* err, int errlen` | `int` (1 ok, 0 fail) | Deletes order `oid` of ship `sid`. | Not verified in game |
| `MSCore_autopilot` | base | `int sid, int on, wchar_t* err, int errlen` | `int` (1 ok, 0 fail) | `on`: `0` = off, any nonzero = on. | Not verified in game |
| `MSCore_skip_to` | base | `int sid, int idx, int* before, int* after, wchar_t* err, int errlen` | `int` (1 ok, 0 fail) | Jumps to order index `idx`. `before` and `after` receive `CurrentOrderIndex` around the call. Either pointer may be `NULL`. | Not verified in game |
| `MSCore_filter_send` | base | `int sid, int idx, void* item, int amount, int action, int remove, wchar_t* err, int errlen` | `int` (1 ok, 0 fail) | Sets logistic filter row `idx`. `action`: `0` = LIMIT, `1` = BUFFER. `remove != 0` removes row `idx`. `item` may be `NULL` (empty row). | Not verified in game |
| `MSCore_filters_read` | base | `void* ship, MsFilterRow* out, int max` | `int` (row count, or `-1` on failure) | Copies `min(count, max)` rows into `out`. `out = NULL` or `max = 0`: count only. | Not verified in game |
| `MSCore_warp_send` | base | `int sid, int sys, const long long* ch3, const long long* arr3, int wrap, int set_target, wchar_t* err, int errlen` | `int` (1 ok, 0 fail) | Teleport warp for ship `sid` into system `sys`. `wrap != 0` wraps in piloting on/off. `set_target != 0` sets `bSetTarget` on the command. | Not verified in game |
| `MSCore_arrival` | base | `void* ship, int sys, const long long* ch3, long long dist, long long* arr3, wchar_t* err, int errlen` | `int` (1 ok, 0 fail) | Jump arrival point in sector `ch3` of system `sys`. `dist` = warp arrival distance (raw). `arr3` receives the raw location. | Not verified in game |
| `MSCore_jump_cost` | base | `void* ship, int sys, const long long* ch3, int* cost, wchar_t* err, int errlen` | `int` (1 ok, 0 fail) | `cost` receives the jump cost integer. | Not verified in game |
| `MSCore_chunk_of` | base | `void* obj, long long* ch3` | `int` (1 ok, 0 fail) | Fills `ch3` with the chunk of `obj`. | Not verified in game |
| `MSCore_axes_of` | base | `void* obj, const wchar_t* prop, long long* out3` | `int` (1 ok, 0 fail) | Fills `out3` with the X, Y, Z raw values of the struct property `prop` of `obj`. | Not verified in game |
| `MSCore_sys_id` | base | `void* obj` | `int` (system id) | Solar system id of `obj`. `0` when unreadable. | Not verified in game |
| `MSCore_sec_warp_dist` | base | `void* sec, long long* out` | `int` (1 ok, 0 fail) | Writes `GenParams.WarpArrivalDistance` (raw) of the sector to `*out`. | Not verified in game |
| `MSCore_sectors` | base | `MsSector* out, int max` | `int` (total found, or `-1` on exception) | Writes every SolarSystemSector into `out[0..max)`. `out = NULL` or `max = 0`: count only. | Not verified in game |
| `MSCore_pin_ensure` | base | `void` | `int` (1 when armed) | Arms the map pin hook. Call every tick until it returns `1`. The controller does not exist when the mod loads. | Not verified in game |
| `MSCore_pinned` | base | `void` | `int` (sector id, `0` = none) | Last map-pinned sector id. | Not verified in game |
| `MSCore_scan_ok` | base | `void` | `int` (`1` on, `0` off for this session) | Kill switch state. Read-only. See the notes below. | Not verified in game |
| `MSCore_scan` | 3 | `int kind, long long max_age_ms, const char* type, int sys, int loaded_only, MsScanRow* out, int max` | `int` (row total, or `-1` on exception) | Lists ships, asteroids or stations. See the notes below. | Not verified in game |
| `MSCore_chunk_hold` | 3 | `int owner, int sys, const long long* ch3, wchar_t* err, int errlen` | `int` (`0` fail, `1` set, `2` unchanged) | Loads the 3x3x3 chunk cube around `ch3` in system `sys` for `owner`. See the notes below. | Not verified in game |
| `MSCore_chunk_hold2` | 7 | `int owner, int sys, const long long* ch3, int radius, wchar_t* err, int errlen` | `int` (`0` fail, `1` set, `2` unchanged) | Same as `MSCore_chunk_hold` with `radius`: `1` = 3x3x3 cube, `0` = centre chunk only. | Not verified in game |
| `MSCore_chunk_release` | 3 | `int owner` | `int` (`1` done, `0` exception) | Drops the owner's cube. `1` also when it had none. | Not verified in game |
| `MSCore_chunk_ready` | 3 | `wchar_t* why, int len` | `int` (`1` ready, `0` not) | `1` when the chunk-hold natives were found by byte pattern. `why` gets the reason otherwise. Read-only. | Not verified in game |
| `MSCore_chunk_stats` | 28 | `int* chunks, int* owners` | `1` ok, `0` fail (both set to 0) | Distinct chunks held and owners with a chunk-hold cube. Read-only. | Not verified in game |
| `MSCore_send_typed` | 4 | `int receiver, void* cmd, int type_id, wchar_t* err, int errlen` | `int` (1 ok, 0 fail) | Sends `cmd` to `receiver` with AddInputCommand. Writes `type_id` at `cmd+0x28` only when that int is `0`. `type_id` `0` is refused. | Not verified in game |
| `MSCore_find_buildable` | 4 | `const char* dat_name` | `void*` (Buildable UObject, or `NULL`) | Buildable data asset by object name, for example `DAT_Refinery`. First match. | Not verified in game |
| `MSCore_build_place` | 4 | `int station, void* buildable, int x, int y, int height, int rot, const uint8_t* cfg, int cfglen, wchar_t* err, int errlen` | `int` (1 ok, 0 fail) | BuildInput, type id `0x2e`. See the notes in [API 4](#api-4-factory-commands). | Not verified in game |
| `MSCore_disassemble` | 4 | `int target_id, int mass, wchar_t* err, int errlen` | `int` (1 ok, 0 fail) | DisassembleInput, type id `0x2f`. See [API 4](#api-4-factory-commands). | Not verified in game |
| `MSCore_set_recipe` | 4 | `int machine, void* recipe, int amount, const uint8_t* cfg, int cfglen, wchar_t* err, int errlen` | `int` (1 ok, 0 fail) | SetRecipeInput, type id `20`. See [API 4](#api-4-factory-commands). | Not verified in game |
| `MSCore_port_toggle` | 4 | `int machine, int port, wchar_t* err, int errlen` | `int` (1 ok, 0 fail) | MachinePortInput, type id `17`. Toggles that port. See [API 4](#api-4-factory-commands). | Not verified in game |
| `MSCore_inv_move` | 4 | `int primary_inv_id, int secondary_inv_id, int slot, int action, wchar_t* err, int errlen` | `int` (1 ok, 0 fail) | InventoryInput at receiver `0`. Never moves anything, see the warning below. Kept for ABI compatibility. Type id `12`. | Not verified in game |
| `MSCore_inv_move_to` | 4 (0.7.5) | `int primary_inv_id, int secondary_inv_id, int slot, int action, int receiver, wchar_t* err, int errlen` | `int` (1 ok, 0 fail) | InventoryInput sent to the player object id. Use this for moves. Check with `MSCoreNative_export_ok`. | Not verified in game |
| `MSCore_inv_split` | 4 (0.7.6) | `int inv_id, int src_slot, int amount, int dst_slot, wchar_t* err, int errlen` | `int` (1 ok, 0 fail) | Local move of `amount` items to an EMPTY slot of the same inventory. Not a game command. See the notes below. Check with `MSCoreNative_export_ok`. | Not verified in game |

::: warning
**Warning:** Receiver `0` is silently dropped by the game, so `MSCore_inv_move` never moves anything.
Pass the player object's id as receiver with `MSCore_inv_move_to` (fixed in MSCore 0.7.5).
See [Inventories, refunds and builds](/mod-authors/game-internals/inventories-refunds-builds.md).
:::

### Notes on the base and level 3 exports

- `MSCore_scan`
  - `kind`: `0` ship, `1` asteroid, `2` station.
  - `max_age_ms` is the cache age in ms, capped at `5000` (`0` rescans now). Served rows are checked for identity (object id, actor, ore ids) but not refreshed.
  - `type`: `NULL` or `""` for no filter. Otherwise a case-insensitive match on the row type, object name or any ore name.
  - `sys > 0` keeps one solar system. `loaded_only` (asteroids) keeps only rock actors in the world.
  - Copies `min(total, max)` rows into `out`. `out = NULL` or `max = 0`: count only.
  - Returns `0` rows while the native scan is off (see `MSCore_scan_ok`).
- `MSCore_scan_ok` is `0` after a native scan walk faulted. `MSCore_scan` then returns `0` rows, and `MSCore.scan` uses its pure-Lua fallback. Read-only.
- `MSCore_chunk_hold`
  - Each owner holds one cube. A new call moves it.
  - Chunks the player's own zone uses are never set. Such a chunk is pending and is set by a later call once the player has left the zone.
  - `2` is returned only when nothing was added.
- `MSCore_chunk_hold2` fails with `radius must be 0 or 1` for other radius values.

### Notes on the level 4 exports

- `MSCore_inv_move_to` sends the move to the player object id, which the player handler applies. The game's InventoryInput fields are `PrimaryInventoryID`, `SecondaryInventoryID`, `SlotIndex` and `Action` (u8; `2` = quick move).
- `MSCore_inv_split` is a local move, so co-op clients do not see it and the desync is accepted.
  - Moves `amount` items from slot `src_slot` to the EMPTY slot `dst_slot` of Inventory `inv_id`. Slots are 0-based.
  - Same inventory only. `amount` must be at most the stack cap.
  - The Lua form is `MSCoreNative_inv_split`, see [API 4](#api-4-factory-commands).

## API 4: factory commands

Used by the blueprint and factory tools. Source: `cpp\MSCore\msc_factory.hpp`. Ported from the MiningBench factory probe (`bp_send`, `bp_place`), same route and fields.

Lua only (no C export):

- `read_station`, `read_docks`, `read_inventory`, `read_block_class` and `rename_dock` are Lua only. Their globals are `MSCoreNative_read_station`, `MSCoreNative_read_docks`, `MSCoreNative_read_inventory`, `MSCoreNative_read_block_class` and `MSCoreNative_rename_dock`.
- `rename_dock(receiverId, text) -> ok, err`. Source `cpp\MSCore\msc_rename.hpp`.
- Source for the station readers: `cpp\MSCore\msc_station.hpp`.
- `MSCoreNative_inv_split` (0.7.6) is the Lua form of `MSCore_inv_split`. It returns `true` or `false, err`.

Typed id table (the value written at `cmd+0x28`, the int that the flush checks):

| Input class | Type id | Receiver | Fields (offset in the object) | Export |
|---|---|---|---|---|
| `BuildInput` | `0x2e` (46) | `0` | Buildable@0x40, Location, Quat, Chunk, SolarSystemID, AttachTargetID@0x74, GridTransform@0x78, Config, MachineConfigData@0x90 | `MSCore_build_place` |
| `DisassembleInput` | `0x2f` (47) | `0` | TargetId@0x40, bMassDisassemble@0x44 | `MSCore_disassemble` |
| `InventoryInput` | `12` | player object id (`0` is dropped) | PrimaryInventoryID@0x40, SecondaryInventoryID@0x44, SlotIndex@0x48, Action(u8)@0x4c | `MSCore_inv_move` |
| `SetRecipeInput` | `20` | machine id | Recipe@0x40, Amount@0x48, Config@0x4c | `MSCore_set_recipe` |
| `MachinePortInput` | `17` | machine id | PortIndex@0x40 | `MSCore_port_toggle` |
| `SetConfigInput` | `21` | machine id | Config@0x40, Config2@0x44, PlayerObjectID@0x48 | no export yet (use `MSCore_send_typed` with a built object) |

Factory export details:

- `MSCore_build_place` sends a BuildInput at receiver `0`.
  - `buildable` = `MSCore_find_buildable` result. `AttachTargetID` = `station`.
  - GridTransform = `x`, `y`, `height`, `rot`, with an identity quat.
  - `MachineConfigData` = `cfg` (`NULL` or `0` = none).
- `MSCore_disassemble` sends a DisassembleInput at receiver `0`. `TargetId` = `target_id`, `bMassDisassemble` = `mass != 0`.
- `MSCore_set_recipe` sends a SetRecipeInput at receiver = `machine` id (must be > 0): `Recipe`, `Amount`, `Config`.
  - `cfg` must be 0 bytes or 4 bytes (int32 `Config`, little endian).
- `MSCore_port_toggle` sends a MachinePortInput at receiver = `machine` id (must be > 0): `PortIndex` = `port`. It toggles that port.
- `MSCore_inv_move` sends an InventoryInput at receiver `0`, which the game drops (see the warning above).

Notes:

- `MSCore_send_typed` is the generic route. Build the object yourself (NewObject or StaticConstructObject of the input class), set its fields, then send it with the type id.
- The factory exports build their object with StaticConstructObject, so the type id is written by hand. That is why `MSCore_send_typed` writes it when `cmd+0x28` is `0`.
- A receiver of `0` is the world. Never put a station id there for a build.
- Each factory export returns `0` with `err` set when a field is missing, the class is missing, or a native call faults (`native fault`). A missing field is named in `err` (`BuildInput field missing: <path>`).
- `cfglen` above 64 KiB (65536 bytes) is refused with an error (`cfg larger than 64 KiB`).
- Native exports must be called from the game thread (ProcessEvent/FindAllOf are not thread-safe).
- `MSCore_find_buildable` returns a pointer into the live game objects. Do not cache it across level or save loads in native code. Look it up again each time. The Lua wrapper `MSCore.factory_native.find_buildable` caches per name and re-checks `IsValid`.
- A native fault inside `MSCore_find_buildable` returns `NULL` and logs a line.
- Not verified in game: all the factory exports above.

## API 5: station block commands

Lua only. Source: `cpp\MSCore\msc_factory.hpp` (`add_block`, `remove_block`, `pending`) and `cpp\MSCore\msc_station.hpp` (`read_block_class`). Lua globals: `MSCoreNative_add_block`, `MSCoreNative_remove_block`, `MSCoreNative_pending`, `MSCoreNative_read_block_class`.

| Input class | Type id | Receiver | Fields (by name) | Lua |
|---|---|---|---|---|
| `AddBlockInput` | `30` | station id | Class (BuildingBlockObject class), GridTransform (GridLocation X and Y, Height, GridRotation) | `MSCoreNative_add_block` |
| `RemoveBlockInput` | `31` | station id | Class, GridTransform (same as above) | `MSCoreNative_remove_block` |
| `PendingBlueprintInput` | `33` | station id | bApply, bReset, PrimaryInventoryID, PlayerInventoryID, EditingFromBlockID | `MSCoreNative_pending` |

Notes:

- These three have no AttachTargetID field (BPProbe 2026-11-06). Use the station id as receiver, not `0`.
- `classPath` is the full class path. The class must be a BuildingBlockObject class found by type (UClass). `Default__` objects are refused.
- `remove_block` drops the first pending entry that matches Class and GridTransform. The block ID is not compared.
- `pending` takes exactly one of apply or reset. `apply` needs both inventory ids > 0. Never send `0` to Pending.
- `read_block_class` reads the class defaults by reflection (no offsets). It returns the bounds, the `ItemCost` list and the `bStationBlock` / `bShipBlock` flags.
- Bounds are raw values, `65536` = 1.0.
- Probe 2026-11-08: BlockBounds (raw / 65536) are 4x the grid unit horizontally and 2x vertically. Station_01 spans 16, and its blocks sit 4 apart.
- The game keeps each box slightly under its size, so inclusive overlap checks do not touch.

::: warning
**Warning:** Not for mods. `start_mod` and `uninstall_mod` are the UE4SS entry points of the DLL. Do not call them.
:::

## API 8: class names and rocks (0.8.10)

| Export | Since | Signature | Returns | Notes |
|---|---|---|---|---|
| `MSCore_class` | 8 | `const char* logical, wchar_t* out, int n` | `int` (`1` found, `0` unknown or too small) | Game class name for a logical name (asteroid, asteroid_actor, floating_ore, station, player_station, container, container_actor, item_crate, ship). |
| `MSCore_scan_rocks` | 8 | `int sys, int loaded_only, out, int max` | `int` (`-2` scan off, `-1` exception, else total rows) | Asteroid rows of one solar system, as `MsScanRow`. |

- The `MSCore_class` names live in `msc_contract.hpp`.
- `MSCore_scan_rocks` kill switch: `module_disable("scan")`.

## API 9: ship shields (0.8.12)

| Export | Since | Signature | Returns |
|---|---|---|---|
| `MSCore_ship_shields` | 9 | `void* ship, int* cur, int* max` | `int` bitmask: `1` cur readable, `2` max readable, `0` none (or ship not alive), `-2` ships module off, `-1` exception |

- Shield in whole units (raw PNum Value / 65536, floored). `cur` and `max` get `-1` when unreadable.
- Reads the `Shields` and `MaxShields` PNum first. Uses `GetShields` and `GetMaxShields` (double) when the PNum is missing.
- Negative or NaN = unreadable.
- Kill switch: `module_disable("ships")`. Source `cpp\MSCore\msc_ships.hpp`.

## API 10: flight (0.8.13)

| Export | Since | Signature | Returns |
|---|---|---|---|
| `MSCore_ship_flight` | 10 | `int sid, int mask, MsFlight* out` | `int`: `1` read, `0` ship gone, `-1` exception or a group faulted (module off), `-2` flight module off, `-3` bad size or null out |
| `MSCore_ship_set_throttle` | 10 | `int sid, int step, wchar_t* err, int errlen` | `int` (`1` ok, `0` fail) |
| `MSCore_ship_zero` | 10 | `int sid, wchar_t* err, int errlen` | `int` (`1` ok, `0` fail) |
| `MSCore_ship_console` | 10 | `int sid` | `int`: `>0` PilotConsoleObject id, `0` none, `-2` flight off, `-1` exception |
| `MSCore_actor_loc` | 10 | `void* actor, double* out3` | `int`: `1` ok, `0` fail, `-2` flight off, `-1` exception |

- `MSCore_ship_flight`
  - `out->size` must be `sizeof(MsFlight)` (264).
  - `mask`: `1` POSE, `2` STATE, `4` LIMITS, `8` POWER (OR them).
  - Each value is written only when its read worked. `flags` says which (see the MsFlight table).
  - Kill switch: `module_disable("flight")`. Source `cpp\MSCore\msc_flight.hpp`.
- `MSCore_ship_set_throttle` writes the `Throttle` IntProperty of ship `sid`.
- `MSCore_ship_zero` sets `Throttle = 0` and `RotationImpulseInput` X, Y, Z = 0.
- `MSCore_ship_console` matches the console by `ShipID`, then `ParentID`.
- `MSCore_actor_loc` returns `K2_GetActorLocation` of the actor, in uu.

### MsFlight (264 bytes)

| Off | Field | Type | Group | Meaning |
|---|---|---|---|---|
| 0 | size | int32 | - | set by the caller to `sizeof(MsFlight)` |
| 4 | flags | int32 | - | `FF_*` bits (below) |
| 8 | sid | int32 | - | ship id |
| 12 | sys | int32 | POSE | solar system id (0 when unreadable) |
| 16 | throttle | int32 | STATE | `Throttle` |
| 20 | steps | int32 | STATE | `GetThrottleSteps` |
| 24 | lp_thr | int32 | POWER | `FlightModel.LowPowerThrottle` |
| 28 | pad | int32 | - | |
| 32 | ch[3] | int64 | POSE | chunk location |
| 56 | max_mod_raw | int64 | LIMITS | `GetModifiedMaxSpeed`, raw |
| 64 | max_base_raw | int64 | LIMITS | `GetMaxSpeed`, raw |
| 72 | coll_radius_raw | int64 | STATE | `CollisionRadius`, raw |
| 80 | act_loc[3] | double | POSE | actor location, uu |
| 104 | fw[3] | double | POSE | actor forward axis |
| 128 | R[3] | double | POSE | actor right axis |
| 152 | U[3] | double | POSE | actor up axis |
| 176 | loc_raw[3] | double | POSE | ship object `Location`, raw (chunk-relative) |
| 200 | quat[4] | double | POSE | ship `Quat` W, X, Y, Z, divided by 65536 |
| 232 | grid_prod | double | POWER | `PowerGrid.TotalProduction` |
| 240 | grid_cons | double | POWER | `PowerGrid.TotalConsumption` |
| 248 | grid_eff | double | POWER | `PowerGrid.ConsumerEfficiency` |
| 256 | lp_frac | double | POWER | `FlightModel.MaxLowPowerSpeed` (fraction) |

Flag bits (`FF_*`):

- 1 ALIVE, 2 HAS_ACTOR (Actor non-null), 4 ACTOR_FRAME, 8 OBJ_POSE (ch, loc_raw, quat)
- 16 AUTOPILOT (`bAutopilot` true), 32 DOCK_AP (`bDockingAutopilot` true), 64 TRAVELLING (`bTravelling` true)
- 128 GRID, 256 LP_KNOWN, 512 LP_ON, 1024 LP_LIMITS, 2048 THROTTLE, 4096 STEPS, 8192 COLL (`CollisionRadius` > 0)
- The three bool bits are set only when true, so a false bool and an unreadable bool look the same.

## API 10 to 24: world pause, combat, strafe, threat

Not verified in game unless marked.

| Export | Since | Arguments | Returns | Notes |
|---|---|---|---|---|
| `MSCore_world_paused` | 10 | `void` | `1` paused, `0` running, `-1` unknown or exception, `-2` world module off | Only `1` means paused. Kill switch `module_disable("world")`. |
| `MSCore_spawn_practice_enemy` | 20 | `int sid, wchar_t* err, int errlen` | `1` ok, `0` fail | Combat. Uses the game's own creative enemy command near ship `sid`. Off with `Mods\MSCore\combat_off.txt`. |
| `MSCore_ship_threat` | 21 | `int sid, double range_m, int* hostile_n, int* far_n, int* in_combat, double* nearest_d_m` | `1` ok, `0` fail or off | `IsShipInCombat` and `TargettedBy` of ship `sid`. Kill switch `module_disable("threat")`. |
| `MSCore_ship_strafe` | 22 | `int sid, int axis, double value, wchar_t* err, int errlen` | `1` ok, `0` fail | Off with `Mods\MSCore\strafe_off.txt`. |
| `MSCore_ship_strafe_zero` | 22 | `int sid` | `1` ok, `0` fail | Both axes to 0. |
| `MSCore_strafe_tick` | 22 | `void` | zeroed ship count, `-1` fault | Watchdog: zeroes strafes older than 10 s and forgets gone ships. |
| `MSCore_enemy_velocity` | 23 | `int enemy_id, double* v_mps, double* v_per_frame, wchar_t* err, int errlen` | `1` ok, `0` fail | Needs combat on. |
| `MSCore_enemy_aim` | 23 | `int enemy_id, double* out, wchar_t* err, int errlen` | `1` ok, `0` fail | `out[4]` must hold 4 doubles. Missing property = -1. |
| `MSCore_enemy_motion` | 24 | `int sid, int enemy_id, double* out, wchar_t* err, int errlen` | `1` ok, `0` fail | `out[14]` must hold 14 doubles (see the source comment for each slot). Missing property = -1. |

- `MSCore_ship_threat`
  - `hostile_n` counts ships within `range_m`. `far_n` counts ships beyond it or unresolved.
  - `nearest_d_m` is -1 when none. Any out pointer may be `NULL`.
  - The source comment names the off file with a garbled name. Check the code before you rely on it.
- `MSCore_ship_strafe`
  - `axis` 0 = right (+) / left (-), 1 = up (+) / down (-).
  - `value` is -1..1. `|value| > 0.3` pushes, and the magnitude is ignored (unverified).
  - Right = `StrafeImpulse` Y, up = X (live-verified per source).
  - Call `MSCore_strafe_tick` about once a second. A strafe not refreshed for 10 s is zeroed.
- `MSCore_enemy_velocity`
  - `v_mps[3]` is in metres per second, converted with the measured sim rate (fallback 22.4 ticks/s).
  - `v_per_frame` may be `NULL`.
- `MSCore_enemy_aim` `out` slots: `AlignmentToTarget`, `RequiredAlignmentToFire` (0..1), `AttackDistance` m, `ReleaseTargetDistance` m.
- `MSCore_enemy_motion`
  - The target position is relative to ship `sid`, and is 1e30 when unreadable.
  - The rotation speed unit is unverified.

## API 11: repair

| Export | Since | Signature | Returns |
|---|---|---|---|
| `MSCore_ship_repair` | 11 | `int sid, int count, int creative, wchar_t* err, int errlen` | `int` (`1` ok, `0` fail) |
| `MSCore_ship_repair_need` | 11 | `int sid` | `int` (`>0` items needed, `0` full hull, `-1` unreadable or exception, `-2` repair module off) |

- `MSCore_ship_repair` sends the game's `RepairFrameInputCommand` (`CreateInputRepair(count, bCreative)`, receiver = ship id) through `AddInputCommand`.
- `creative` non-zero = free (no repair items used). One item heals 10 Health.
- `MSCore_ship_repair_need` is `ceil((GetTotalHull - GetCurrentHull) / 10)`.
- Kill switch: `module_disable("repair")`. Source `cpp\MSCore\msc_repair.hpp`.

## API 12: station names

| Export | Since | Signature | Returns |
|---|---|---|---|
| `MSCore_stations` | 12 | `MsStationName* out, int max` | `int` (`n` stations found, `-2` stations module off, `-1` fault or exception) |

- Writes at most `max` rows into `out`. Skipped when `out` is null or `max <= 0`.
- `n` is still the total, so call once with `NULL, 0` to size the buffer.
- Each call does a full scan. The count call and the fill call are two scans.
- Reads only (no ProcessEvent).
- `name` is the DisplayName. Tab, CR and LF are turned into spaces. Max 95 chars + NUL, empty when unset.
- Kill switch: `module_disable("stations")`. Source `cpp\MSCore\msc_stnames.hpp`.

### MsStationName (200 bytes)

`int32 id, int32 pad, wchar_t name[96]`

`pad` flags (Fleet reads them as `player`):

- bit0 = station class is `BP_StationObject_C` (player station).
- bit1 = flag valid (set by this build; old builds leave `pad` 0 = unknown).

## API 13: fleets

| Export | Since | Signature | Returns |
|---|---|---|---|
| `MSCore_fleet_tags` | 13 | `MsFleetTag* out, int max, int max_age_ms` | `int` (`n` tags, `-2` fleets module off, `-1` fault) |
| `MSCore_fleet_ships` | 13 | `MsFleetShip* out, int max, int max_age_ms` | `int` (`n` ships, `-2` fleets module off, `-1` fault) |

- `max_age_ms = 0` rescans now (no cache). Otherwise a snapshot younger than `min(max_age_ms, 10000)` is reused.
- The export has no default, so the caller passes it. Lua `fleets_read()` with no argument passes `0`. `mscore_fleets.lua` passes `3000`.
- Kill switch `module_disable("fleets")`. Source `cpp\MSCore\msc_fleets.hpp`.

### MsFleetTag (200 bytes)

`MsFleetTag { int32 id; int32 parent; wchar_t name[96]; }`

### MsFleetShip (48 bytes)

`MsFleetShip { int32 ship; int32 count; int32 total; int32 pad; int32 tags[8]; }`

- `count` = ids stored (at most 8).
- `total` = real number of fleet ids, so a ship in 9+ fleets shows 8 ids.

## API 14: ship hull (0.8.15)

Call from the game thread (`MSCore_ship_hull` walks game objects).

| Export | Since | Signature | Returns |
|---|---|---|---|
| `MSCore_ship_hull` | 14 | `void* ship, int* cur, int* max` | `int` bitmask: `1` cur readable, `2` max readable, `0` none (or ship not alive), `-2` ships module off, `-1` exception |

- Hull in whole units from `GetCurrentHull` / `GetTotalHull` (int).
- `cur` and `max` get `-1` when unreadable.
- Kill switch: `module_disable("ships")`. Source `cpp\MSCore\msc_ships.hpp`.

## API 15: mining caps and presence debounce (0.8.15)

Call from the game thread for `MSCore_ship_mining_caps` (it reads game objects). `MSCore_presence_step` is pure and has no game access.

| Export | Since | Signature | Returns |
|---|---|---|---|
| `MSCore_ship_mining_caps` | 15 | `void* ship` | `int` bitmask: `1` MiningLaser present, `2` ItemScooper present, `0` readable with no mining weapon, `-1` unknown, `-2` ships module off |
| `MSCore_presence_step` | 15 | `int bad_n, int listed, int read, int* bad_out` | `int` listed flag `1` / `0` |

- `MSCore_ship_mining_caps`
  - Reads `DMSPlayerShipObject.Weapons` and matches each weapon's class name (`MiningLaser`, `ItemScooper`).
  - `-1` = unknown: ship null or dead, array unreadable, count outside 0..100000, or a native fault (logged once).
  - An empty readable array is `0`, not `-1`.
  - `-1` is also returned on exception.
  - Kill switch: `module_disable("ships")`. Source `cpp\MSCore\msc_weapons.hpp`.
- `MSCore_presence_step` is a debounce for "still in the list".
  - `read`: `1` present, `0` absent, any other value (`-1` unknown) = unknown.
  - `read 1`: bad = 0, listed.
  - Unknown: bad unchanged, keeps `listed`.
  - `read 0`: bad = min(bad_n + 1, 3). A never-listed ship is rejected at once. A listed one is dropped on the 3rd consecutive absent read.
  - `bad_out` may be `NULL`.
  - Source `cpp\MSCore\msc_presence.hpp`.

## API 16: rock registry (0.8.15)

One shared table of every resource asteroid. It is seeded from the save objects (class `SmallResourceAsteroidObject`), nearest to the ships first, cached on disk, and kept current by a delete listener. Mods read it through these exports instead of walking the game.

- Source `cpp\MSCore\msc_rockreg.hpp` (game side) and `cpp\MSCore\msc_rockreg_logic.hpp` (pure logic, unit test `tests\test_rockreg.cpp`).

Rules for every export:

- **Game thread only.**
- **Units: metres.** Frame = `chunk * 2048 + loc_raw / 65536`, which equals the actor location in uu divided by 100. `MsRegShip.p` and `.q` and every `double[3]` argument use that frame. Radii are metres too.
- **Snapshot per call.** Each call reads the table as it is at that moment. The table changes only inside `MSCore_rockreg_feed` (the tick). Results do not change between two calls without a feed in between. Keep the `out` rows, not pointers.
- **Kills.** A rock dies only when its save object is confirmed gone:
  - the delete listener saw it freed, or
  - an alive check failed while the world read has been OK for 4 ticks in a row.
  - A seed pass that saw under half of the known rocks is retried. If it stays incomplete after 3 tries, it is accepted but kills nothing and does not write the cache.
- **World change.** When a different world is loaded (menu to game, save load), the table is emptied and re-seeded.
  - `MsRegState.alive` drops to 0 and `world_wait` is set for a few seconds.
  - A seed pass that sees fewer than half of the known rocks is treated as incomplete: nothing is killed and it is retried.
- **Bad numbers.**
  - Positions and boxes must be finite, with every component within 1e12 m. Otherwise the call returns 0. A feed ship with a bad `p` is dropped. A bad `q` clears `has_seg`.
  - Lengths (`max_m`, `margin_m`, `unknown_rad_m`, report radius) are clamped to 0..1e12. A huge number means "no limit". NaN returns 0.
  - A box with `lo > hi` on an axis returns 0.
- **`-2`** = the `rockreg` module is off (caps row `rockreg`: off after a native fault, a selftest layout mismatch, or when `rocks` is off). It is also returned when MSCore has not registered its caps yet at startup. Keep calling, and do not treat the first `-2` as permanent.
- **`-1`** = exception inside MSCore. The module is then also off.
- Every body runs under SEH. A fault turns the module off for the session.
- Rock ids are the save object ids (`ObjectId` of the rock actor).
- Cache file `<MSCore mod folder>\rockreg\RockRegCache.bin`. The per-mod `MiningRegistryCache.bin` files of older mining / Fleet builds are orphaned and safe to delete.

**Feed protocol.** MSCore has no frame hook for the registry. Every mod that uses it calls `MSCore_rockreg_feed` from its own frame loop about every 0.25 s. Each call passes:

- its `owner` id (**1 = standalone mining mod, 2 = Fleet**),
- its ships (position in metres, system id, optional approach segment to a rock centre `q`),
- the rock ids its ships target.

How MSCore merges feeds:

- MSCore keeps the last feed per owner. It merges the feeds younger than 2000 ms (ships by `sid`, targets as a set).
- It runs one registry tick when at least 200 ms passed since the last one, so two mods fed together still tick once.
- A mod that stops feeding drops out of the merge after 2 s.
- The first feed after the game start waits about 5 s for the world, then seeds. Seeding takes about 3.5 min for 100k rocks without a cache, and seconds with one.
- Until `MSCore_rockreg_area_ready` says `1` for an area, only rocks already seeded are known there.

| Export | Since | Signature | Returns | Notes |
|---|---|---|---|---|
| `MSCore_rockreg_feed` | 16 | `int owner, const MsRegShip* ships, int n, const int* targets, int nt` | `1` | Stores the feed and runs the tick when due. `ships` and `targets` may be `NULL` with `n` / `nt` 0. |
| `MSCore_rockreg_state` | 16 | `MsRegState* out` | `1` | Fills the state struct. |
| `MSCore_rockreg_get` | 16 | `int id, MsRegRock* out` | `1` found, `0` unknown | Dead rocks are found too: check `flags` bit 0. |
| `MSCore_rockreg_box` | 16 | `int sys, const double lo[3], const double hi[3], MsRegRock* out, int max` | total alive rocks in the box | `out` gets `min(total, max)` rocks. `out = NULL` or `max = 0` counts only and writes nothing (size probing is supported). |
| `MSCore_rockreg_seg` | 16 | `int sys, const double a[3], const double b[3], double margin_m, MsRegRock* out, int max` | total alive rocks whose centre is within `margin_m` of the segment a to b | Same `out` rule as `box`. The path check uses it. |
| `MSCore_rockreg_nearest_n` | 16 | `int sys, void* item, const double p[3], const int* skip_ids, int nskip, double max_m, int n, MsRegRock* out, double* dist_out` | count (nearest first) | See the notes below. |
| `MSCore_rockreg_nearest_surface` | 16 | `int sys, const double p[3], int skip_id, double unknown_rad_m, MsRegRock* out, double* surf_m` | `1` found, `0` none | Smallest `centre distance - radius`. A radius not read yet counts as `unknown_rad_m`. `skip_id > 0` is left out. `surf_m` may be `NULL`. |
| `MSCore_rockreg_area_ready` | 16 | `int sys, const double p[3]` | `1` seeded, `0` not yet | `1` when the chunk of `p` and its neighbours lie inside a seeded zone (every save there is read). |
| `MSCore_rockreg_report` | 16 | `int kind, int sys, const double p[3], double arg, wchar_t* out, int len` | `1` | Writes a report file to `<MSCore mod folder>\rockreg` and a one-line text to `out` (may start with `error`). |

- `MSCore_rockreg_nearest_n`
  - `item` = Item `UObject*`. Only rocks holding that ore count (matched by display name). An item no rock holds returns 0 rocks. `item = NULL` means any ore.
  - `max_m` must be > 0. `skip_ids` may be `NULL`.
  - `dist_out` (may be `NULL`) gets the centre distances in metres.
  - `n` is capped at 64. Only the first 256 `skip_ids` are used.
- `MSCore_rockreg_report` `kind`:
  - `0` dump around `p` (`RockRegDump.txt`).
  - `1` query (`arg` = radius m, `RockRegQuery.txt`).
  - `2` check (`arg` = n rocks, `RockRegCheck.txt`: registry vs loaded actor positions).
- Radius reads happen lazily for rocks near a ship or a targeted rock, so `flags` bit 1 may be 0. `rad_m` is then 0.

### MsRegRock (48 bytes)

| Offset | Field | Type | Notes |
|---|---|---|---|
| 0 | `id` | `int32_t` | Save object id. |
| 4 | `sys` | `int32_t` | Solar system id. |
| 8 | `flags` | `int32_t` | bit 0 alive, bit 1 radius known. |
| 12 | `pad` | `int32_t` | |
| 16 | `c` | `double[3]` | Centre, metres. |
| 40 | `rad_m` | `double` | Radius, metres (valid when bit 1). |

### MsRegShip (64 bytes)

| Offset | Field | Type | Notes |
|---|---|---|---|
| 0 | `sid` | `int32_t` | Ship save id. |
| 4 | `sys` | `int32_t` | Solar system id (0 = unknown, the ship is ignored for seeding). |
| 8 | `has_seg` | `int32_t` | Non-zero: `q` is valid (approach to a rock centre). |
| 12 | `pad` | `int32_t` | |
| 16 | `p` | `double[3]` | Ship centre, metres. |
| 40 | `q` | `double[3]` | Approach target, metres. |

### MsRegState (40 bytes)

| Offset | Field | Type | Notes |
|---|---|---|---|
| 0 | `world_ok` | `int32_t` | A game world is loaded. |
| 4 | `world_wait` | `int32_t` | World changed; the next seed waits a few seconds. |
| 8 | `seeding` | `int32_t` | A seed pass runs. |
| 12 | `near_done` | `int32_t` | Phase A of the pass (rocks near the ships) is read. |
| 16 | `rocks` | `int64_t` | Rows in the table (dead included). |
| 24 | `alive` | `int64_t` | Alive rocks. |
| 32 | `version` | `uint64_t` | Bumped on every add, kill and revive. |

## API 17: ship caps

| Export | Since | Args | Returns |
|---|---|---|---|
| `MSCore_ship_caps` | 17 | `void* ship` | `int` bitmask, see below |

- Bits: `1` MiningLaser, `2` ItemScooper, `4` attack weapon (Cannon, Lance, Missile), `8` auto defence (Turret names, never armed), `16` tractor.
- `32` is reserved (cargo, always 0 for now).
- `0` = readable with no weapon. `-1` = unknown. `-2` = ships module off.
- Source `cpp\MSCore\msc_wclass.hpp`. Selfcheck `ships.ship_caps`.

`MSCore_ship_mining_caps` keeps its API 15 contract (0..3).

## API 18: combat (on by default)

The combat module is ON by default. It is OFF only while the file `Mods\MSCore\combat_off.txt` exists (read at start). While off, every export returns `-2` (`MSCore_ship_fire` returns `0`, err `combat off`).

- Game names (`EnemyShipObject`, `Health`, `ShipFiringInput`) are UNVERIFIED (static RE only). The selfcheck `world.combat` probes them.
- Source `cpp\MSCore\msc_combat.hpp`, pure logic `msc_combat_logic.hpp`.
- Kill switch: `module_disable("combat")`.
- Optional marker `combat_fire_console.txt` sends the fire command to the pilot console instead of the ship.

| Export | Since | Args | Returns | Notes |
|---|---|---|---|---|
| `MSCore_enemies_near` | 18 | `int sid, double radius_m, MsEnemy* out, int max` | total enemies within `radius_m` (same system), `-2` combat off, `-1` fault (module off) | `out` gets `min(total, max)` rows, nearest first. `out = NULL` or `max = 0` only counts. Snapshot refreshed at most every 500 ms. |
| `MSCore_ship_fire` | 18 | `int sid, int on, wchar_t* err, int errlen` | `1` ok, `0` fail | Primary weapons on / off with `ShipFiringInput`. Sent on change only. Fails closed when the command class or its factory is missing. |
| `MSCore_ship_weapon_range` | 18 | `int sid` | `-1` | STUB: the range formula needs a live probe. `-2` combat off. |

- `MsEnemy` is 48 bytes: `int32 id, sys, hull, pad; double d_m; double rel_m[3]` (enemy minus ship, metres).

## API 19: dock kind

| Export | Since | Args | Returns | Notes |
|---|---|---|---|---|
| `MSCore_dock_kind` | 19 | `void* dock` | `int`: `1` industrial, `0` normal, `-1` unknown, `-2` stations module off | Rule in `cpp\MSCore\msc_dockkind.hpp`. Selfcheck `stations.dock_kind`. |

## API 25: ballistics (on unless Mods\MSCore\ballistics_off.txt exists)

| Export | Since | Args | Returns | Notes |
|---|---|---|---|---|
| `MSCore_ship_guns` | 25 | `int sid, double* out, wchar_t* err, int errlen` | `1` ok, `0` fail (err says why) | `out[8]` (caller MUST pass 8). See the slots below. |
| `MSCore_sim_rate` | 25 | `double* tps, int* samples, double* age_s, wchar_t* err, int errlen` | `1` ok, `0` not measured yet (needs firing) or off | Sim ticks per wall second: median of the cannon `LastShotTime` stamp rate. |

`MSCore_ship_guns` `out` slots:

- `0` bullet speed (m/frame)
- `1` BulletLifetime (frames)
- `2` range (m, speed x lifetime, tick independent)
- `3` TimeBetweenShots (frames, `0` unknown)
- `4` guns in the aim group
- `5` distinct speeds
- `6` min speed
- `7` max speed

Notes:

- Aim group = primary, non-turret weapons with readable BulletSpeed and BulletLifetime. The most guns wins. A tie goes to the slower speed.
- `MSCore_ship_guns` samples the sim rate as a side effect. Call it every fight tick.
- Implausible values fail closed.
- `MSCore_sim_rate` `samples` = rates in the median. `age_s` = seconds since the last update.

**Changed:** `MSCore_enemy_velocity` and `MSCore_enemy_motion` convert per-frame values with the measured sim rate instead of 60. The old 60 made speeds about 2.7x too high.

- Fallback is 22.4 until the rate is measured.
- Selfcheck `ships.ballistics`.
- PROBE lines: `bullet_gun`, `bullet_speed mixed=1` (two speeds in one group), `sim_rate`.

## API 26: enemy stations (on unless Mods\MSCore\estations_off.txt exists)

| Export | Since | Args | Returns | Notes |
|---|---|---|---|---|
| `MSCore_enemy_stations` | 26 | `int sid, double radius_m, MsEnemyStation* out, int max` | total count, `-1` fault (module turns off), `-2` module off | Enemy stations in the system of ship `sid` within `radius_m`, nearest first, up to `max` rows. Unverified in game. |

- `MsEnemyStation` (64 B): `int32 id, sys, hull, max_hull, flags, build_pct; double d_m, rel_m[3], radius_m`.
- `rel_m` = station minus ship, world axes.
- flags: bit0 alive (hull > 0), bit1 hull unreadable (hull = -1, not targetable), bit2 radius known (else `radius_m = -1`).
- `build_pct` -1 = unknown.

## API 27: floaters (on unless Mods\MSCore\floaters_off.txt exists)

| Export | Since | Args | Returns | Notes |
|---|---|---|---|---|
| `MSCore_floaters` | 27 | `MsFloaterSec* out, int max` | row count, `-1` fault (module turns off), `-2` module off | Floating ore per sector. Unverified in game (see below). |

- One row per sector with at least one floater. Order: count desc, then id asc, up to `max` rows.
- `MsFloaterSec` (40 B): `int32 id, sys, count, pad; int64 ch[3]` (sector chunk).
- Cached 10 s.
- Unverified in game: `FloatingOreObject` and its chunk property. See the `PROBE floaters` line (`classes=`, `crates=`).

## API 29: station zones (on unless Mods\MSCore\stshield_off.txt exists)

| Export | Since | Arguments | Returns | Verified |
|---|---|---|---|---|
| `MSCore_station_zones` | 29 | `MsStationZone* out, int max` | total count, `-1` fault (module turns off), `-2` module off | Not verified in game |

- Player stations only (class BP_StationObject_C). Abandoned stations and NPC outposts are excluded.
- Covers all systems, ordered by id, up to `max` rows.
- `MsStationZone` (48 B): `int32 id, sys; double pos[3], extent_m, range_m`.
- `pos` = station centre in absolute metres. This is the same frame as the rock registry: chunk * chunk size + Location / 65536.
- `extent_m` and `range_m` are `-1` when unknown. `range_m` is `-1` (the shield bubble radius is fixed by the calling mod).
- A station without a readable Location gets no row.

## API 30: dock listed

| Export | Since | Args | Returns | Notes |
|---|---|---|---|---|
| `MSCore_dock_listed` | 30 | `void* dock` | `int`: `1` parent station's Docks lists it, `0` parent loaded and does not (removed dock, still in memory), `-1` unknown, `-2` stations module off | Selfcheck `stations.dock_listed`. |

## API 31: ghost dock heal (on unless Mods\MSCore\ship_ghost_dock_off.txt exists)

| Export | Since | Args | Returns | Notes |
|---|---|---|---|---|
| `MSCore_heal_ship_dock` | 31 | `int sid, wchar_t* msg, int n` | `int`, see below | Game thread. Selfcheck `ships.ghostdock`. `msg` gets one line. |

Heals a ship that has `DockID > 0`, no live Dock object with that id, no live Dock prop, and is not undocking. It detaches the actor from its attach parent (KeepWorld) and sets DockID 0.

It also heals the undocked ghost (DockID <= 0, dead Dock, not undocking, actor attached). It detaches, then moves the actor to the sim position when it is more than 50 m away (`modules.ghost_resync`).

Returns:

- `1` healed, `0` clean, `-1` ship gone or fault, `-2` module off
- `-3` docks not loaded, `-4` detach function missing, `-5` detach did not clear parent
- `-6` ship actor not loaded, `-7` needed prop unreadable, `-8` detach rule param missing, `-9` resync move failed

## API 32: jump cancel (on unless config.json modules.jump_cancel is false)

| Export | Since | Args | Returns | Notes |
|---|---|---|---|---|
| `MSCore_jump_cancel` | 32 | `int sid, wchar_t* err, int errlen` | `int`: `1` sent, `0` failed (`err` says why), `-2` module off (kill switch, selftest failed or fault) | Game thread. Selfcheck `ships.jumpcancel`. |

- Clears the armed jump target of ship `sid`. The command is ShipTeleportInput type 51, bClearTarget, CancelJumpTarget.
- Location, chunk and system are the ship's current values.
- Quat is the ship's current quat (read before the send), not identity.

## API 33: inventory ids and slots (invxfer module, read-only, on unless its kill switch is set)

| Export | Since | Args | Returns | Notes |
|---|---|---|---|---|
| `MSCore_ship_inv_ids` | 33 | `int sid, int* out` (`out[4]`) | `int`: `1` read, `0` ship not found, `-1` fault or null `out`, `-2` module off | Read-only, sends nothing. Selfcheck `ships.invxfer`. Not verified in game. |
| `MSCore_inv_slots` | 33 | `int inv_id, wchar_t* buf, int buflen` | `int`: row count (>= 0), `-1` no such inventory or fault, `-2` module off, `-3` buffer too small or null | Read-only. Not verified in game. |

- `MSCore_ship_inv_ids` `out` = cargo inventory id (`ship.InventoryID`), WarpDrive inventory id (`ship.WarpDrive.InventoryID`), Blueprint Unit inventory id (lowest-id `BP_BPUnitStoreObj_01`, `0` when none), player inventory id (`DMSPlayerObject.Inventory`). `0` = unknown.
- `MSCore_inv_slots` `buf` gets lines `slot\titem\tqty\n` (slot 0-based), wide chars, NUL-terminated. It lists the non-empty slots of one live Inventory.
- Moves use `MSCore_inv_move_to` (API 4 section, receiver = player object id). API 33 adds no write export.
- The game's TRANSFER action (`2`) moves a whole slot and has no amount field. An exact amount needs the TAKE / PLACE_SINGLE sequence (untested).

## API 34: exact rock count (rockreg module, same kill switch as API 16)

| Export | Since | Args | Returns | Notes |
|---|---|---|---|---|
| `MSCore_rockreg_count` | 34 | `int sys, void* item, const double p[3], double max_m` | `int`: exact count of alive rocks, `-1` bad args (`p` NULL or not finite, `max_m` not > 0) or exception, `-2` module off or faulted | Counts every alive registry rock of `sys` whose centre is within `max_m` metres of `p` (absolute frame, as `MSCore_rockreg_nearest_n`). No 64 cap, no result rows. Not yet run in game. |

- `item` = Item `UObject*`: only rocks holding that ore count (matched by display name). An item no rock holds returns `0`. `item = NULL` counts any ore.
- `max_m` is a sphere radius; a rock whose centre is exactly `max_m` away counts.
- A table that is not seeded yet holds no rocks, so the count is `0` (not `-2`), as with `MSCore_rockreg_nearest_n`.

## API 35: world key (worldkey module)

| Export | Since | Args | Returns | Notes |
|---|---|---|---|---|
| `MSCore_world_key` | 35 | `char* buf, int cap, int* gen, int* ready` | key length, `-1` unknown or exception, `-2` worldkey module off | Which save is loaded, for per-save mod settings. `buf` gets the key (UTF-8, NUL-terminated, at most `cap - 1` characters; the return value is the full length like `snprintf`, so a result `>= cap` means the key was cut). `gen` and `ready` may be NULL. Kill switch `module_disable("worldkey")`. |

- Key rule: the save slot name without a trailing `-Autosave` (any case, so an autosave shares its base save) and without a trailing `_S` or `_M`, lowercased; every character outside `a-z 0-9 space _ . -` becomes `%XX` (hex of the UTF-8 byte).
- A new game has the key `_new`, ready at once. Its first non-autosave save sets the key to that save's name and raises `gen`. Later saves under another name do not change the key.
- `gen` goes up on every key change and every load start. `ready` is `0` from the start of a load until the game finishes loading it, `1` otherwise (set when the finalize hook fires, when the load call returns, or by a 15 s fallback when the game reports a loaded world). Read per-save data only while `ready` is `1`.
- The same triple is written (atomic rename) to `Mods\MSCore\world_key.txt` as `gen<TAB>ready<TAB>key`. Lua: `MSCore.world.key()` and `MSCore.world.gen()` read that file.
- Not verified in game: the hook parameter shapes of `StartNewGame`, `LoadExistingGame`, `SaveGame`, `FinalizeLoadGame` (the slot is taken from the first string parameter found by reflection) and the `LoadingSlotName` / `LoadingMode` fallback. Until a world has started or loaded, the key can be unknown (`-1`).

## Error convention

Most functions that take `wchar_t* err, int errlen` follow the same rule:

- Return value `1` = success, `0` = failure.
- `err` gets the reason as a null-terminated wide string. `errlen` is the size of the buffer in `wchar_t` units. Longer text is truncated.
- Exceptions inside MSCore are caught and reported as `"exception"` with return `0`.
- Pass a buffer of at least 256 `wchar_t` to get useful messages.

Functions with a `why` buffer (`MSCore_find_item`, `MSCore_find_dock`) use the same buffer rule for the reason.

Functions that take a `void* obj` check that the object is alive before they use it. A dead object returns `0`, `NULL` or `-1`, depending on the function.

## Structs

The structs use the default C packing of a 64-bit build. Declare them exactly like this in your code. The sizes are checked with `static_assert` in MSCore.

The other structs are documented with their API level: `MsFlight` (API 10), `MsStationName` (API 12), `MsFleetTag` and `MsFleetShip` (API 13), `MsRegRock`, `MsRegShip` and `MsRegState` (API 16), `MsEnemy` (API 18), `MsEnemyStation` (API 26), `MsFloaterSec` (API 27) and `MsStationZone` (API 29).

### MsFilterRow (16 bytes)

| Offset | Field | Type | Notes |
|---|---|---|---|
| 0 | `item` | `void*` | Item UObject. |
| 8 | `amount` | `int32_t` | |
| 12 | `action` | `int32_t` | `0` LIMIT, `1` BUFFER. |

```cpp
struct MsFilterRow { void* item; int32_t amount; int32_t action; };
```

### MsSector (584 bytes)

| Offset | Size | Field | Notes |
|---|---|---|---|
| 0 | 4 | `id` | Save id of the sector. |
| 4 | 4 | `sys` | Solar system id. |
| 8 | 4 | `nores` | Number of ore entries in `ores`. |
| 12 | 4 | `pad` | Unused. |
| 16 | 24 | `ch[3]` | Chunk X, Y, Z (`long long`). |
| 40 | 24 | `he[3]` | Half extents X, Y, Z (`long long`). |
| 64 | 8 | `warp_dist` | Warp arrival distance (raw). |
| 72 | 320 | `ores[40]` | Ore item UObject pointers, max 40. |
| 392 | 192 | `name[96]` | Display name, `wchar_t`, null-terminated. |

```cpp
struct MsSector {
    int32_t id;
    int32_t sys;
    int32_t nores;
    int32_t pad;
    long long ch[3];
    long long he[3];
    long long warp_dist;
    void* ores[40];
    wchar_t name[96];
};
```

### MsScanRow (688 bytes)

Filled by `MSCore_scan`.

- `kind`: `0` ship, `1` asteroid, `2` station.
- `hull`, `max_hull` and `order_idx` are `-1` when unknown.
- `piloted` = the player pilots this ship.
- `loaded` = the rock actor is in the world (asteroids).
- `world` is the actor location in UE units, valid when `world_ok` is `1`.
- `loc` is chunk-relative and raw.
- `order` is the class name of the current order, empty when none.

| Offset | Size | Field | Notes |
|---|---|---|---|
| 0 | 8 | `obj` | Save object, or the rock actor for loaded rows. |
| 8 | 8 | `actor` | Rock actor, or the object's `Actor` property. Null when none. |
| 16 | 4 | `id` | Save object id (`ObjectId` for loaded rock rows). |
| 20 | 4 | `kind` | `0` ship, `1` asteroid, `2` station. |
| 24 | 4 | `sys` | Solar system id. |
| 28 | 4 | `loaded` | `1` when the rock actor is in the world. |
| 32 | 4 | `docked` | `1` when `DockID` is not 0. |
| 36 | 4 | `piloted` | `1` when the player pilots the ship. |
| 40 | 4 | `dock_id` | `DockID`. |
| 44 | 4 | `hull` | Current hull, `-1` unknown. |
| 48 | 4 | `max_hull` | `MaxHealth`, `-1` unknown. |
| 52 | 4 | `order_idx` | `CurrentOrderIndex`, `-1` none or out of range. |
| 56 | 4 | `order_dock` | `DockID` of the current order. |
| 60 | 4 | `world_ok` | `1` when `world` was read. |
| 64 | 24 | `ch[3]` | Chunk X, Y, Z (`long long`). |
| 88 | 24 | `loc[3]` | Chunk-relative location X, Y, Z (raw). |
| 112 | 24 | `world[3]` | Actor location X, Y, Z (`double`, UE units). |
| 136 | 4 | `nores` | Number of ore entries in `ores` (plus 4 bytes pad). |
| 144 | 64 | `ores[8]` | Ore item UObject pointers. |
| 208 | 128 | `name[64]` | Display name, `wchar_t`. |
| 336 | 128 | `type[64]` | Type: class name (ship, station), first ore display name (asteroid). |
| 464 | 128 | `oname[64]` | Object name. |
| 592 | 96 | `order[48]` | Current order class name, `wchar_t`. |

```cpp
struct MsScanRow {
    void* obj;
    void* actor;
    int32_t id;
    int32_t kind;
    int32_t sys;
    int32_t loaded;
    int32_t docked;
    int32_t piloted;
    int32_t dock_id;
    int32_t hull;
    int32_t max_hull;
    int32_t order_idx;
    int32_t order_dock;
    int32_t world_ok;
    long long ch[3];
    long long loc[3];
    double world[3];
    int32_t nores;
    void* ores[8];
    wchar_t name[64];
    wchar_t type[64];
    wchar_t oname[64];
    wchar_t order[48];
};
```

The header `cpp\MSCore\msc_api.hpp` in the MSCore source has the same definitions. Copy the layout, not the file.

## Gotchas

- Always resolve `MSCore_api` first and stop if it returns less than the version your code needs (`3` for the scan and chunk hold exports).
- Use a 256 `wchar_t` buffer for `err` so you get the full reason.
- The MSCore export `MSCore_add_input` skips the type id fix. The Lua `cmd.send` applies it.
