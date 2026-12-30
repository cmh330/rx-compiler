#pragma once
#include "Scopes.h"
#include "Symbols.h"
#include "SemanticType.h"
#include "../AST/ASTNode.h"
#include "ItemChecker.h"
#include <vector>


class BodyChecker {
private:
    SymbolTable &table;
    Scopes scopes;
    ItemChecker &items;
    TypePtr returnType;
    struct LoopInfo {
        bool isLoop;
        TypePtr expected; // 外面期望的类型
        TypePtr breakType; // 已经遇到break的类型
    };
    std::vector<LoopInfo> loops;
    TypePtr checkPlace_(const ASTNode *node, bool &isMutable, bool &crossRef);
    TypePtr checkPlace(const ASTNode *node, bool &isMutable, bool &crossRef);
    bool isPlace(const ASTNode *node);
    bool isCopy(TypePtr t);
    bool isClone(TypePtr t);
    bool canCoerce(TypePtr actual, TypePtr expected);
    bool isEq(TypePtr t);
    TypePtr mergeTypes(TypePtr a, TypePtr b, TypePtr expected);
    TypePtr removeOneShared(TypePtr t);
    TypePtr checkArguments(FunctionInfo *f, const std::vector<ASTNodePtr> &args, bool selfInArgs, int line);
    void checkReborrow(const ASTNode *node, TypePtr actual, int line);

public:
    BodyChecker(SymbolTable &t, ItemChecker &i) : table(t), items(i) {}
    TypePtr checkExpression_(const ASTNode *node, TypePtr expected);
    ItemChecker::Context context{nullptr}; // 当前函数的self
    void checkFunction(FunctionInfo *f);
    TypePtr checkExpression(const ASTNode *node, TypePtr expected);
};