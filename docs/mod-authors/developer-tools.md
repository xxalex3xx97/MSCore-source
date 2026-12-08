---
title: "Developer tools"
---

# Developer tools

::: warning
**Developer diagnostics: not for normal play.**
Everything on this page is for mod developers testing against a live game.
DevEval and the body teleport are off unless `dev.eval` is `true` in `Mods\MSCore\config.json`.
Do not ship a release that turns them on for players. Co-op sessions refuse the body teleport.
:::

Status key used below: **live** = run in the game by the author; **not live** = code only, or the source gives no live result.

## 1. DevEval (runtime Lua eval)

Source: `Mods\MSCore\Scripts\deveval.lua`, usage in `Mods\MSCore\deveval\USAGE.txt`, examples in `Mods\MSCore\deveval\examples\`.

### Enable

- Set `"dev.eval": true` in `Mods\MSCore\config.json`. It is read through `MSCoreNative_option("dev.eval")` at start and on every 250 ms poll. Setting it to `false` stops DevEval at the next poll.
- Without the native DLL the fallback is the file `Mods\MSCore\deveval_on.txt` (present) and no `deveval_off.txt`.
- The selfcheck prints a `deveval` line (loaded, enabled, polls, runs).

### Workflow

1. Write `Mods\MSCore\deveval\eval_in\NAME.lua` (name: letters, digits, `_`, `-`, `.`).
2. Append the line `NAME` to `eval_in\_go.txt`. Lua cannot list folders, so this file is the trigger.
3. Shortcut: a file `eval_in\now.lua` runs by itself.
4. Within about 250 ms the output goes to `eval_out\NAME.txt` (first line `# <time> NAME OK|ERROR|LOADERR`, max 64 KB). A one-line summary goes to `eval_out.txt` (ring, about 200 KB, cut from the front). The request file is renamed to `NAME.lua.done`.

Requests run once, on the game thread. A long loop blocks the game and cannot be stopped: use `timer()` or `watch()`.

### Helpers (sandbox globals)

Every helper is pcall-safe and returns `nil` or `false` on failure. `log` and `print` write to the request's output. Objects print by full name.

| Helper | What it does |
|---|---|
| `log(...)`, `print(...)` | Append values to this request's output. |
| `first(cls)`, `findall(cls)`, `find(path)` | `FindFirstOf`, `FindAllOf`, `StaticFindObject`. Only valid objects. |
| `obj_ok(o)` | `IsValid` wrapper. |
| `get(o, "Prop")` | Property value, unwrapped with `:get()`. |
| `set(o, "Prop" or "Struct.Field", v)` | Writes a property. Returns `true` on success. |
| `pnum(raw)` | PNum int32 16.16 to float (`raw / 65536`). To set a PNum, write the raw int32. |
| `call(o, "Func", ...)` | `ok, result`, a pcall'd UFunction call. |
| `dump(o)` | Class chain and every property value. |
| `ships()` | `MSCore.ships.list()` entries `{id, name, obj}`. |
| `enemies()` | `EnemyShipObject` objects with their `ID`. |
| `native(name, ...)` | `MSCore.native[name]`, else global `MSCoreNative_<name>`, else a global `<name>`. |
| `hook(path, fn?)` | `RegisterHook`. Arguments are logged. Refused until a world is up (about 8 s, 32 ticks). Returns an id. |
| `hooklog(id, n)` | Last `n` logged hook calls. |
| `unhook(id)` | Only disables the logger. `unhook(id, true)` really unregisters (risky, see below). |
| `timer(name, ms, fn, max)` | Runs `fn` every `ms` (250 ms resolution). Default `max` 600 runs. An error stops it. |
| `stop(name)` | Stops a timer. |
| `watch(name, fn, ms)` | Logs `fn()` to `eval_out.txt` when its formatted value changes. Max 2400 polls. |
| `csv(name, {header})`, `csv_row(name, ...)` | Writes `eval_out\NAME.csv`. |
| `fmt(v)` | Formatter. |
| `MSCore` | The MSCore table. |

