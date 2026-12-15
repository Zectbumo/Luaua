# Upstream provenance

Luaua is forked from the official Luau `0.750` release.

- Upstream repository: <https://github.com/luau-lang/luau.git>
- Upstream tag: `0.750`
- Upstream commit: `d87dca357ec377579c12e68651356f7d08fbedfb`
- Luaua development branch: `luaua-zero-base`

The fork intentionally changes every Lua-visible sequence position to be
zero-based and every positional start/end range to use `[start, end)`
semantics. It is therefore source- and bytecode-incompatible with upstream
Luau. Existing Luau licensing and attribution are retained.
