---
layout: home
hero:
  name: MSCore
  text: "MSCore is a shared base for mods of the Main Sequence Demo game."
  tagline: "Shared helpers, mod manager and native API for Main Sequence Demo UE4SS mods"
  actions:
    - { theme: brand, text: Players guide, link: /players/getting-started }
    - { theme: alt, text: Mod authors quickstart, link: /mod-authors/quickstart }
    - { theme: alt, text: API index, link: /mod-authors/api-index }
features:
  - { title: Players guide, details: "MSCore is a helper for mods. You need it only when a mod asks for it.", link: /players }
  - { title: Lua API, details: "Safe wrappers around the game's objects, UI helpers, a 250 ms tick loop, ship and dock lookups, command helpers for mods.", link: /mod-authors/lua-api }
  - { title: Native C API, details: "Sends ship commands, orders, warp and filter commands. Exports a C API for other native mods.", link: /mod-authors/native-api }
  - { title: Developer tools, details: "Everything on this page is for mod developers testing against a live game.", link: /mod-authors/developer-tools }
---

**Search the docs:** press `/` or use the search box at the top of the page.

## The three parts

| # | Part | File | What it does |
|---|---|---|---|
| 1 | Mod manager | `MSCoreManager.exe` | Installs MSCore and UE4SS, adds mods from GitHub, checks for updates, rolls back and removes mods. |
| 2 | Lua helpers | `mscore.lua` | Safe wrappers around the game's objects, UI helpers, a 250 ms tick loop, ship and dock lookups, command helpers for mods. |
| 3 | Native part | `MSCore.dll` (C++) | Sends ship commands, orders, warp and filter commands. Exports a C API for other native mods. |

Current version: **0.10.0** (Lua API 3, native API 33; separate counters). Every function and export: [API index](/mod-authors/api-index.md).

## Quick links

| Area | Start here | Also see |
|---|---|---|
| Players | [Getting started](/players/getting-started.md) | [Safety](/players/safety.md), [Troubleshooting](/players/troubleshooting.md) |
| Mod authors | [Quickstart](/mod-authors/quickstart.md) | [Mod authors overview](/mod-authors.md) |
| API (Lua) | [Lua API](/mod-authors/lua-api.md) | [Quick reference](/quick-reference.md) |
| API (native) | [Native C API](/mod-authors/native-api.md) | [Glossary](/glossary.md) |
| Publishing | [Publishing a mod](/mod-authors/publishing.md) | [Release checklist](/mod-authors/publishing.md#release-checklist) |
| History | [Changelog](/changelog.md) | |

## Downloads are binaries only

The GitHub releases contain compiled files only: `MSCoreManager.exe`, the MSCore zip, the UE4SS zip and `manifest.txt`. No source code is published in the releases.

## Status markers

Some parts were built and tested only offline. Those parts are marked with a warning on each page:

::: warning
**Not verified in game:** the code exists and was checked outside the game. It does not mean the feature is broken.
:::

## Requirements

- Main Sequence Demo (Steam install).
- Windows.
- Internet access for the manager and for update checks (GitHub only).