### Examples

Read a ship's fields (`dump_ship.lua` in `examples\` does more):

```lua
local ship = ships()[1]
if ship then dump(ship.obj) end
```

Log a hook (only after the world is up):

```lua
local id = hook("/Script/MainSequence.DMSPlayerController:AddInputCommand")
timer("hooks_ok", 1000, function() log(#hooklog(id, 5)) end, 3)
```

Watch a value:

```lua
watch("ship1_hull", function()
  local s = ships()[1]
  return s and MSCore.ships.hull(s.id)
end, 500)
```

Hook path and the watch above are examples of the call shape only. Not run in game in this pass.

### Safety and warnings

- Game thread only. Every call is pcall'd. The output is capped at 64 KB per request. There are no sockets.
- Kill switch: `dev.eval` false, or `deveval_off.txt`. `MSCore.module_disable` does not stop DevEval.
- **Never walk UMG widget `TArray`s or other unvalidated engine arrays.** Reported crash source during development (user report 2026-12-08, not reproduced in this pass).
- `unhook(id)` does not unregister. `UnregisterHook` crashed the game before. Hooks stay registered until restart.
- Do not Ctrl+R with pending delayed callbacks. Do not register a hook on a game function from a second Lua state (crash 2026-11-19, see `deveval\README.md`).
- Never call `call()` on class default objects, objects without `UberGraphFrame`, or Blueprint custom events.

Live status: DevEval was used during development. Individual helpers are **not live**-verified in this document.

## 2. Body teleport (`MSCore.body`)

Source: `Mods\MSCore\Scripts\mscore_body.lua`, contract names in `mscore_contract.lua` (`C.body`). Installed as `MSCore.body` by `mscore.lua`.

Moves the real character (`DMSCharacter`) to the spectator camera position.

| Function | Returns | Notes |
|---|---|---|
| `MSCore.body.teleport_body_to_camera()` | `true, dist_m` on success | `dist_m` is the move distance, rounded to 0.1 m. |
| same | `nil, "off:<why>"` | Module off, or `dev.eval` is not `true`. |
| same | `nil, "refused:<why>"` | No controller, co-op session, not exactly one `DMSCharacter`, no camera, no station environment, station fields unreadable. |
| `MSCore.body.selftest()` | `allok, detail` | Read-only. Checks controller, pawn, body, env, station and station fields. Never moves the body. |
| `MSCore.body.caps()` | `"ok"` or `"off:<why>"` | Caps row `body_teleport`. |
| `MSCore.body.disable(why)` | - | Runtime kill switch. Also `MSCore.module_disable("body_teleport", why)`. |
| `MSCore.body.world_to_local(cam_uu, chunk, loc, quat)` | local metres | Pure math. |
| `MSCore.body.local_to_world(chunk, loc, quat, ll)` | world cm | Pure math. |

Gate and checks: `MSCoreNative_option("dev.eval")` must be `true`. Co-op is refused via `IsSinglePlayer`. Any error inside disables the module for the session.

### Position formula

Verified value from the source comment (probe 2026-12-07, error 0.01 uu):

```text
actor_cm = (Chunk * 2048 + station.Location + Rotate(station.Quat, LocalLocation)) * 100
```

- `Chunk`, `Location`, `Quat` are read from the station object (`ChunkLocation`, `Location`, `Quat`). `LocalLocation` is the body's `LocalLocation`. Location is in metres (raw / 65536).
- Inverse, used for the camera: `local = Rotate(conj(station.Quat), cam_m - Chunk * 2048 - station.Location)`, where `cam_m = cam_cm / 100`.
- The move is `SetCharacterLocation` with the local location as a `{X, Y, Z}` raw PNum struct and a second argument `false` (its meaning is not named in the source; unverified).

Example (only in a single-player dev session with `dev.eval` true):

```lua
local ok, dist_or_nil, why = MSCore.body.teleport_body_to_camera()
if ok then log("moved", dist_or_nil, "m") else log("body teleport", dist_or_nil, why) end
```

