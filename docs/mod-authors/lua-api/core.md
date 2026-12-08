---
title: "Core"
---

# Core

Top-level `MSCore` fields, `MSCore.require` and `MSCore.logger`.

## Fields

| Field | Type | Notes |
|---|---|---|
| `MSCore.api` | number | `3` |
| `MSCore.version` | string | `"0.10.2"` |
| `MSCore.verified_build` | number | `149347840`, the game exe size MSCore was verified with. |
| `MSCore.native` | table or `nil` | Wrappers for the `MSCoreNative_*` globals. `nil` when the DLL is not loaded. |

## Functions

| Function | Args | Returns | Notes |
|---|---|---|---|
| `MSCore.require(n)` | `n`: API number | `MSCore` | Errors when `n` is not a number or is larger than `MSCore.api`. |
| `MSCore.logger(tag)` | `tag`: string prefix | `log, try` | See the two helpers below. |
| `MSCore.hook(name, path, cb [, post])` | `name`: logical name, `path`: function path, `cb`/`post`: callbacks | `true` or `false` | `RegisterHook` under `pcall`, never throws. On failure logs `[MSCore] COMPAT hook <name> off: <why>` once and sets `MSCore.hook_caps[name] = "off:<why>"`. `post` defaults to a no-op. |
| `MSCore.world.key()` | none | `key, ready` or `nil` | Which save is loaded (native API 35). `key` is the lowercased slot name without `-Autosave`, `_S`, `_M` (`_new` before a new game's first save), `ready` is `false` while a save loads. `nil` when unknown or the DLL is older. Thin reader of `Mods\MSCore\world_key.txt`. Rules: [Native C API](/mod-authors/native-api.md), API 35. Verified in game (load path); new-game `_new` rename not yet seen. |
| `MSCore.world.gen()` | none | integer or `nil` | Changes on every key change and every load start. Compare it to your last value to reload per-save data. |
| `log(...)` | any values | - | Prints `tag` followed by all arguments joined with spaces. |
| `try(label, f, ...)` | `label`, function `f`, extra args | `ok, result` | Calls `f` with `pcall`. Logs `label ok` or `label FAIL: <error>`. |

`log` and `try` come from `MSCore.logger`. They are not fields of `MSCore`.

## Example

```lua
local MSCore = require("mscore")
MSCore.require(1)

local log, try = MSCore.logger("[MyMod] ")
local ok, v = try("read hull", function() return 1 + 1 end)
log("ok =", tostring(ok), "value =", tostring(v))
```

## Gotchas

- Put `MSCore.require(n)` at the top of `main.lua`. It stops the mod early when the installed API is older.
- Check `MSCore.native` before you use it: `if MSCore.native then ... end`. It is `nil` when the DLL is missing.
- `safe.try` in [Safe and objects](/mod-authors/lua-api/safe-objects.md) does the same job as `try`.
