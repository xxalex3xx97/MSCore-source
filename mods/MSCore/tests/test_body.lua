-- Plain Lua 5.4 tests for the body teleport module (math, gate, kill switch). No game. Run: lua test_body.lua (from any cwd)
local dir = (arg and arg[0] or ""):match("^(.*)[/\\]") or "."
package.path = dir .. "/../Scripts/?.lua;" .. package.path

local pass, fail = 0, 0
local function check(name, cond)
    if cond then
        pass = pass + 1
        print("PASS " .. name)
    else
        fail = fail + 1
        print("FAIL " .. name)
    end
end

-- ===== fake UE4SS globals: nothing resolves
FName = function(s) return s end
FindFirstOf = function() return nil end
FindAllOf = function() return {} end
StaticFindObject = function() return nil end

local M = require("mscore_body")

-- round trip local -> world -> local on random unit quaternions
math.randomseed(42)
local maxerr = 0
for _ = 1, 200 do
    local q = { x = math.random()*2-1, y = math.random()*2-1, z = math.random()*2-1, w = math.random()*2-1 }
    local n = math.sqrt(q.x^2 + q.y^2 + q.z^2 + q.w^2)
    q.x, q.y, q.z, q.w = q.x/n, q.y/n, q.z/n, q.w/n
    local chunk = { x = math.random(-10, 10), y = math.random(-10, 10), z = math.random(-10, 10) }
    local loc = { x = math.random()*2048-1024, y = math.random()*2048-1024, z = math.random()*2048-1024 }
    local ll = { x = math.random()*200-100, y = math.random()*200-100, z = math.random()*200-100 }
    local w = M.local_to_world(chunk, loc, q, ll)
    local back = M.world_to_local(w, chunk, loc, q)
    maxerr = math.max(maxerr, math.abs(back.x-ll.x), math.abs(back.y-ll.y), math.abs(back.z-ll.z))
end
check("round trip local->world->local within 1e-6", maxerr < 1e-6)

-- probe data (live 2026-12-07): predicted actor location must match the game within 1 cm
local P_loc = { x = 105.915, y = -357.592, z = 124.148 }
local P_quat = { x = 0.78671, y = -0.33109, z = -0.15633, w = 0.49699 }
local P_chunk = { x = -5, y = 395, z = 0 }
local got = M.local_to_world(P_chunk, P_loc, P_quat, { x = 16.1234, y = 2.6862, z = 0 })
local exp = { x = -1012326.66, y = 80859073.35, z = 12786.68 }
local d = math.sqrt((got.x-exp.x)^2 + (got.y-exp.y)^2 + (got.z-exp.z)^2)
print(("probe local_to_world = %.2f %.2f %.2f cm, dist to expected %.3f cm"):format(got.x, got.y, got.z, d))
check("probe local_to_world within 1 cm", d <= 1.0)

-- module with fakes: gate closed by default
local MS = {}
M.install(MS)
check("install sets MSCore.body", MS.body == M)
check("caps ok after install", M.caps() == "ok")
local sok = M.selftest()
check("selftest false without game", sok == false)
local r1, w1 = M.teleport_body_to_camera()
check("teleport off without dev.eval", r1 == nil and w1 == "off:dev.eval false")

-- refusal when body count != 1: gate open, fake controller (single player), FindAllOf returns 0 or 2 bodies
local CBt = require("mscore_contract").body
local fakeCtrl = { IsValid = function() return true end }
fakeCtrl[CBt.coop_fn] = function() return true end
MSCoreNative_option = function(k) return k == CBt.gate_key end
FindFirstOf = function(cls) if cls == require("mscore_contract").controller_class then return fakeCtrl end return nil end
FindAllOf = function() return {} end
local r3, w3 = M.teleport_body_to_camera()
check("teleport refused with 0 bodies", r3 == nil and w3 == "refused:need exactly 1 body")
local two = { { IsValid = function() return true end }, { IsValid = function() return true end } }
FindAllOf = function() return two end
local r4, w4 = M.teleport_body_to_camera()
check("teleport refused with 2 bodies", r4 == nil and w4 == "refused:need exactly 1 body")
MSCoreNative_option = nil

-- move succeeds, then the read-back of the new location is nil: still true, distance 0
local calls = 0
local movedBody = { IsValid = function() return true end }
movedBody.K2_GetActorLocation = function() calls = calls + 1; if calls == 1 then return { X = 0, Y = 0, Z = 0 } end return {} end
movedBody.SetCharacterLocation = function() end
local station = { IsValid = function() return true end, Location = { X = 0, Y = 0, Z = 0 }, Quat = { x = 0, y = 0, z = 0, w = 65536 }, ChunkLocation = { X = 0, Y = 0, Z = 0 } }
movedBody.LocalEnv = { IsValid = function() return true end, GetOuter = function() return station end }
local pawn = { IsValid = function() return true end, K2_GetActorLocation = function() return { X = 100, Y = 0, Z = 0 } end }
fakeCtrl.Pawn = pawn
MSCoreNative_option = function(k) return k == CBt.gate_key end
FindFirstOf = function(cls) if cls == require("mscore_contract").controller_class then return fakeCtrl end return nil end
FindAllOf = function() return { movedBody } end
local r5, w5 = M.teleport_body_to_camera()
check("teleport true after move with nil read-back", r5 == true and w5 == 0)
MSCoreNative_option = nil

-- kill switch
M.disable("x")
check("caps off after disable", M.caps() == "off:x")
local r2, w2 = M.teleport_body_to_camera()
check("teleport refused when off", r2 == nil and w2 == "off:x")

print(("RESULT %d pass, %d fail"):format(pass, fail))
os.exit(fail == 0 and 0 or 1)
