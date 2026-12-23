// This file is part of the Luau programming language and is licensed under MIT License; see LICENSE.txt for details
#pragma once

#include <string.h>

namespace Luau
{

// The VM validates every schema. Analysis can use the same vocabulary for literal schemas.
constexpr unsigned kMaxRecordFields = 64;

struct RecordFormat
{
    enum Type
    {
        I8,
        U8,
        I16,
        U16,
        I32,
        U32,
        F32,
        F64,
        Bool,
        Vec3,
        Vec2f,
        Vec4f,
        Vec2i,
        Vec3i,
        Vec4i,
        Vec2u,
        Vec3u,
        Vec4u,
        Count,
    };

    const char* name;
    unsigned size;
    unsigned alignment;
    // Vec3 is the VM's existing vector value. Other vector formats expose
    // typed views because a three-float value cannot represent every lane.
    Type component = Count;
};

inline const RecordFormat& getRecordFormat(RecordFormat::Type type)
{
    static const RecordFormat formats[] = {
        {"i8", 1, 1},
        {"u8", 1, 1},
        {"i16", 2, 2},
        {"u16", 2, 2},
        {"i32", 4, 4},
        {"u32", 4, 4},
        {"f32", 4, 4},
        {"f64", 8, 8},
        {"bool", 1, 1},
        {"vec3f", 12, 16},
        {"vec2f", 8, 8, RecordFormat::F32},
        {"vec4f", 16, 16, RecordFormat::F32},
        {"vec2i", 8, 8, RecordFormat::I32},
        {"vec3i", 12, 16, RecordFormat::I32},
        {"vec4i", 16, 16, RecordFormat::I32},
        {"vec2u", 8, 8, RecordFormat::U32},
        {"vec3u", 12, 16, RecordFormat::U32},
        {"vec4u", 16, 16, RecordFormat::U32},
    };
    static_assert(sizeof(formats) / sizeof(formats[0]) == RecordFormat::Count, "missing record format");
    return formats[type];
}

inline bool findRecordFormat(const char* name, size_t length, RecordFormat::Type& result)
{
    for (int i = 0; i < RecordFormat::Count; ++i)
    {
        const char* candidate = getRecordFormat(RecordFormat::Type(i)).name;
        if (length == strlen(candidate) && memcmp(name, candidate, length) == 0)
        {
            result = RecordFormat::Type(i);
            return true;
        }
    }
    return false;
}

} // namespace Luau
