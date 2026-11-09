# Upstream provenance

Luaua is forked from the official Luau `0.746` release.

- Upstream repository: <https://github.com/luau-lang/luau.git>
- Upstream tag: `0.746`
- Upstream commit: `12a6ba75883272c79b66b59815efef4c574196f6`
- Luaua development branch: `luaua-zero-base`

The fork intentionally changes every Lua-visible sequence position to be
zero-based and every positional start/end range to use `[start, end)`
semantics. It is therefore source- and bytecode-incompatible with upstream
Luau. Existing Luau licensing and attribution are retained.
