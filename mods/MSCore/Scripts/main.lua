-- MSCore mod entry. Arms the map-pin hook and runs the selfcheck once ~8 s after a world loads.
local MSCore = require("mscore")
local selfcheck = require("selfcheck")
local ticks, id = 0, nil
-- DevEval (dev only, gated by Mods/MSCore/deveval_on.txt): a failure here never breaks MSCore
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
-- input capture probe (no-op unless Mods/MSCore/strafe_probe_on.txt exists): arms its hook / polls, prints the rate line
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
print("[MSCore] loaded v" .. MSCore.version .. " api " .. MSCore.api .. ", selfcheck runs ~8 s after a world is loaded\n")
