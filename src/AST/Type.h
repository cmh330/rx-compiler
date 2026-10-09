#pragma once
#include "ASTNode.h"
#include <vector>
#include <string>

struct TypePathSegment {
    std::string name;
    std::vector<ASTNodePtr> genericArgs; // 只存typeref, lifetime不存
};


// ()
class UnitType : public ASTNode {
public:
    UnitType(int l) : ASTNode(l) {}
};


class TypePath : public ASTNode {
public:
    const std::vector<TypePathSegment> segments;

    TypePath(int l, std::vector<TypePathSegment> s) : ASTNode(l), segments(std::move(s)) {}
};


// &a
class ReferenceType : public ASTNode {
public:
    const bool isMut;
    const ASTNodePtr inner;

    ReferenceType(int l, bool m, ASTNodePtr i) : ASTNode(l), isMut(m), inner(std::move(i)) {}
};


// [i32; 5]
class ArrayType : public ASTNode {
public:
    const ASTNodePtr elementType;
    const ASTNodePtr size;

    ArrayType(int l, ASTNodePtr et, ASTNodePtr s) : ASTNode(l), elementType(std::move(et)), size(std::move(s)) {}
};