Not verified: the teleport, co-op refusal and the kill switch on a live game in this pass (the formula is from the source comment). Mark any result you get from a live run in your own notes.

## 3. Self-tests

### 3a. MSCore selfcheck (read-only)

Source: `Mods\MSCore\Scripts\selfcheck.lua`, started by `main.lua` about 8 s after a world loads (automatic, no key press). Sends no game command.

Output goes to the UE4SS log with a `[MSCore]` prefix and to `Mods\MSCore\selfcheck.log` (overwritten each run). Format:

```text
MSCore <version> api <n> selfcheck <yyyy-mm-dd hh:mm:ss>
<check name, padded to 24>  <OK|BROKEN|SKIP|CHANGED>  <detail>
...
SUMMARY ok=<n> broken=<n> changed=<n> skip=<n>
```

Statuses: `OK`, `BROKEN`, `SKIP` (precondition missing, for example no player), `CHANGED` (exe size differs from `verified_build`).

Check names in the file, in order:

- Core and safe helpers: `core.api`, `safe.try`, `safe.valid`, `safe.rd`, `safe.live player`, `safe.live controller`, `safe.val`, `safe.nameOf/objName`
- Resolve, items, UI and units: `resolve.controllerPath`, `resolve.item (FindAllOf)`, `items.icon`, `items.list`, `ui.mk/setText`, `ui.rgba`, `units`, `events`
- Native and widgets: `native.version`, `native.alive`, `native.offsets`, `native.caps no runtime off`, `widgets.contract`, `wbp.fleet_open`, `wbp.hologram`, `wbp.hologram ttl`, `wbp.hologram refresh`, `wbp.hologram consumer`, `blocks.contract`, `body.contract`, `rocks.caps`, `native.check_offsets`, `native.send_cmd guard`, `export.*`, `native.*`, `factory_native.api`, `factory_native.rename_ship`
- Ships, steering, orders and loader: `ships.list`, `ships.mine`, `ships.get`, `ships.is_docked`, `ships.hull`, `ships.pilot_console`, `ships.warp_fuel`, `steer.api`, `orders.api`, `loader.api`, `loader.scan`, `world.*`, `ships.mining_caps`, `ships.invxfer`, `ships.ship_caps`, `stations.dock_kind`, `stations.dock_listed`
- Combat and ship checks: `ships.threat`, `ships.strafe`, `ships.ballistics`, `ships.estations`, `ships.stshield`, `ships.floaters`, `deveval`, `ships.memwatch`, `ships.ghostdock`, `ships.jumpcancel`, `ships.memprof`, `ships.capture`
- Fleets, scan, warp and the rest: `fleets.list`, `scan.api`, `warp.sectors`, `warp.pinned`, `docks`, `native.read_docks`, `hacks`, `blocks.status`, `exe size`

`world.key` checks the world key module: hooks armed and the current key, gen and ready (SKIP until a world has started or loaded).

Some names are built from a loop (`export.*`, `native.*`, `world.*`) and show the real name in the file. The exact list depends on the build; read `selfcheck.log` for the names your build wrote.

Not verified: the check list above is taken from the source file, not from a live `selfcheck.log`.

### 3b. Fleet self-test (MSFleet dev window)

Belongs to the MSFleet mod, not to MSCore. Taken from the project brief (2026-12-08): FleetUI dev window with Run, Stop, Restore now and Resume; report written to `Mods\MSFleet\logs\FleetSelfTest-<date>.txt`; steps A to G; it uses the inventory ids of `MSCore_ship_inv_ids` (API 33) and it restores what it touches.

::: warning
**Warning:** The MSFleet source was not read in this pass.
Steps A to G, the restore rules and the report layout are **not verified** here.
Read the MSFleet repository docs before you rely on them.
:::

## Related

- [API index](/mod-authors/api-index.md)
- [Native C API](/mod-authors/native-api.md) (`MSCore_api` 35, inventory ids API 33, rock count API 34, world key API 35)
- [Changelog](/changelog.md)
