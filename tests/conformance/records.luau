--!nolint
-- Run in the standard conformance harness with DebugLuauRecords enabled.
local function rejects(f)
  assert(not pcall(f))
end

local fields = {
  {"position", "vec3f"}, {"health", "f32"},
  {"velocity", "vec3f"}, {"id", "u32"},
}
local Entity = record.define(fields)
fields[1][0] = "renamed"
rejects(function() Entity.create = nil end)
local a = Entity.create(10000)
assert(#a == 10000 and #Entity.create(0) == 0)
assert(a[0].position == vector.zero and a[0].health == 0)
local function heal(e)
  e.health += 10
  return e.health
end
local function update(rows, dt)
  for i = 0, #rows do
    local e = rows[i]
    e.position += e.velocity * dt
  end
end
local e = a[9999]
e.id = 4294967295
e.velocity = vector.create(4, 5, 6)
update(a, 0.5)
assert(e.position == vector.create(2, 2.5, 3) and e.id == 4294967295)

local key = "health"
e[key] = 0.1
assert(e[key] == 0.10000000149011612)
e.health = 0
local b = record.define({{"health", "i16"}}).create(1)
for i = 0, 100 do
  assert(heal(a[0]) == (i+1)*10 and heal(b[0]) == (i+1)*10)
  assert(heal({health = 1}) == 11)
end
assert(heal(e) == 10)
assert(a[0] ~= e and a[0] == a[0] and a[0] ~= a and rawequal(a[9999], e))
local t = {[a]=0, [a[0]]=1, [e]=2}
for i = 1, 500 do t[a[i]] = i+10 end
assert(t[a]==0 and t[a[0]]==1 and t[e]==2 and table.find({a[0], e}, e)==1)

local function invalid(i) return a[i] end
for _, i in {-1, 0.5, 10000, math.huge, 0/0, "0", true} do
  rejects(function() return invalid(i) end)
  if i ~= 10000 then rejects(function() Entity.create(i) end) end
end
rejects(function() Entity.create(1e9) end)
rejects(function() a[0] = e end)
rejects(function() return #e end)
rejects(function() return e[0] end)
rejects(function() return a.health end)
rejects(function() return e.bad end)
rejects(function() e.bad = 0 end)
rejects(function() e.id = 4294967296 end)
rejects(function() e.health = "2" end)
rejects(function() e.position = 3 end)
rejects(function() record.define({}) end)
rejects(function() record.define({{"x", "f32"}, {"x", "f32"}}) end)
rejects(function() record.define({{"x", "u64"}}) end)
rejects(function() record.define({{"x", "i8"}, [3]={"y", "i8"}}) end)
rejects(function() record.define({{"x", "u8", true}}) end)

local row = record.define({
  {"a", "i8"}, {"b", "u8"}, {"c", "i16"}, {"d", "u16"}, {"e", "i32"}, {"f", "u32"},
  {"g", "bool"}, {"h", "f64"}
}).create(1)[0]
for i, name in {"a", "b", "c", "d", "e", "f"} do
  local bits = 8 * 2 ^ math.floor(i/2)
  local hi = 2 ^ (bits - 1 + i%2)
  local lo = if i%2 == 0 then -hi else 0
  row[name] = hi-1
  assert(row[name] == hi-1)
  row[name] = lo
  for _, v in {lo-1, hi, 0.25, math.huge, 0/0, "0"} do
    rejects(function() row[name] = v end)
  end
  assert(row[name] == lo)
end
assert(row.g == false)
row.g = true
rejects(function() row.g = 0 end)
row.h = math.pi

local function escape()
  local name = "field"..tostring(os.clock())
  local r = record.define({{name, "u32"}}).create(3)[2]
  r[name] = 72
  return r, name
end
local held, name = escape()
for i = 0, 50 do Entity.create(500) end
collectgarbage("collect")
assert(held[name] == 72 and row.g and row.h == math.pi)

-- Keep both the ordinal and the name constant while the storage type changes.
local function exchange(x, value)
  local before = x.value
  x.value = value
  return before, x.value
end
local numbers = record.define({{"value", "f32"}}).create(1)
local vectors = record.define({{"value", "vec3f"}, {"tail", "u32"}}).create(1)
local small = record.define({{"value", "u8"}}).create(1)
vectors[0].tail = 4294967295
for i = 0, 100 do
  local p = vector.create(i, 1, 2)
  local _, v = exchange(vectors[0], p)
  local _, n = exchange(numbers[0], i+0.5)
  local _, u = exchange(small[0], i)
  assert(v == p and n == i+0.5 and u == i)
end
rejects(function() exchange(vectors[0], 1) end)
rejects(function() exchange(numbers[0], vector.zero) end)
assert(vectors[0].tail == 4294967295 and numbers[0].value == 99.5)

-- Exercise next() after the collector has cleared deleted keys. Rows in
-- different slots can have the same owner and the same hash bucket.
local visited, indexed = {}, {}
for i = 0, 16 do indexed[a[i * 32]] = i end
local cursor = nil
for i = 0, 16 do
  cursor = next(indexed, cursor)
  assert(cursor and not visited[cursor])
  visited[cursor] = true
  indexed[cursor] = nil
  collectgarbage("collect")
end
assert(next(indexed, cursor) == nil)

-- Expose a populated array to the embedding check.
recordArray = a
return "OK"
