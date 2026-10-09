#pragma once
#include "ASTNode.h"
#include <string>

class EmptyStatement : public ASTNode {
public:
    EmptyStatement(int l) : ASTNode(l) {}
};


class LetStatement : public ASTNode {
public:
    const std::string name;
    const bool isMut;
    const ASTNodePtr type; // 可能为nullptr
    const ASTNodePtr value;

    LetStatement(int l, std::string n, bool m, ASTNodePtr t, ASTNodePtr v) : 
                 ASTNode(l), name(std::move(n)), isMut(m), type(std::move(t)), value(std::move(v)) {}
};


class ExpressionStatement : public ASTNode {
public:
    const ASTNodePtr expression;
    const bool hasSemi; // 末尾有没有分号

    ExpressionStatement(int l, ASTNodePtr e, bool s) : ASTNode(l), expression(std::move(e)), hasSemi(s) {}
};