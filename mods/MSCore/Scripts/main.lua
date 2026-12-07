-- MSCore mod entry. Arms the map-pin hook and runs the selfcheck once ~8 s after a world loads.
local MSCore = require("mscore")
local selfcheck = require("selfcheck")
local ticks, id = 0, nil
-- DevEval (dev only, gated by config.json dev.eval, fallback Mods/MSCore/deveval_on.txt): a failure here never breaks MSCore
local okDE, DevEval = pcall(require, "deveval")
if okDE and type(DevEval) == "table" then
    local okI, eI = pcall(DevEval.init, MSCore)
    if not okI then print("[MSCore] DevEval init failed: " .. tostring(eI)) DevEval = nil end
else
    print("[MSCore] DevEval not loaded: " .. tostring(DevEval)) DevEval = nil
end
MSCore.deveval = DevEval
if DevEval then MSCore.events.on("tick", DevEval.tick) end   -- own tick subscription: the main one is removed after the selfcheck
local pinHooked = false
id = MSCore.events.on("tick", function()
    local R, S = MSCore.resolve, MSCore.safe
    if not (S.live(table.unpack(R.controller)) and S.live(table.unpack(R.player))) then ticks = 0 return end
    -- map pin hook: retried every tick until the controller and MapPinInputCommand class exist. Needs the DLL, hence the guard.
    if not pinHooked and MSCore.native then pinHooked = MSCore.native.pin_ensure() end
    ticks = ticks + 1
    if ticks >= 32 then   -- ~8 s in a world, then run once
        MSCore.events.off(id)
        selfcheck.run(MSCore)
    end
end)
-- input capture probe (no-op unless config.json dev.strafe_probe is true, fallback Mods/MSCore/strafe_probe_on.txt): arms its hook / polls, prints the rate line
MSCore.events.on("tick", function() if MSCore.native and MSCore.native.capture_tick then MSCore.native.capture_tick() end end)
-- memwatch (msc_memwatch.hpp): native decides when a GC is due, Lua runs it
MSCore.events.on("tick", function()
  local n = MSCore.native
  if not (n and n.memwatch_tick) then return end
  local R, S = MSCore.resolve, MSCore.safe
  local ready = S.live(table.unpack(R.controller)) and S.live(table.unpack(R.player))
  local act = n.memwatch_tick(collectgarbage("count"), ready and 1 or 0)
  if act ~= 1 then return end
  collectgarbage("collect")
  local how = 0
  local okk, kl = pcall(StaticFindObject, "/Script/Engine.Default__KismetSystemLibrary")
  if okk and kl and kl:IsValid() then
    if pcall(function() kl:CollectGarbage() end) then how = 1
    else local pc = FindFirstOf("PlayerController")
      if pc and pcall(function() kl:ExecuteConsoleCommand(pc, "obj gc", pc) end) then how = 2 end end
  end
  n.memwatch_gc_done(collectgarbage("count"), how)
end)
-- ghost-dock self-heal (msc_ghostdock.hpp): runs here on the game thread; native throttles to 5 s and resets when the world is not ready
MSCore.events.on("tick", function()
  local n = MSCore.native
  if not (n and n.ghost_tick) then return end
  local R, S = MSCore.resolve, MSCore.safe
  n.ghost_tick((S.live(table.unpack(R.controller)) and S.live(table.unpack(R.player))) and 1 or 0)
end)
-- memfix: Niagara CPU particle buffers were 19 GB of the heap (366 x ~52 MB, memprof run 2026-12-03). Cap particles per emitter once per world.
-- Engine cvars only, no game names. Opt-out: config.json modules.memfix=false (fallback Mods/MSCore/memfix_off.txt). Logs the live NiagaraComponent count so memprof can be compared.
local memfixDone, memfixTicks = false, 0
local MEMFIX_CAP = 65536   -- engine default 1,000,000; raise here if effects look cut off
MSCore.events.on("tick", function()
  if memfixDone then return end
  local R, S = MSCore.resolve, MSCore.safe
  if not (S.live(table.unpack(R.controller)) and S.live(table.unpack(R.player))) then memfixTicks = 0 return end
  memfixTicks = memfixTicks + 1
  if memfixTicks < 8 then return end
  memfixDone = true
  local off
  if type(MSCoreNative_option) == "function" then local ok, v = pcall(MSCoreNative_option, "modules.memfix") off = (v ~= true)
  else local f = io.open(debug.getinfo(1, "S").source:sub(2):gsub("\\", "/"):gsub("Scripts/[^/]*$", "") .. "memfix_off.txt", "rb") if f then f:close() off = true end end
  if off then print("[MSCore] memfix SKIP off (config.json modules.memfix=false or memfix_off.txt)\n") return end
  local okk, kl = pcall(StaticFindObject, "/Script/Engine.Default__KismetSystemLibrary")
  local pc = FindFirstOf("PlayerController")
  if not (okk and kl and kl:IsValid() and pc) then print("[MSCore] memfix FAIL no KismetSystemLibrary/PlayerController\n") return end
  local ok = pcall(function() kl:ExecuteConsoleCommand(pc, "fx.MaxNiagaraCPUParticlesPerEmitter " .. MEMFIX_CAP, pc) end)
  local okc, comps = pcall(FindAllOf, "NiagaraComponent")
  print(("[MSCore] memfix cap=%d applied=%s niagara_components=%s\n"):format(MEMFIX_CAP, tostring(ok), okc and comps and tostring(#comps) or "?"))
end)
print("[MSCore] loaded v" .. MSCore.version .. " api " .. MSCore.api .. ", selfcheck runs ~8 s after a world is loaded\n")
