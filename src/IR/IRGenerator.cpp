#include "IRGenerator.h"
#include <stdexcept>

void IRGenerator::newFunction(const std::string &name, IRType retType, std::vector<Param> params) {
    Function f;
    f.name = name;
    f.retType = retType;
    f.params = std::move(params);
    module.functions.push_back(f);
    tempCounter = 0;
    labelCounter = 0;
    allocaCounter = 0;
    setBlock(newBlock("entry"));
}


int IRGenerator::newBlock(const std::string &l) {
    BasicBlock b;
    b.label = fn().blocks.empty() ? l : l + std::to_string(labelCounter++);
    fn().blocks.push_back(b);
    return static_cast<int>(fn().blocks.size()) - 1;
}


void IRGenerator::setBlock(int index) {
    curBlock = index;
}


void IRGenerator::newInstruction(Instruction instruction) {
    fn().blocks[curBlock].instructions.push_back(instruction);
}


Function &IRGenerator::fn() {
    return module.functions.back();
}


std::string IRGenerator::newTemp() {
    return "t" + std::to_string(tempCounter++);
}


Value IRGenerator::newBinary(Op op, IRType type, Value left, Value right) {
    Instruction i;
    i.op = op;
    i.type = type;
    bool isCompare = isCompareOp(op);
    i.result = Value::makeReg(isCompare ? IRType::I1 : type, newTemp());
    i.operands = {left, right};
    newInstruction(i);
    return i.result;
}


Value IRGenerator::newCall(const std::string &callee, IRType retType, std::vector<Value> args) {
    Instruction i;
    i.op = Op::Call;
    i.type = retType;
    i.callee = callee;
    i.operands = std::move(args);
    if (retType != IRType::Void) i.result = Value::makeReg(retType, newTemp());
    newInstruction(i);
    return i.result;
}


void IRGenerator::newRet() {
    Instruction i;
    i.op = Op::Ret;
    newInstruction(i);
}


void IRGenerator::newRet(Value v) {
    Instruction i;
    i.op = Op::Ret;
    i.type = v.type;
    i.operands = {v};
    newInstruction(i);
}


IRType toIRType(const TypePtr &t) {
    switch (t->kind) {
        case TypeKind::I32: case TypeKind::U32: case TypeKind::ISIZE: case TypeKind::USIZE: return IRType::I32;
        case TypeKind::BOOL: return IRType::I1;
        case TypeKind::REF: case TypeKind::BOX: return IRType::Ptr;
        case TypeKind::UNIT: case TypeKind::NEVER: return IRType::Void;
        default: throw std::runtime_error("toIRType: type not supported yet");
    }
}


Value IRGenerator::newAlloca(IRType type, const std::string &name, std::uint32_t count, std::uint32_t alignment) {
    int index = allocaCounter++;
    Instruction i;
    i.op = Op::Alloca;
    i.type = type;
    i.result = Value::makeReg(IRType::Ptr, name + "." + std::to_string(index));
    i.alignment = alignment;

    if (count != 1) {
        i.operands = {Value::makeConst(IRType::I32, count)};
    }

    auto &entry = fn().blocks[0].instructions;
    entry.insert(entry.begin() + index, i);
    return i.result;
}


Value IRGenerator::newLoad(IRType type, Value ptr) {
    if (type == IRType::I1) {
        Value byte = newLoad(IRType::I8, ptr);
        return newBinary(Op::Ne, IRType::I8, byte, Value::makeConst(IRType::I8, 0));
    }

    Instruction i;
    i.op = Op::Load;
    i.type = type;
    i.result = Value::makeReg(type, newTemp());
    i.operands = {ptr};
    newInstruction(i);
    return i.result;
}


void IRGenerator::newStore(Value value, Value ptr) {
    if (value.type == IRType::I1) {
        Value byte = newZExt(IRType::I8, value);
        newStore(byte, ptr);
        return;
    }

    Instruction i;
    i.op = Op::Store;
    i.type = value.type;
    i.operands = {value, ptr};
    newInstruction(i);
}


void IRGenerator::newBr(int target) {
    Instruction i;
    i.op = Op::Br;
    i.targets = {fn().blocks[target].label};
    newInstruction(i);
}


void IRGenerator::newCondBr(Value cond, int thenBlock, int elseBlock) {
    Instruction i;
    i.op = Op::CondBr;
    i.operands = {cond};
    i.targets = {fn().blocks[thenBlock].label, fn().blocks[elseBlock].label};
    newInstruction(i);
}


void IRGenerator::newUnreachable() {
    Instruction i;
    i.op = Op::Unreachable;
    newInstruction(i);
}


Value IRGenerator::newZExt(IRType type, Value v) {
    Instruction i;
    i.op = Op::ZExt;
    i.type = type;
    i.result = Value::makeReg(type, newTemp());
    i.operands = {v};
    newInstruction(i);
    return i.result;
}


Value IRGenerator::newGep(Value base, Value offset) {
    Instruction i;
    i.op = Op::Gep;
    i.type = IRType::I8;
    i.result = Value::makeReg(IRType::Ptr, newTemp());
    i.operands = {base, offset};
    newInstruction(i);
    return i.result;
}