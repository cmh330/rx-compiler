#pragma once
#include <string>
#include <utility>
#include <vector>
#include <cstdint>


enum class IRType {
    Void, I1, I8, I32, Ptr
};


enum class Op {
    Ret,
    Call,
    Add, Sub, Mul, SDiv, UDiv, SRem, URem, And, Or, Xor, Shl, LShr, AShr,
    Eq, Ne, SLt, SLe, SGt, SGe, ULt, ULe, UGt, UGe,
    Alloca, Load, Store,
    Br, CondBr,
    Unreachable,
    ZExt,
    Gep
};


inline std::string typeName(IRType t) {
    switch (t) {
        case IRType::Void: return "void";
        case IRType::I1: return "i1";
        case IRType::I8: return "i8";
        case IRType::I32: return "i32";
        case IRType::Ptr: return "ptr";
    }
    return "";
}


inline bool isCompareOp(Op op) {
    switch (op) {
        case Op::Eq: case Op::Ne:
        case Op::SLt: case Op::SLe: case Op::SGt: case Op::SGe:
        case Op::ULt: case Op::ULe: case Op::UGt: case Op::UGe: return true;
        default: return false;
    }
}


// 操作数
struct Value {
    IRType type = IRType::Void;
    bool isConst = false;
    long long constant = 0; // isConst时用
    std::string name; // !isConst时用，不含%

    static Value makeConst(IRType t, long long c) {
        Value v;
        v.type = t;
        v.isConst = true;
        v.constant = c;
        return v;
    }
    static Value makeReg(IRType t, std::string n) {
        Value v;
        v.type = t;
        v.name = std::move(n);
        return v;
    }
    std::string str() const {
        if (isConst && type == IRType::Ptr && constant == 0) {
            return "null";
        }
        return isConst ? std::to_string(constant) : "%" + name;
    }
};


// 指令
struct Instruction {
    Op op = Op::Ret;
    IRType type = IRType::Void;
    Value result; // 只存这条指令新定义的名字
    std::vector<Value> operands;
    std::string callee; // 不含@
    std::vector<std::string> targets; // br的目标标签
    std::uint32_t alignment = 0;

    std::string str() const;
};


struct BasicBlock {
    std::string label;
    std::vector<Instruction> instructions;
};


struct Param {
    IRType type;
    std::string name;
};


struct Function {
    std::string name;
    IRType retType = IRType::Void;
    std::vector<Param> params;
    std::vector<BasicBlock> blocks;

    std::string str() const;
};


struct Declaration {
    std::string name;
    IRType retType = IRType::Void;
    std::vector<IRType> paramTypes;
};


struct Module {
    std::vector<Declaration> declares;
    std::vector<Function> functions;

    std::string str() const;
};