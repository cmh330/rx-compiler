#pragma once
#include "ASTNode.h"
#include <string>
#include <vector>

class ConstantItem : public ASTNode {
public:
    const std::string name;
    const ASTNodePtr type;
    const ASTNodePtr value;

    ConstantItem(int l, std::string n, ASTNodePtr t, ASTNodePtr v) : 
                 ASTNode(l), name(std::move(n)), type(std::move(t)), value(std::move(v)) {}
};


struct StructField {
    std::string name;
    ASTNodePtr type;
};


class StructDefinition : public ASTNode {
public:
    const std::string name;
    const std::vector<std::string> derives;
    const std::vector<StructField> fields;

    StructDefinition(int l, std::string n, std::vector<std::string> d, std::vector<StructField> f) : 
                     ASTNode(l), name(std::move(n)), derives(std::move(d)), fields(std::move(f)) {}
};


class SelfParameter : public ASTNode {
public:
    const bool isReference;
    const bool isMut;

    SelfParameter(int l, bool r, bool m) : ASTNode(l), isReference(r), isMut(m) {}
};


struct FunctionParameter {
    std::string name;
    bool isMut = false;
    ASTNodePtr type;
};


class FunctionDefinition : public ASTNode {
public:
    const std::string name;
    const ASTNodePtr selfParam;
    const std::vector<FunctionParameter> params;
    const ASTNodePtr returnType; // 可能为nullptr
    const ASTNodePtr body; // block expression
    const bool hasGenericParams;
    FunctionDefinition(int l, std::string n, ASTNodePtr s, std::vector<FunctionParameter> p, ASTNodePtr r, ASTNodePtr b, bool g = false) : 
                       ASTNode(l), name(std::move(n)), selfParam(std::move(s)), params(std::move(p)),
                       returnType(std::move(r)), body(std::move(b)), hasGenericParams(g) {}
};


class ImplDefinition : public ASTNode {
public:
    const ASTNodePtr type;
    const std::vector<ASTNodePtr> items;

    ImplDefinition(int l, ASTNodePtr t, std::vector<ASTNodePtr> i) : ASTNode(l), type(std::move(t)), items(std::move(i)) {}
};


enum class UseTreeKind {
    Simple, // use a::b
    Glob, // use a::b::*
    Group // a::{b, c}
};


class UseTree : public ASTNode {
public:
    const std::vector<std::string> path;
    const UseTreeKind kind;
    const std::vector<ASTNodePtr> children; // 只有Group非空
    const std::string alias; // 空字符串表示没有别名，只在Simple里可能非空
 
    UseTree(int l, std::vector<std::string> p, UseTreeKind k, std::vector<ASTNodePtr> c, std::string a) : 
            ASTNode(l), path(std::move(p)), kind(k),
            children(std::move(c)), alias(std::move(a)) {}
};


class UseDeclaration : public ASTNode {
public:
    const ASTNodePtr tree;
 
    UseDeclaration(int l, ASTNodePtr t) : ASTNode(l), tree(std::move(t)) {}
};


class Crate : public ASTNode {
public:
    const std::vector<ASTNodePtr> items;
 
    Crate(int l, std::vector<ASTNodePtr> i) : ASTNode(l), items(std::move(i)) {}
};