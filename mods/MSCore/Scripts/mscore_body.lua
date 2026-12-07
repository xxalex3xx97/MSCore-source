-- mscore_body: dev-only. Teleports the REAL body (DMSCharacter) to the spectator camera position.
-- Station-relative formula (probe 2026-12-07, error 0.01 uu):
--   actor_cm = (Chunk*2048 + station.Location + Rotate(station.Quat, LocalLocation)) * 100
-- API: M.teleport_body_to_camera() -> true, dist_m | nil, "off:<why>" | nil, "refused:<why>"
--      M.world_to_local(cam_uu, chunk, loc, quat), M.local_to_world(chunk, loc, quat, ll)  (pure math)
--      M.selftest() -> allok, detail  (read-only; never calls SetCharacterLocation)
--      M.install(MSCore) -> MSCore.body = M. M.caps() -> 'ok' | 'off:<why>'; M.disable(why) kill switch (runtime)
-- Gate: MSCoreNative_option(C.body.gate_key) must return true (config dev.eval). Co-op refused.
-- Every game call goes through pcall; a throw disables the module.

local M = {}
local state = {}
local okC, C = pcall(require, "mscore_contract")
local CB = okC and C.body
if not CB then state.off = "contract missing" end
function M.disable(why)
  if state.off then return end
  state.off = tostring(why or "disabled"); print("[MSCore] COMPAT CAPS body_teleport=off:" .. state.off .. " (runtime)\n")
end
local function gd(tag, f)
  return function(...)
    if state.off then return nil, "off:" .. state.off end
    local r = table.pack(pcall(f, ...))
    if not r[1] then M.disable("error in " .. tag .. ": " .. tostring(r[2])); return nil, "off:" .. state.off end
    return table.unpack(r, 2, r.n)
  end
end
local function valid(o)
    if type(o) ~= "userdata" and type(o) ~= "table" then return false end
    local s, v = pcall(function() return o:IsValid() end)
    return s and v == true
end
local function rd(o, k) local s, v = pcall(function() return o[k] end) if s then return v end return nil end
-- PNum struct (.Value = raw 16.16 int32) or plain raw number -> float
local function pnum(v)
  if type(v) == "userdata" or type(v) == "table" then v = rd(v, "Value") end
  return type(v) == "number" and v / 65536 or nil
