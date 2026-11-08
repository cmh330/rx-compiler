#pragma once
#include <string>
#include <memory>

enum class TypeKind {
    I32, U32, ISIZE, USIZE, BOOL,
    UNIT, // ()
    STRUCT,
    ARRAY, 
    REF,
    NEVER,
    BOX,
    VEC
};

struct SemanticType;
using TypePtr = std::shared_ptr<const SemanticType>;

struct SemanticType {
    TypeKind kind;
    std::string structName; // only for struct
    TypePtr element; // array等的内部类型
    bool isMut = false; // only for ref
    long long length = 0; // only for array

    SemanticType(TypeKind k) : kind(k) {}

    static TypePtr i32();
    static TypePtr u32();
    static TypePtr isize();
    static TypePtr usize();
    static TypePtr boolean();
    static TypePtr unit();
    static TypePtr structType(const std::string &name);
    static TypePtr array(TypePtr element, long long length);
    static TypePtr ref(TypePtr inner, bool isMut);
    static TypePtr never();
    static TypePtr box(TypePtr inner);
    static TypePtr vec(TypePtr inner);

    bool isInteger() const;
    bool isSigned() const;
    bool isUnsigned() const;
};

bool sameType(const TypePtr &a, const TypePtr &b);

TypePtr makePrimitiveByName(const std::string &name);