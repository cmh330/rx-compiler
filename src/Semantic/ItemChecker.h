#pragma once
#include "SemanticError.h"
#include "Symbols.h"
#include "../AST/Item.h"
#include "../AST/Type.h"
#include "../AST/Expression.h"
#include <string>
#include <vector>

class ItemChecker {
public:
    ItemChecker(SymbolTable &t) : table(t) {}
    void run(const Crate &crate);

    struct Context {
        StructInfo *self = nullptr; // 表示self所属的结构体
    };
    TypePtr resolveType(const ASTNodePtr &node, const Context &context);

    long long calculateConstExpression(const ASTNodePtr &node, const TypePtr &expected, const Context &context); // expected是这个位置要求的类型

private:
    SymbolTable &table;

    void addBuiltins();
    void declareItems(const Crate &crate);
    void declareStruct(const StructDefinition &node);
    void declareFunction(const FunctionDefinition &node);
    void declareConst(const ConstantItem &node);
    void declareImpl(const ImplDefinition &node);
    void resolveAll();
    void calculateAllConsts();
    void calculateConst(ConstInfo &c);
    void checkDerives();
    bool support(const TypePtr &t, const std::string &derive) const;
    void checkAllStructCycles();
    void checkStructCycle(const StructInfo &s, std::map<std::string, int> &status);
    void checkMain();

    void fail(int line, const std::string &message) const {
        throw SemanticError(line, message);
    }
};