// This file is part of the Luau programming language and is licensed under MIT License; see LICENSE.txt for details
#include "lrecord.h"

#include "lapi.h"
#include "lbuffer.h"
#include "lgc.h"
#include "lmem.h"
#include "lstring.h"
#include "ltable.h"
#include "lualib.h"

static_assert(MAX_BUFFER_SIZE <= (1 << 30), "record view needs a signed offset plus sentinels");
static const char components[] = "xyzw";

int luaRecord_lane(lua_State* L, const TValue* view, const TString* name)
{
    unsigned lanes = Luau::getRecordFormat(luaRecord_viewType(view)).size / 4;
    if (name->len == 1)
        for (unsigned i = 0; i < lanes; ++i)
            if (getstr(name)[0] == components[i])
                return int(i);
    luaG_runerror(L, "unknown record vector component '%s'", getstr(name));
}

double luaRecord_readLane(const TValue* view, unsigned lane)
{
    const unsigned char* p = recordvalue(view)->data + luaRecord_viewOffset(view) + lane * 4;
    switch (Luau::getRecordFormat(luaRecord_viewType(view)).component)
    {
    case Luau::RecordFormat::F32:
        return luaRecord_load<float>(p);
    case Luau::RecordFormat::I32:
        return luaRecord_load<int32_t>(p);
    case Luau::RecordFormat::U32:
        return luaRecord_load<uint32_t>(p);
    default:
        LUAU_ASSERT(false);
        return 0;
    }
}

static void storelane(lua_State* L, unsigned char* dst, Luau::RecordFormat::Type component, double n)
{
    switch (component)
    {
    case Luau::RecordFormat::F32:
        return luaRecord_store<float>(L, dst, n);
    case Luau::RecordFormat::I32:
        return luaRecord_store<int32_t>(L, dst, n);
    case Luau::RecordFormat::U32:
        return luaRecord_store<uint32_t>(L, dst, n);
    default:
        LUAU_ASSERT(false);
    }
}

void luaRecord_writeLane(lua_State* L, const TValue* view, unsigned lane, const TValue* src)
{
    if (!ttisnumber(src))
        luaG_runerror(L, "expected numeric vector component");
    unsigned char* p = recordvalue(view)->data + luaRecord_viewOffset(view) + lane * 4;
    storelane(L, p, Luau::getRecordFormat(luaRecord_viewType(view)).component, nvalue(src));
}

void luaRecord_writeVector(lua_State* L, unsigned char* dst, Luau::RecordFormat::Type type, const TValue* src)
{
    const Luau::RecordFormat& fmt = Luau::getRecordFormat(type);
    bool view = ttisrecord(src) && src->extra[0] <= kRecordView;
    if (view && luaRecord_viewType(src) == type)
    {
        // A same-format copy preserves float bits and allows self-assignment.
        memmove(dst, recordvalue(src)->data + luaRecord_viewOffset(src), fmt.size);
        return;
    }
    if (view && Luau::getRecordFormat(luaRecord_viewType(src)).size != fmt.size)
        luaG_runerror(L, "record vector widths differ");
    if (!view && !ttistable(src))
        luaG_runerror(L, "expected vector components");

    // Stage the whole assignment so a bad final lane cannot partially
    // overwrite a row. Raw table reads never invoke script metamethods.
    unsigned char packed[16];
    for (unsigned lane = 0; lane < fmt.size / 4; ++lane)
    {
        double n;
        if (view)
            n = luaRecord_readLane(src, lane);
        else
        {
            const TValue* v = luaH_getstr(hvalue(src), luaS_newlstr(L, components + lane, 1));
            if (!ttisnumber(v))
                luaG_runerror(L, "expected numeric vector component '%c'", components[lane]);
            n = nvalue(v);
        }
        storelane(L, packed + lane * 4, fmt.component, n);
    }
    memcpy(dst, packed, fmt.size);
}

int luaRecord_find(lua_State* L, const LuauRecord* r, const TString* name)
{
    for (unsigned i = 0; i < r->fields; ++i)
        if (r->field[i].name == name)
            return int(i);
    luaG_runerror(L, "unknown record field '%s'", getstr(name));
}

static unsigned roundupbytes(unsigned n, unsigned alignment)
{
    return (n + alignment - 1) & ~(alignment - 1);
}

// Length alone can hide holes and trailing dictionary entries.
static unsigned checklist(lua_State* L, int arg, unsigned limit)
{
    luaL_checktype(L, arg, LUA_TTABLE);
    unsigned n = 0;
    for (int it = 0; (it = lua_rawiter(L, arg, it)) >= 0;)
    {
        if (++n > limit)
            luaL_error(L, "too many record entries");
        lua_pop(L, 2);
    }
    return n;
}

static LuauRecord* newrecord(lua_State* L, unsigned bytes, int index)
{
    LuauRecord* r = luaM_newgco(L, LuauRecord, bytes, L->activememcat, LUA_TRECORD);
    luaC_init(L, r, LUA_TRECORD);
    r->bytes = bytes;
    TValue value = {};
    value.value.gc = obj2gco(r);
    value.tt = LUA_TRECORD;
    value.extra[0] = index;
    luaA_pushvalue(L, &value);
    return r;
}

