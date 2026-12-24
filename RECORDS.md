# Packed record arrays

This branch is the development version of the record experiment. It follows Luaua's zero-based indexing and half-open loops. The interpreter, type checker and native compiler use existing Luaua syntax and bytecode.

```luau
--!strict
local Particle = record.define({
  {"position", "vec3f"}, {"health", "f32"},
  {"velocity", "vec3f"}, {"id", "u32"},
})
local particles = Particle.create(10000)
particles[0].velocity = vector.create(2, 0, 0)
for i = 0, #particles do
  local p = particles[i]
  p.position += p.velocity * 0.5
end
assert(particles[0].position.x == 1)
```

## Run the example

Save the snippet as `particles.luau`. From the repository root in a C++ developer shell with CMake and Ninja, run

```sh
cmake -S . -B build/records -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/records --target Luau.Repl.CLI Luau.Analyze.CLI Luau.Conformance
build/records/luau-analyze --fflags=DebugLuauRecords=true particles.luau
build/records/luau --fflags=DebugLuauRecords=true particles.luau
build/records/luau --fflags=DebugLuauRecords=true --codegen-cold -O2 particles.luau
build/records/Luau.Conformance --test-case=RecordArrays -O2
build/records/Luau.Conformance --test-case=RecordArrays --codegen -O2
```

The conformance case enables records for its own scope. It checks the script and then inspects the same populated array through the C API. No graphics stack or external patch is required.

## Contract

- `record.define(fields)` snapshots a dense list of 1–64 name and format pairs and returns a read-only factory. Names are distinct nonempty strings without embedded NUL. The VM validates the schema even when the caller is untyped.
- `factory.create(count)` allocates zeroed, fixed-length storage. The count must be an integer-valued number and the payload can occupy at most 1 GiB. Zero rows are valid. Each array shares the immutable schema.
- `#array` returns the row count. Indexing creates an allocation-free reference. Assigning a row to a variable aliases its storage. Row identity includes both array and index, including when used as a table key. Holding a row keeps the entire array alive.
- Assign individual fields by name or string key. Whole-row assignment, out-of-bounds access and invalid writes raise errors. The new type solver infers fields for direct literal schemas. Dynamic definitions fall back to permissive row types. The checker approximates rows as structural tables and cannot prove numeric ranges or bounds. The VM enforces those checks.

| Format | Bytes | Alignment | Script value |
| --- | ---: | ---: | --- |
| i8, u8 | 1 | 1 | Number in signed or unsigned range |
| i16, u16 | 2 | 2 | Number in signed or unsigned range |
| i32, u32 | 4 | 4 | Number in signed or unsigned range |
| f32, f64 | 4, 8 | 4, 8 | Number rounded to storage precision |
| bool | 1 | 1 | Boolean |
| vec2f, vec2i, vec2u | 8 | 8 | View with x, y |
| vec3f | 12 | 16 | Built-in vector value with three f32 lanes |
| vec3i, vec3u | 12 | 16 | View with x, y, z |
| vec4f, vec4i, vec4u | 16 | 16 | View with x, y, z, w |

Integer storage rejects fractions and overflow. The array starts on a 16-byte boundary. Each field starts at the next aligned offset in declaration order. Round the stride up to the largest field alignment. The example uses offsets 0, 12, 16 and 28 with stride 32. Storage uses host byte order. Verify the consumer's alignment and format rules before sharing bytes.

## Record reflection

Pass the factory returned by `record.define` to inspect the layout before allocating an array. All measurements are in bytes. For the `Particle` factory above, the following checks hold.

```luau
assert(record.sizeof(Particle) == 32)
assert(record.alignof(Particle) == 16)
assert(record.offsetof(Particle, "velocity") == 16)

local fields = record.fields(Particle)
for i, field in fields do
  print(i, field.name, field.type, field.offset, field.size, field.align)
end
```

| Index | Name | Type | Offset | Size | Alignment |
| ---: | --- | --- | ---: | ---: | ---: |
| 0 | position | vec3f | 0 | 12 | 16 |
| 1 | health | f32 | 12 | 4 | 4 |
| 2 | velocity | vec3f | 16 | 12 | 16 |
| 3 | id | u32 | 28 | 4 | 4 |

`record.sizeof` returns one row's stride, including tail padding. `record.alignof` returns the largest field alignment. `record.offsetof` requires an exact, case-sensitive field name and raises an error for unknown names.

`record.fields` returns a fresh frozen list of frozen descriptors in declaration order, starting at index zero. Each field's `size` excludes padding. Cache this list when reusing it. The VM reads the immutable schema captured by the factory. Reflection accepts factories only and exposes no payload addresses.

## Vector fields

The suffixes `f`, `i` and `u` select f32, i32 and u32 lanes. A vector counts as one field, including on a three-lane build. The VM inserts alignment gaps and tail padding. A scalar can immediately follow any three-lane field at byte 12.

```luau
local Sprite = record.define({{"uv", "vec2f"}, {"tint", "vec4f"}, {"ids", "vec2u"}})
local sprites = Sprite.create(2)
local first = sprites[0]
first.tint = {x = 1, y = 0.5, z = 0, w = 1}
local color = first.tint
color.w *= 0.5
first.ids.y = 4294967295
sprites[1].tint = color
assert(first.tint.w == 0.5 and first.ids.y == 4294967295)
```

`vec3f` retains its built-in vector arithmetic and value semantics. The other formats return allocation-free views into the array so four lanes and exact 32-bit integers work on the default VM. Read or update their named components individually. Arithmetic works on components. A view keeps the array alive and compares by array and field location.

Assigning a view to a field copies its lanes. The widths must match and the target's range checks apply. You can also assign a table with the required numeric components. The VM reads its raw fields and validates every component before modifying storage. The analyzer models a view by its named numeric properties. Table operations such as iteration and whole-vector arithmetic are outside the view API.

## Embedding and native compilation

Opening standard libraries registers `record` when `DebugLuauRecords` is enabled. Embedders can also open `luaopen_record` explicitly before sandboxing. Rebuild native clients against the branch headers. The VM adds a type tag and changes internal structures even with the library disabled.

Use [lua_torecordarray and lua_recordfield](VM/include/lua.h) to check count, stride, field names, formats and offsets. These views are borrowed and read-only. Root the array during use, exclude concurrent access and copy before asynchronous consumers can outlive it. Use `memcpy` for scalar reads. See the [embedding check](tests/Conformance.test.cpp) and [script](tests/conformance/records.luau).

The x64 backend guards the array, index and cached field before specializing common f32 and vec3f accesses. Other formats and misses use checked helpers. Set `DebugLuauRecordHelpersOnly=true` alongside the library flag to compare helper execution. This is the native compiler. A separate browser experiment specializes a single loop to Wasm.

## Porting boundary

Keep the VM and C API, analyzer support, native lowering and conformance commits separable. The implementation uses `kRecordBase` in [lrecord.h](VM/src/lrecord.h) for script indices, including schema lists and x64 normalization. A future upstream port would use one-based script positions, translate the example and conformance loops to inclusive bounds, and retain zero-based physical offsets and C ordinals. Recheck the target's tag space, allocator, compiler and solver interfaces. The feature has no dependency on an ECS, shader format or browser.
