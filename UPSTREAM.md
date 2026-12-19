# Upstream provenance

Luaua is forked from the official Luau `0.751` release.

- Upstream repository: <https://github.com/luau-lang/luau.git>
- Upstream tag: `0.751`
- Upstream commit: `658989e5a686c2983fc47bbf28c20a4733aef232`
- Luaua development branch: `luaua-zero-base`

The fork intentionally changes every Lua-visible sequence position to be
zero-based and every positional start/end range to use `[start, end)`
semantics. It is therefore source- and bytecode-incompatible with upstream
Luau. Existing Luau licensing and attribution are retained.
