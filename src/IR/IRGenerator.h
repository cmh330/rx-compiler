#pragma once
#include "IR.h"
#include <string>
#include <vector>
#include "../Semantic/SemanticType.h"

class IRGenerator {
private:
    int curBlock = -1;
    int tempCounter = 0;
    int labelCounter = 0;
    int allocaCounter = 0;

    Function &fn(); // 当前函数
    std::string newTemp();


public:
    Module module;
    void newFunction(const std::string &name, IRType retType, std::vector<Param> params = {});
    int newBlock(const std::string &l); // 返回下标
    void setBlock(int index);
    void newInstruction(Instruction instruction);
    Value newBinary(Op op, IRType type, Value left, Value right);
    Value newCall(const std::string &callee, IRType retType, std::vector<Value> args);
    void newRet(); // return void
    void newRet(Value v);
    Value newAlloca(IRType type, const std::string &name, std::uint32_t count = 1, std::uint32_t alignment = 0); // 返回指针
    Value newLoad(IRType type, Value ptr); // load from ptr
    void newStore(Value value, Value ptr); // store value to ptr
    void newBr(int target);
    void newCondBr(Value cond, int thenBlock, int elseBlock);
    void newUnreachable();
    Value newZExt(IRType type, Value v);
    Value newGep(Value base, Value offset);
};


// semantic type to IR type
IRType toIRType(const TypePtr &t);