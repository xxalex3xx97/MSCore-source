---
title: Native bridge
parent: Lua API
grand_parent: Mod authors
nav_order: 8
---

# Native bridge

`MSCore.native` is `nil` when the DLL is not loaded. Otherwise it has the fields below. Each one is the raw `MSCoreNative_*` global.

For the C side of the same exports, see [Native C API]({{ site.baseurl }}{% link mod-authors/native-api.md %}).

## Functions

| Function | Args | Returns | Notes |
|---|---|---|---|
| `native.version` | `()` | string | The native DLL version string. |
| `native.alive` | `(obj)` | boolean | `false` for `nil`, numbers and dead objects. |
| `native.send_cmd` | `(receiver, cmd)` | `ok, err` | Sends a command. |
| `native.view_send` | `(cid, yawDeg, pitchDeg)` | `ok, err` | Sets the view offset. |
| `native.throttle` | `(sid, delta)` | `ok, err` | Sends a throttle step. |
| `native.offsets` | `()` | string | `typeid_off=0x28 throttle_id=0x3a view_raw_per_deg=65536` |
| `native.check_offsets` | `()` | `ok, detail` | Checks the offsets above. |
| `native.new_order` | `(receiver, cls)` | `ok, err` | Creates an order. |
| `native.update_order` | `(oid, target, item, cmp, amount)` | `ok, err` | Updates an order. |
| `native.delete_order` | `(sid, oid)` | `ok, err` | Deletes an order. |
| `native.autopilot` | `(sid, on)` where `on` is `0` or `1` | `ok, err` | Takes the number form. |
| `native.skip_to` | `(sid, idx)` | `ok, err, before, after` | Skips to an order index. |
| `native.filter_send` | `(sid, idx, item, amount, action, remove)` | `ok, err` | Sets a filter row. |
| `native.warp_send` | `(sid, sys, cx, cy, cz, ax, ay, az, wrap, set_target)` | `ok, err` | Teleport warp. `cx, cy, cz` = chunk, `ax, ay, az` = raw arrival. |
| `native.pinned` | `()` | number | Sector id, `0` = none. |
| `native.pin_ensure` | `()` | boolean | `true` once the map pin hook is armed. Call every tick until it returns `true`. |
| `native.check` | `(name)` | `ok, detail` | Read-only world checks. Names are listed below. |
| `native.loader_status` | `()` | string | One line per mod: `name\|installed\|remote\|state`. |
| `native.scan` | `(kind, max_age_ms, type, sys, loaded_only)` | string | One line per row, `\n` ended. Numbers as in `MSCore_scan`. Use `MSCore.scan` instead; it parses the lines. |
| `native.chunk_hold` | `(owner, sys, X, Y, Z)` | `ok, err` | Holds the chunk cube for `owner`. `ok` is true for a set and for an unchanged cube. |
| `native.chunk_release` | `(owner)` | boolean | Drops the owner's cube. |
| `native.read_station` | `(stationId)` | `ok, text` | Raw station text. See [Station, dock and inventory text](#station-dock-and-inventory-text). |
| `native.read_docks` | `(stationId)` | `ok, text` | 0.8.3. Raw dock text. See [Station, dock and inventory text](#station-dock-and-inventory-text). |
| `native.rename_dock` | `(receiverId, text)` | `ok, err` | 0.8.3 build 3. Renames a dock. Prefer `factory_native.rename_dock`. |
| `factory_native.rename_ship` | `(shipId, text)` | `ok, err` | Lua-only wrapper over `native.rename_dock`. See [Station, dock and inventory text](#station-dock-and-inventory-text). |
| `native.read_inventory` | `(invId)` | `ok, text` | Raw inventory text. Prefer `factory_native.read_inventory`. |
| `native.inv_split` | `(invId, src, amount, dst)` | `true` or `false, err` | 0.7.6: move `amount` items from slot `src` to empty slot `dst` of the same Inventory. Prefer `factory_native.inv_split`. |
| `native.add_block` | `(station, classPath, gx, gy, h, rot)` | `ok, err` | 0.8.0: AddBlockInput (type id `30`) to the station. `classPath` is the full class path from a `B` line. Prefer `factory_native.add_block`. |
| `native.remove_block` | `(station, classPath, gx, gy, h, rot)` | `ok, err` | 0.8.0: RemoveBlockInput (type id `31`), same args as `add_block`. Removes the first pending entry matching class, X, Y, Height and Rotation. Prefer `factory_native.remove_block`. |
| `native.pending` | `(station, apply, reset, primary, player, editing)` | `ok, err` | 0.8.0: PendingBlueprintInput (type id `33`). `apply` and `reset` are `0` or `1`, exactly one set. `apply` needs `primary` and `player` > 0. `editing` is a block id or `0`. Prefer `factory_native.pending`. |
| `native.read_block_class` | `(classPath)` | `ok, text` | 0.8.0: class defaults of one BuildingBlockObject class (`K` line, then one `I` line per cost item). Prefer `factory_native.read_block_class`. |
| `MSCoreNative_designer_guard` / `MSCoreNative_designer_guard_status` (globals, not `native.*` fields) | `(bool)` / `()` | string | Workaround for a game crash. See [Designer guard](#designer-guard). |
| `native.refund_enable` | `(bool)` | string | Probe log switch. Returns the status. See the notes below. |
| `native.redirect_enable` | `(bool)` | string | 0.7.5, default OFF: Blueprint Unit refund and build-charge redirect. See [Refund redirect](#refund-redirect). |
| `MSCoreNative_option` | `(key)` | boolean | Current value of a `config.json` key (for example `modules.memfix`, `dev.eval`), re-read on each call. `true` only when the key is `true`. Global, not a `native.*` field. |
| `native.jump_cancel` | `(sid)` | `ok, err` | API 32. Clears the armed jump target of ship `sid` (CancelJumpTarget). Fails with `jump_cancel module off` when the kill switch is set. |
| `native.redirect_status` (global `MSCoreNative_refund_status` also exists; no `native.refund_status` field) | `()` | string | `off`, `on: redirect=on probe_log=off groups=yes` or `COMPAT refund failed: <why>`. |
| `native.redirect_stats` | `()` | string | `refund=<n> refund_fallback=<n> charge=<n> skipped=<n> group_made=<n> group_fail=<n> errors=<n>`. |
| `native.refund_log` | `()` | string | Last 200 log lines (`REDIRECT refund ...`, `REDIRECT charge ...`, `COMPAT ...`, and `PROBE ...` when the probe is on). |

`native.check` names: `classes`, `controller`, `sectors`, `arrival`, `jump_cost`, `pin_hook`, `filters_read`, `find_item`, `find_dock`, `scan`, `chunks`.

## Station, dock and inventory text

- `native.read_station` returns one `B` or `M` line per block or machine, tab separated.
  - 0.8.0: `B` lines have a 7th column, the full class path.
  - 0.8.3: an 8th column, the BlockID (`-1` unreadable), and a 9th column `mids` (child MachineIDs, comma-separated, empty when none).
  - Prefer `factory_native.read_station`.
- `native.read_docks` (0.8.3) returns one `D` line per Dock whose ParentID is the station: `machine_id, block_id, parent_id, class, display_name, raw_id`. Prefer `factory_native.read_docks` (rows).
- `native.rename_dock` (0.8.3 build 3) renames the dock with MachineID `receiverId` to `text` (UTF-8, 1-200 chars).
  - It uses the native `SetTextInputCommand.CreateInputSetText` and `AddInputCommand`. The FText never reaches Lua.
  - Prefer `factory_native.rename_dock`.
- `factory_native.rename_ship` is a Lua-only wrapper over `native.rename_dock`. Ships take the same command with the ship id as receiver.
  - Needs a positive number id and a non-empty string.
  - The new name shows after the next ship scan.
- `native.read_inventory` returns one `S` line per slot: `S item amount max`. `item` is empty for an empty slot.
- `native.inv_split` is a local edit, not a game command. Co-op desync is possible, so use it in single-player only.
  - Slots are 0-based. Same Inventory only.
  - `factory_native.inv_split` returns `true` or `nil, err`.

## Designer guard

- Workaround for a game crash: the Designer `IsBlockAvailable` reads a null block class (0x110).
- The native module patches the function in memory at start.
- `designer_guard(false)` restores the original bytes with one interlocked 8-byte store (kill switch). `true` re-verifies and installs again, which also works after a kill switch.
- Status text is one of:
  - `on target=0x... blocked=<n>`
  - `off: <why>`
  - `restore failed: ...` (the restore write failed, the guard is still on)
  - `COMPAT designer_guard failed: <why>`
- Off at start with the file `Mods/MSCore/designer_guard_off.txt`.
- Lua side: `MSCore.designer.caps()`, `status()` and `disable(why)`.
  - `disable` returns true only when the native restore succeeded. Otherwise it prints the failure and stays on.
  - `MSCore.module_disable('designer_guard')` is the module kill switch.

## Refund redirect

- 0.7.5, default OFF. Blueprint Unit refund and build-charge redirect. Off at MSCore start.
- `true` turns it on, `false` turns it off. Blueprint Unit calls `true` only while it builds.
- A Lua `true` arms an auto-off. BPU renews it about every 4 s while its run is active.
- A Lua `false` while armed only starts draining. The redirect stays on until 8 s after the last redirected refund or charge (log `REDIRECT auto-off (idle 8 s)`). The hard cap is 600 s after the last `true`. Status shows `draining`.
- At start it is on only with the file `Mods/MSCore/refund_redirect_on.txt` (permanent on, opt-in).
- `native.redirect_enable` returns the status.
- `native.refund_enable` is a probe log switch. `true` validates, installs the hooks and turns the `PROBE ...` log lines on. `false` turns them off.
  - Default off. Also on when `Mods/MSCore/refund_probe.txt` exists.

> **Known limitation: co-op.** The redirect decides from sim state only, but the game is lockstep. A client without the hook would put refund and charge in different inventories and desync.
> Every player needs the same MSCore version with the redirect on, and the pak with `BP_BPUnitStoreObj_01_C`. Designer and teardown paths are untested.

## Example

```lua
local MSCore = require("mscore")

if MSCore.native then
    print("native " .. MSCore.native.version() .. "\n")
    local ok, detail = MSCore.native.check("controller")
    print(tostring(ok) .. " " .. tostring(detail) .. "\n")
else
    print("native DLL not loaded\n")
end
```

## Gotchas

- `autopilot` takes `0` or `1`. The Lua `orders.autopilot` converts a boolean for you.
- Call `pin_ensure` every tick until it returns `true`. The map controller may not exist when the mod loads.
- `check` only reads. It does not change the game.