end
local function find_ctrl() local s, c = pcall(FindFirstOf, C.controller_class) if s and valid(c) then return c end return nil end
local function find_body() local s, all = pcall(FindAllOf, CB.character) if not (s and type(all)=="table" and #all==1 and valid(all[1])) then return nil end return all[1] end
local function station_of(env) local s, st = pcall(function() return env:GetOuter() end) if s and valid(st) then return st end return nil end
-- station object -> { loc={x,y,z} metres, quat={x,y,z,w}, chunk={x,y,z} ints } | nil, why
local function read_station(st)
  local loc, quat, ch = rd(st, CB.station_loc), rd(st, CB.station_quat), rd(st, CB.station_chunk)
  if not (loc and quat and ch) then return nil, "station fields missing" end
  local L = { x = pnum(rd(loc, "X")), y = pnum(rd(loc, "Y")), z = pnum(rd(loc, "Z")) }
  local Q = { x = pnum(rd(quat, "x")), y = pnum(rd(quat, "y")), z = pnum(rd(quat, "z")), w = pnum(rd(quat, "w")) }
  local K = { x = rd(ch, "X"), y = rd(ch, "Y"), z = rd(ch, "Z") }
  if not (L.x and L.y and L.z and Q.x and Q.y and Q.z and Q.w) or type(K.x) ~= "number" or type(K.y) ~= "number" or type(K.z) ~= "number" then
    return nil, "station fields unreadable"
  end
  return { loc = L, quat = Q, chunk = K }
end

-- rotate vector v by unit quaternion q {x,y,z,w}
local function rot(q, v)
  local tx = 2*(q.y*v.z - q.z*v.y); local ty = 2*(q.z*v.x - q.x*v.z); local tz = 2*(q.x*v.y - q.y*v.x)
  return { x = v.x + q.w*tx + (q.y*tz - q.z*ty), y = v.y + q.w*ty + (q.z*tx - q.x*tz), z = v.z + q.w*tz + (q.x*ty - q.y*tx) }
end
-- cam_uu cm, chunk ints, loc metres, quat {x,y,z,w} -> local metres
function M.world_to_local(cam_uu, chunk, loc, quat)
  local d = { x = cam_uu.x/100 - chunk.x*2048 - loc.x, y = cam_uu.y/100 - chunk.y*2048 - loc.y, z = cam_uu.z/100 - chunk.z*2048 - loc.z }
  return rot({ x = -quat.x, y = -quat.y, z = -quat.z, w = quat.w }, d)
end
-- chunk, loc metres, quat, local metres -> world cm
function M.local_to_world(chunk, loc, quat, ll)
  local r = rot(quat, ll)
  return { x = (chunk.x*2048 + loc.x + r.x)*100, y = (chunk.y*2048 + loc.y + r.y)*100, z = (chunk.z*2048 + loc.z + r.z)*100 }
end

local function teleport()
  local f = rawget(_G, "MSCoreNative_option")
  if type(f) ~= "function" then return nil, "off:dev.eval false" end
  local gok, gv = pcall(f, CB.gate_key)
  if not (gok and gv == true) then return nil, "off:dev.eval false" end
  local ctrl = find_ctrl()
  if not ctrl then return nil, "refused:no controller" end
  local cok, sp = pcall(function() return ctrl[CB.coop_fn](ctrl) end)
  if not cok then return nil, "refused:coop-check failed" end
  if sp ~= true then return nil, "refused:co-op" end
  local body = find_body()
  if not body then return nil, "refused:need exactly 1 body" end
  local pawn = rd(ctrl, CB.pawn_prop)
  if not valid(pawn) then return nil, "refused:no camera" end
  local env = rd(body, CB.env_prop)
  local st = valid(env) and station_of(env)
  if not st then return nil, "refused:no station env" end
  local S, why = read_station(st)
  if not S then return nil, "refused:" .. why end
  local cam = pawn[CB.cam_fn](pawn)
  local cx, cy, cz = rd(cam, "X"), rd(cam, "Y"), rd(cam, "Z")
  if type(cx) ~= "number" or type(cy) ~= "number" or type(cz) ~= "number" then return nil, "refused:no camera" end
  local old = body[CB.cam_fn](body)
  local ll = M.world_to_local({ x = cx, y = cy, z = cz }, S.chunk, S.loc, S.quat)
  local function raw(v) return math.floor(v*65536 + 0.5) end
  body[CB.set_fn](body, { X = { Value = raw(ll.x) }, Y = { Value = raw(ll.y) }, Z = { Value = raw(ll.z) } }, false)
  -- the move already happened: never throw here, a missing read gives distance 0
  local nok, new = pcall(function() return body[CB.cam_fn](body) end)
  local dist_m = 0
  local nx, ny, nz, ox, oy, oz = rd(new, "X"), rd(new, "Y"), rd(new, "Z"), rd(old, "X"), rd(old, "Y"), rd(old, "Z")
  if nok and type(nx) == "number" and type(ny) == "number" and type(nz) == "number" and type(ox) == "number" and type(oy) == "number" and type(oz) == "number" then
    local dx, dy, dz = nx - ox, ny - oy, nz - oz
    dist_m = math.sqrt(dx*dx + dy*dy + dz*dz) / 100
  end
  return true, math.floor(dist_m*10 + 0.5) / 10
end
M.teleport_body_to_camera = gd("teleport", teleport)

-- read-only: resolves controller, body, LocalEnv, its station and the station fields. Never moves the body.
function M.selftest()
  if state.off then return false, "off:" .. state.off end
  local ok, allok, detail = pcall(function()
    local parts, all = {}, true
    local function chk(name, v) parts[#parts+1] = name .. "=" .. (v and "ok" or "FAIL"); if not v then all = false end end
    local ctrl = find_ctrl(); chk("controller", ctrl ~= nil)
    chk("pawn", ctrl ~= nil and valid(rd(ctrl, CB.pawn_prop)))
    local body = find_body(); chk("body", body ~= nil)
    local env = body and rd(body, CB.env_prop)
    local envok = valid(env); chk("env", envok)
    local st = envok and station_of(env); chk("station", st ~= nil and st ~= false)
    local S = st and read_station(st); chk("station_fields", S ~= nil and S ~= false)
    return all, table.concat(parts, " ")
  end)
  if not ok then return false, "error: " .. tostring(allok) end
  return allok, detail
end

function M.caps() return state.off and ("off:" .. state.off) or "ok" end
function M.install(MSCore) MSCore.body = M end

return M
