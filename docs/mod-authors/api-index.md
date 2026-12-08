---
title: API index
parent: Mod authors
nav_order: 9
---

# API index

Every public name a mod can call, with the page that describes it. Names come from the source in `Mods\MSCore\Scripts\` (Lua) and `cpp\MSCore\` (native). Versions: MSCore 0.10.0, Lua API 3, native API 33.

Pages marked **(dev)** are developer diagnostics, not for normal play: see [Developer tools]({{ site.baseurl }}{% link mod-authors/developer-tools.md %}).

Start from the module you need. For the words used in tables, read [Lua API]({{ site.baseurl }}{% link mod-authors/lua-api.md %}) conventions.

## How to find a name

| I want to | Go to |
|---|---|
| Check the API level, load the module, require a version | `MSCore.require`, `MSCore.api`, `MSCore.caps()` below |
| Call a native export from C++ | [Native C API]({{ site.baseurl }}{% link mod-authors/native-api.md %}) |
| Call a native export from Lua | [Native bridge]({{ site.baseurl }}{% link mod-authors/lua-api/native-bridge.md %}) |
| Declare what my mod needs and publish it | [Publishing]({{ site.baseurl }}{% link mod-authors/publishing.md %}), [Quickstart]({{ site.baseurl }}{% link mod-authors/quickstart.md %}) |
| See the short list of common calls | [Quick reference]({{ site.baseurl }}{% link quick-reference.md %}) |

## Lua: core and helpers

| Name | Kind | Page |
|---|---|---|
| `MSCore.api` | field (`3`) | [Core]({{ site.baseurl }}{% link mod-authors/lua-api/core.md %}) |
| `MSCore.version` | field (`"0.10.0"`) | Core |
| `MSCore.verified_build` | field (game exe size) | Core |
| `MSCore.native` | field (native wrappers or `nil`) | [Native bridge]({{ site.baseurl }}{% link mod-authors/lua-api/native-bridge.md %}) |
| `MSCore.require(n)` | function | Core |
| `MSCore.logger(tag)` | function, returns `log, try` | Core |
| `MSCore.hook(name, path, cb, post)` | function | Core |
| `MSCore.hook_caps` | field (failed hooks) | Core |
| `MSCore.caps()` | function (caps table) | Core |
| `MSCore.module_disable(name, why)` | function (kill switch) | Core |
| `MSCore.safe.try`, `.val`, `.nameOf`, `.valid`, `.objName`, `.live`, `.rd` | functions | [Safe and objects]({{ site.baseurl }}{% link mod-authors/lua-api/safe-objects.md %}) |
| `MSCore.resolve` | table (class and path names) | Safe and objects |
| `MSCore.units.RAW_PER_M`, `.CHUNK_M`, `.abs_pos`, `.dist_m` | field, functions | [Units and hacks]({{ site.baseurl }}{% link mod-authors/lua-api/units-hacks.md %}) |
| `MSCore.hacks.add`, `.list` | functions | Units and hacks |
| `MSCore.events.on`, `.off`, `.running` | functions | [Events and loader]({{ site.baseurl }}{% link mod-authors/lua-api/events-loader.md %}) |
| `MSCore.loader.status`, `.updates`, `.on_update` | functions | Events and loader |

## Lua: UI

| Name | Kind | Page |
|---|---|---|
| `MSCore.ui.mk`, `.setText`, `.clearClicks`, `.onClick`, `.lin`, `.rgba`, `.smallFont`, `.hadd` | functions | [UI]({{ site.baseurl }}{% link mod-authors/lua-api/ui.md %}) |
| `MSCore.wbp` (window module: `open`, `close`, `inventory_grid`, `cost_row`, `fmt_int`, `widget`, `instance`, `is_window`, `on_open`, `close_pause`, `geometry_log`, `selftest`, `caps`, `disable`) | module | UI |
| `MSCore.wbp` (holograms: `ship_hologram`, `hologram_texture`, `set_ship_hologram`, `hologram_stats`, `hologram_caps`, `hologram_disable`) | functions | UI |
| `MSCore.wbp` (item icons: `item_icon`, `item_list`, `set_item_icon`, `items_caps`, `items_disable`) | functions | UI |
| `MSCore.wbp` (fleet windows: `open_fleets_window`, `close_fleets_window`, `fleets_window_open`, `fleet_popup_candidates`, `open_fleet_assign`, `fleet_assign_caps`) | functions | UI |
| `MSCore.items.icon`, `.set_icon` | functions | [Warp and docks]({{ site.baseurl }}{% link mod-authors/lua-api/warp-docks.md %}) (item icons) |

Not every `wbp` name has its own row on the UI page. The list above is the source list; treat names missing from the UI page as internal until a page covers them.

## Lua: ships, commands, orders

| Name | Kind | Page |
|---|---|---|
| `MSCore.ships.list`, `.get`, `.mine`, `.is_docked`, `.hull`, `.pilot_console`, `.warp_fuel` | functions | [Ships and commands]({{ site.baseurl }}{% link mod-authors/lua-api/ships-commands.md %}) |
| `MSCore.cmd.send`, `.send_typed` | functions | Ships and commands |
| `MSCore.steer.aim`, `.stop`, `.throttle` | functions | Ships and commands |
| `MSCore.orders.new`, `.update`, `.delete`, `.autopilot`, `.skip_to` | functions | [Orders and filters]({{ site.baseurl }}{% link mod-authors/lua-api/orders-filters.md %}) |
| `MSCore.filters.send` | function | Orders and filters |

## Lua: warp, docks, world, scan

| Name | Kind | Page |
|---|---|---|
| `MSCore.warp.send`, `.pinned_sector`, `.sectors` | functions | [Warp and docks]({{ site.baseurl }}{% link mod-authors/lua-api/warp-docks.md %}) |
| `MSCore.docks()` | function | Warp and docks |
| `MSCore.find_item(res)` | function | Warp and docks |
| `MSCore.scan(kind, f)` | function | [Scan and chunks]({{ site.baseurl }}{% link mod-authors/lua-api/scan.md %}) |
| `MSCore.rocks(sys, f)` | function | Scan and chunks |
| `MSCore.class(name)` | function | Scan and chunks |
| `MSCore.chunks.hold`, `.release` | functions | Scan and chunks |

## Lua: blocks and fleets

| Name | Kind | Page |
|---|---|---|
| `MSCore.blocks.register`, `.status`, `.debug_dump`, `.caps`, `.selftest`, `.disable` | functions | [Blocks and research]({{ site.baseurl }}{% link mod-authors/lua-api/blocks.md %}) |
| `MSCore.blocks.allow_research` | field (default `false`) | Blocks and research |
| `MSCore.fleets.list`, `.of_ship`, `.create`, `.rename`, `.delete`, `.assign`, `.unassign` | functions | [Fleets]({{ site.baseurl }}{% link mod-authors/lua-api/fleets.md %}) |
| `MSCore.fleets.caps`, `.write_caps`, `.invalidate`, `.disable` | functions | Fleets |
| `MSCore.fleets.probe`, `.capture` **(dev)** | functions | Fleets (dev tools only) |

## Lua: factory, inventory, guards

| Name | Kind | Page |
|---|---|---|
| `MSCore.inv.slots`, `.total`, `.free_space`, `.room_from_slots`, `.stack_multiplier`, `.find_container`, `.stage_moves`, `.moveout_slots` | functions | [Factory and inventory]({{ site.baseurl }}{% link mod-authors/lua-api/factory-inventory.md %}) |
| `MSCore.factory.*` (parsers, recipes, layout and config helpers) | functions | Factory and inventory |
| `MSCore.factory_native.*` (`place`, `disassemble`, `set_recipe`, `port`, `inv_move`, `read_station`, `read_docks`, `read_inventory`, `read_block_class`, `rename_dock`, `rename_ship`, `set_dock_filter`, `inv_split`, `add_block`, `remove_block`, `pending`, `find_buildable`) | functions | Factory and inventory |
| `MSCore.designer.caps`, `.status`, `.disable` | functions (crash guard) | [Native bridge]({{ site.baseurl }}{% link mod-authors/lua-api/native-bridge.md %}) (guard globals) |
| `MSCore.nullcls.caps`, `.status`, `.disable` | functions (crash guard) | Native bridge |

## Developer diagnostics **(dev)**

| Name | Page |
|---|---|
| `DevEval` helpers (`log`, `first`, `findall`, `find`, `get`, `set`, `call`, `dump`, `hook`, `timer`, `watch`, ...) | [Developer tools]({{ site.baseurl }}{% link mod-authors/developer-tools.md %}) |
| `MSCore.body.teleport_body_to_camera`, `.selftest`, `.caps`, `.disable`, `.world_to_local`, `.local_to_world` | Developer tools |
| MSCore selfcheck (`selfcheck.run`, `selfcheck.log`) | Developer tools |
| Fleet self-test (MSFleet) | Developer tools |

## Native exports

The native API is `MSCore_api()` = `33`. Each export is listed with the API level that added it. Full signatures, returns and status are in [Native C API]({{ site.baseurl }}{% link mod-authors/native-api.md %}).

| API | Exports |
|---|---|
| base | `MSCore_api`<br>`MSCore_add_input`<br>`MSCore_view_send`<br>`MSCore_throttle`<br>`MSCore_find_item`<br>`MSCore_find_dock`<br>`MSCore_new_order`<br>`MSCore_update_order`<br>`MSCore_delete_order`<br>`MSCore_autopilot`<br>`MSCore_skip_to`<br>`MSCore_filter_send`<br>`MSCore_filters_read`<br>`MSCore_warp_send`<br>`MSCore_arrival`<br>`MSCore_jump_cost`<br>`MSCore_chunk_of`<br>`MSCore_axes_of`<br>`MSCore_sys_id`<br>`MSCore_sec_warp_dist`<br>`MSCore_sectors`<br>`MSCore_pin_ensure`<br>`MSCore_pinned` |
| 3 | `MSCore_scan`, `MSCore_scan_ok`, `MSCore_chunk_hold`, `MSCore_chunk_release`, `MSCore_chunk_ready` |
| 4 | `MSCore_send_typed`, `MSCore_find_buildable`, `MSCore_build_place`, `MSCore_disassemble`, `MSCore_set_recipe`, `MSCore_port_toggle`, `MSCore_inv_move`, `MSCore_inv_move_to`, `MSCore_inv_split` |
| 7 | `MSCore_chunk_hold2` |
| 8 | `MSCore_class`, `MSCore_scan_rocks` |
| 9 | `MSCore_ship_shields` |
| 10 | `MSCore_ship_flight`, `MSCore_ship_set_throttle`, `MSCore_ship_zero`, `MSCore_ship_console`, `MSCore_actor_loc`, `MSCore_world_paused` |
| 11 | `MSCore_ship_repair`, `MSCore_ship_repair_need` |
| 12 | `MSCore_stations` |
| 13 | `MSCore_fleet_tags`, `MSCore_fleet_ships` |
| 14 | `MSCore_ship_hull` |
| 15 | `MSCore_ship_mining_caps`, `MSCore_presence_step` |
| 16 | `MSCore_rockreg_feed`, `MSCore_rockreg_state`, `MSCore_rockreg_get`, `MSCore_rockreg_box`, `MSCore_rockreg_seg`<br>`MSCore_rockreg_nearest_n`, `MSCore_rockreg_nearest_surface`, `MSCore_rockreg_area_ready`, `MSCore_rockreg_report` |
| 17 | `MSCore_ship_caps` |
| 18 | `MSCore_enemies_near`, `MSCore_ship_fire`, `MSCore_ship_weapon_range` |
| 19 | `MSCore_dock_kind` |
| 20 | `MSCore_spawn_practice_enemy` |
| 21 | `MSCore_ship_threat` |
| 22 | `MSCore_ship_strafe`, `MSCore_ship_strafe_zero`, `MSCore_strafe_tick` |
| 23 | `MSCore_enemy_velocity`, `MSCore_enemy_aim` |
| 24 | `MSCore_enemy_motion` |
| 25 | `MSCore_ship_guns`, `MSCore_sim_rate` |
| 26 | `MSCore_enemy_stations` |
| 27 | `MSCore_floaters` |
| 28 | `MSCore_chunk_stats` |
| 29 | `MSCore_station_zones` |
| 30 | `MSCore_dock_listed` |
| 31 | `MSCore_heal_ship_dock` |
| 32 | `MSCore_jump_cancel` |
| 33 | `MSCore_ship_inv_ids`, `MSCore_inv_slots` |

The API 20 to 24 exports and `MSCore_world_paused` have their own section, "API 10 to 24", in the native page.

Lua globals registered by the DLL are `MSCoreNative_*`. Some also have a C export of the same job, and some are Lua only. Use them through `MSCore.native` or directly. Their full behaviour is in [Native bridge]({{ site.baseurl }}{% link mod-authors/lua-api/native-bridge.md %}).

- `MSCoreNative_version`, `_alive`, `_send_cmd`, `_view_send`, `_throttle`, `_offsets`, `_check_offsets`, `_check`
- `MSCoreNative_loader_status`, `_scan`, `_pinned`, `_pin_ensure`, `_capture_tick`, `_memwatch_tick`, `_memwatch_gc_done`, `_ghost_tick`
- `MSCoreNative_read_station`, `_read_docks`, `_read_inventory`, `_read_block_class`, `_rename_dock`, `_set_dock_filter`, `_inv_split`, `_export_ok`
- `MSCoreNative_add_block`, `_remove_block`, `_pending`, `_fleets_read`, `_fleet_cmd`, `_fleets_probe`, `_module_disable`, `_option`
- `MSCoreNative_refund_enable`, `_refund_status`, `_refund_log`, `_redirect_enable`, `_redirect_stats`, `_designer_guard`, `_designer_guard_status`, `_nullcls_guard`, `_nullcls_guard_status`

## Not documented here

- `deveval.lua` and `mscore_body.lua` internals: see [Developer tools]({{ site.baseurl }}{% link mod-authors/developer-tools.md %}).
- Config keys read with `MSCoreNative_option` (for example `modules.memfix`, `modules.jump_cancel`, `modules.ghost_resync`, `dev.eval`): see [Native bridge]({{ site.baseurl }}{% link mod-authors/lua-api/native-bridge.md %}) and [Native C API]({{ site.baseurl }}{% link mod-authors/native-api.md %}).
