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
    };

    const char* name;
    unsigned size;
    unsigned alignment;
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
    };
    static_assert(sizeof(formats) / sizeof(formats[0]) == RecordFormat::Vec3 + 1, "missing record format");
    return formats[type];
}

inline bool findRecordFormat(const char* name, size_t length, RecordFormat::Type& result)
{
    for (int i = 0; i <= RecordFormat::Vec3; ++i)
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
