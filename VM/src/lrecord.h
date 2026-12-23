// This file is part of the Luau programming language and is licensed under MIT License; see LICENSE.txt for details
// Native packed arrays and zero-based row references share one GC object.
#pragma once
#include "lstate.h"
#include "ldebug.h"
#if LUA_VECTOR_DOUBLE
#include "lgc.h"
#include "lvector.h"
#endif
#include <string.h>
#include <limits>

constexpr int kRecordBase = 0;

LUAI_FUNC int luaRecord_find(lua_State* L, const LuauRecord* r, const TString* name);

inline void luaRecord_index(lua_State* L, TValue* dst, const TValue* array, double index)
{
    index -= kRecordBase;
    LuauRecord* r = recordvalue(array);
    if (array->extra[0] != -1 || !(index >= 0 && index < r->count) || index != int(index))
        luaG_runerror(L, "record index out of bounds");
    *dst = *array;
    dst->extra[0] = int(index);
}

// Cache the descriptor ordinal in GETTABLEKS/SETTABLEKS, never an address.
// A different layout at the same call site is guarded by field name.
inline int luaRecord_slot(lua_State* L, const TValue* row, const TString* name, unsigned prediction)
{
    LuauRecord* r = recordvalue(row);
    if (unsigned(row->extra[0]) >= r->count)
        luaG_runerror(L, "expected a record row");
    if (prediction < r->fields && r->field[prediction].name == name)
        return int(prediction);
    return luaRecord_find(L, r, name);
}

inline unsigned char* luaRecord_address(const TValue* row, const RecordField& f)
{
    LuauRecord* r = recordvalue(row);
    return r->data + f.offset + unsigned(row->extra[0]) * r->stride;
}

template<typename T>
inline double luaRecord_load(const unsigned char* src)
{
    T v;
    memcpy(&v, src, sizeof(v));
    return double(v);
}

template<typename T>
inline void luaRecord_store(lua_State* L, unsigned char* dst, double n)
{
    if (std::numeric_limits<T>::is_integer)
    {
        if (!(n >= (std::numeric_limits<T>::min)() && n <= (std::numeric_limits<T>::max)()) || n != T(n))
            luaG_runerror(L, "expected an integer in range");
    }
    T v = T(n);
    memcpy(dst, &v, sizeof(v));
}

inline void luaRecord_read(lua_State* L, TValue* dst, const TValue* row, unsigned slot)
{
    const RecordField& f = recordvalue(row)->field[slot];
    const unsigned char* src = luaRecord_address(row, f);
    switch (f.type)
    {
    case Luau::RecordFormat::Vec3:
    {
        float v[3];
        memcpy(v, src, sizeof(v));
        setvvalue(L, dst, v[0], v[1], v[2], 0);
        return;
    }
    case Luau::RecordFormat::Bool:
        setbvalue(dst, *src != 0);
        return;
    case Luau::RecordFormat::I8:
        setnvalue(dst, luaRecord_load<int8_t>(src));
        return;
    case Luau::RecordFormat::U8:
        setnvalue(dst, luaRecord_load<uint8_t>(src));
        return;
    case Luau::RecordFormat::I16:
        setnvalue(dst, luaRecord_load<int16_t>(src));
        return;
    case Luau::RecordFormat::U16:
        setnvalue(dst, luaRecord_load<uint16_t>(src));
        return;
    case Luau::RecordFormat::I32:
        setnvalue(dst, luaRecord_load<int32_t>(src));
        return;
    case Luau::RecordFormat::U32:
        setnvalue(dst, luaRecord_load<uint32_t>(src));
        return;
    case Luau::RecordFormat::F32:
        setnvalue(dst, luaRecord_load<float>(src));
        return;
    case Luau::RecordFormat::F64:
        setnvalue(dst, luaRecord_load<double>(src));
        return;
    }
}

inline void luaRecord_write(lua_State* L, const TValue* row, unsigned slot, const TValue* src)
{
    const RecordField& f = recordvalue(row)->field[slot];
    unsigned char* dst = luaRecord_address(row, f);
    if (f.type == Luau::RecordFormat::Vec3)
    {
        if (!ttisvector(src))
            luaG_runerror(L, "expected vector");
        const auto* v = vvalue(src);
        float packed[] = {float(v[0]), float(v[1]), float(v[2])};
        memcpy(dst, packed, sizeof(packed));
        return;
    }
    if (f.type == Luau::RecordFormat::Bool)
    {
        if (!ttisboolean(src))
            luaG_runerror(L, "expected boolean");
        *dst = uint8_t(bvalue(src));
        return;
    }
    if (!ttisnumber(src))
        luaG_runerror(L, "expected number");
    switch (f.type)
    {
    case Luau::RecordFormat::I8:
        return luaRecord_store<int8_t>(L, dst, nvalue(src));
    case Luau::RecordFormat::U8:
        return luaRecord_store<uint8_t>(L, dst, nvalue(src));
    case Luau::RecordFormat::I16:
        return luaRecord_store<int16_t>(L, dst, nvalue(src));
    case Luau::RecordFormat::U16:
        return luaRecord_store<uint16_t>(L, dst, nvalue(src));
    case Luau::RecordFormat::I32:
        return luaRecord_store<int32_t>(L, dst, nvalue(src));
    case Luau::RecordFormat::U32:
        return luaRecord_store<uint32_t>(L, dst, nvalue(src));
    case Luau::RecordFormat::F32:
        return luaRecord_store<float>(L, dst, nvalue(src));
    case Luau::RecordFormat::F64:
        return luaRecord_store<double>(L, dst, nvalue(src));
    default:
        LUAU_ASSERT(false);
    }
}