static int create(lua_State* L)
{
    luaL_checktype(L, 1, LUA_TNUMBER);
    double n = lua_tonumber(L, 1);
    const TValue* upvalue = luaA_toobject(L, lua_upvalueindex(1));
    if (!upvalue || !ttisrecord(upvalue) || upvalue->extra[0] != -2)
        luaL_error(L, "invalid record factory");
    LuauRecord* schema = recordvalue(upvalue);
    if (!(n >= 0 && n <= MAX_BUFFER_SIZE / schema->stride) || n != unsigned(n))
        luaL_error(L, "invalid record count");

    luaC_checkGC(L);
    luaC_threadbarrier(L);
    unsigned size = unsigned(n) * schema->stride;
    LuauRecord* r = newrecord(L, sizeof(LuauRecord) + 15 + size, -1);
    r->count = unsigned(n);
    r->stride = schema->stride;
    r->fields = schema->fields;
    r->schema = schema;
    r->field = schema->field;
    r->data = reinterpret_cast<unsigned char*>((uintptr_t(r + 1) + 15) & ~uintptr_t(15));
    memset(r->data, 0, size);
    return 1;
}

static int define(lua_State* L)
{
    luaC_checkGC(L);
    luaC_threadbarrier(L);
    unsigned n = checklist(L, 1, Luau::kMaxRecordFields);
    if (!n)
        luaL_error(L, "empty record schema");

    // Root the schema before reading potentially weak input tables. Publish
    // only fully initialized fields to the collector, including on errors.
    LuauRecord* schema = newrecord(L, unsigned(sizeof(LuauRecord) + n * sizeof(RecordField)), -2);
    RecordField* fields = reinterpret_cast<RecordField*>(schema + 1);
    schema->fields = 0;
    schema->schema = NULL;
    schema->data = NULL;
    schema->count = 0;
    schema->field = fields;
    unsigned size = 0, alignment = 1;
    for (unsigned i = 0; i < n; ++i)
    {
        lua_rawgeti(L, 1, int(i) + kRecordBase);
        if (checklist(L, -1, 2) != 2)
            luaL_error(L, "expected record name and format");
        lua_rawgeti(L, -1, kRecordBase);
        lua_rawgeti(L, -2, kRecordBase + 1);
        luaL_checktype(L, -2, LUA_TSTRING);
        luaL_checktype(L, -1, LUA_TSTRING);
        TString* name = tsvalue(luaA_toobject(L, -2));
        if (!name->len || memchr(getstr(name), 0, name->len))
            luaL_error(L, "invalid record field name");
        for (unsigned j = 0; j < i; ++j)
            if (fields[j].name == name)
                luaL_error(L, "duplicate record field");
        TString* kind = tsvalue(luaA_toobject(L, -1));
        Luau::RecordFormat::Type type;
        if (!Luau::findRecordFormat(getstr(kind), kind->len, type))
            luaL_error(L, "unsupported record field type");
        const Luau::RecordFormat& fmt = Luau::getRecordFormat(type);
        size = roundupbytes(size, fmt.alignment);
        fields[i] = {name, type, size};
        schema->fields++;
        size += fmt.size;
        if (alignment < fmt.alignment)
            alignment = fmt.alignment;
        lua_pop(L, 3);
    }
    schema->stride = roundupbytes(size, alignment);
    lua_createtable(L, 0, 1);
    lua_pushvalue(L, -2);
    lua_pushcclosure(L, create, "record.create", 1);
    lua_setfield(L, -2, "create");
    lua_setreadonly(L, -1, true);
    return 1;
}

int luaopen_record(lua_State* L)
{
    static const luaL_Reg lib[] = {{"define", define}, {NULL, NULL}};
    luaL_register(L, LUA_RECORDLIBNAME, lib);
    return 1;
}

static const LuauRecord* arrayat(lua_State* L, int idx)
{
    const TValue* v = luaA_toobject(L, idx);
    return v && ttisrecord(v) && v->extra[0] == -1 ? recordvalue(v) : NULL;
}

const void* lua_torecordarray(lua_State* L, int idx, unsigned* count, unsigned* stride, unsigned* fields)
{
    const LuauRecord* r = arrayat(L, idx);
    if (!r)
        return NULL;
    if (count)
        *count = r->count;
    if (stride)
        *stride = r->stride;
    if (fields)
        *fields = r->fields;
    return r->data;
}

const char* lua_recordfield(lua_State* L, int idx, unsigned ordinal, const char** type, unsigned* offset)
{
    const LuauRecord* r = arrayat(L, idx);
    if (!r || ordinal >= r->fields)
        return NULL;
    const RecordField& f = r->field[ordinal];
    if (type)
        *type = Luau::getRecordFormat(f.type).name;
    if (offset)
        *offset = f.offset;
    return getstr(f.name);
}
