-- mscore_nullcls: status + kill switch + log for the native design null-class guard (cpp/MSCore/msc_nullcls.hpp).
-- The guard itself is native (installed at MSCore start): when a saved design names a class that does not exist, the game reads [null+0x110]
-- and crashes as soon as the design is hovered in the build menu. The guard skips such an entry exactly like a class without default object.
local M = {}
local off

local function nat(name) local f = rawget(_G, name); return type(f) == "function" and f or nil end

-- "ok" | "off:<why>"
function M.caps()
    if off then return "off:" .. off end
    local f = nat("MSCoreNative_nullcls_guard_status")
    if not f then return "off:native too old" end
    local ok, s = pcall(f)
    s = ok and tostring(s) or "error"
    if s:find("^on ") then return "ok" end
    if s:find("^restore failed") then return "ok" end   -- guard still patched
    return "off:" .. s
end

-- "<status> blocked=<n> by=<rva>:<n>,..." or nil
function M.status()
    local f = nat("MSCoreNative_nullcls_guard_status")
    if not f then return nil end
    local ok, s = pcall(f)
    return ok and tostring(s) or nil
end

-- kill switch: original game bytes back at every site (the null crash returns). Reports the truth: stays "on" when the native restore failed.
function M.disable(why)
    why = tostring(why or "disabled")
    local f = nat("MSCoreNative_nullcls_guard")
    if not f then
        off = "native missing"
        print("[MSCore] COMPAT CAPS nullcls_guard=off:" .. off .. " (runtime)\n")
        return false
    end
    local ok, s = pcall(f, false)
    s = ok and tostring(s) or ("error: " .. tostring(s))
    if ok and s:find("^off") then
        off = why
        print("[MSCore] COMPAT CAPS nullcls_guard=off:" .. off .. " (runtime)\n")
        return true
    end
    print("[MSCore] COMPAT nullcls_guard disable FAILED, guard still on: " .. s .. "\n")
    return false
end

-- logs when the guard skipped a null class: the first hit of every site, then at total counts 2,4,8,... (always the real counts)
local last, nextLog, seen = 0, 2, {}
local function poll()
    local s = M.status()
    local n = s and tonumber(s:match("blocked=(%d+)"))
    if not n or n == last then return end
    last = n
    local by = s:match("by=(%S+)") or ""
    local fresh = false
    for site in by:gmatch("(0x%x+):%d+") do
        if not seen[site] then seen[site] = true; fresh = true end
    end
    if fresh or n >= nextLog then
        nextLog = math.max(nextLog * 2, n + 1)
        print("[MSCore] NULLCLS GUARD a design has a class that does not exist (n=" .. n .. " sites " .. by ..
              "): skipped it instead of crashing. Fix or delete the design in Saved/SaveGames/Designs\n")
    end
end

function M.install(MSCore)
    MSCore.nullcls = M
    if MSCore.events and MSCore.events.on then
        local ticks = 0
        MSCore.events.on("tick", function() ticks = ticks + 1; if ticks % 8 == 0 then pcall(poll) end end)
    end
end

return M
