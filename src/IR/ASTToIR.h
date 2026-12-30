#pragma once
#include "IRGenerator.h"
#include "../AST/Expression.h"
#include "../Semantic/Symbols.h"
#include <map>
#include <cstdint>
#include <vector>
#include <algorithm>

class ASTToIR {
private:
    SymbolTable &table;
    IRGenerator ir;

    struct Slot {
        Value ptr;
        TypePtr type; // 取出来东西的type
    };

    struct TypeLayout {
        std::uint32_t size;
        std::uint32_t align;
        std::vector<std::uint32_t> fieldOffsets;
    };
    TypeLayout getLayout(const TypePtr &type);

    std::vector<std::map<std::string, Slot>> scopes; // 每个函数一个scopes
    void pushScope();
    void popScope();
    void declareVariable(const std::string &name, Slot slot);
    Slot *findVariable(const std::string &name);

    struct LoopContext {
        int continueBlock;
        int breakBlock;
        Value slot; // 给带值loop
        bool hasValue;
        TypePtr resultType = nullptr;
    };
    std::vector<LoopContext> loops; // 每个函数一个
    std::vector<StructInfo*> cloneStructs;
    std::vector<StructInfo*> equalStructs;

    void declareBuiltins();
    void genEntry();
    std::vector<ParamInfo> getAllParams(const FunctionInfo *f);
    void genFunction(FunctionInfo *f);
    TypePtr getType(const ASTNode *node); // semantic type of node
    Value genExpression(const ASTNode *node, const TypePtr &expected = nullptr);
    Value genBinary(const std::string &opName, const TypePtr &type, Value left, Value right);
    bool genStatement(const ASTNode *node);
    std::string getFunctionName(const FunctionInfo *f); // function name in IR
    Slot genPlace(const ASTNode *node);
    bool isPlace(const ASTNode *node);
    bool collectStructValues(const StructExpression *st, std::vector<Value> &fieldValues);
    void storeStructValues(const StructExpression *st, const Slot &slot, const std::vector<Value> &fieldValues, int &index);
    bool collectArrayValues(const Array *arr, const ArrayRepeat *repeat, std::vector<Value> &elementValues);
    void storeArrayValues(const Slot &slot, bool isRepeat, const std::vector<Value> &elementValues);
    Slot returnSlot{};
    StructInfo *currentOwner = nullptr;
    TypePtr currentReturnType;
    bool genAggregateInto(const ASTNode *node, const Slot &destination);
    Value genAggregateClone(const ASTNode *object, const TypePtr &resultType);
    void genCloneInto(const TypePtr &type, Value sourcePtr, Value destPtr);
    Value genAggregateSource(const ASTNode *object, const TypePtr &resultType);
    Value genEqual(const TypePtr &type, Value leftPtr, Value rightPtr);

public:
    ASTToIR(SymbolTable &t) : table(t) {}
    Module generate();
};