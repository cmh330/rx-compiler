#include "Codegen.h"
#include <stdexcept>

void Codegen::emit(const std::string &line) {
    output += "    " + line + "\n";
}


std::string Codegen::generate(const Module &module) {
    output = ".text\n";
    for (const Function &f : module.functions) {
        genFunction(f);
    }
    return output;
}


void Codegen::genFunction(const Function &f) {
    layoutFrame(f);

    output += "\n.globl " + f.name + "\n";
    output += f.name + ":\n";

    if (frameSize > 0) {
        genStackAddress("sp", -frameSize);
    }

    if (hasCall) {
        genStackAccess("sw", "ra", frameSize - 4);
    }

    // 参数
    long long index = 0;
    for (const Param &p : f.params) {
        Value v = Value::makeReg(p.type, p.name);
        if (index < 8) {
            std::string reg = "a" + std::to_string(index);
            saveValue(v, reg);
        }
        else {
            long long offset = frameSize + (index - 8) * 4;
            genStackAccess("lw", "t0", offset);
            saveValue(v, "t0");
        }
        ++index;
    }

    blockName = ".L" + f.name + ".";
    branchCounter = 0;
    for (const BasicBlock &b : f.blocks) {
        output += ".L" + f.name + "." + b.label + ":\n";
        for (const Instruction &i : b.instructions) {
            genInstruction(i);
        }
    }
}


void Codegen::genInstruction(const Instruction &i) {
    if (i.op == Op::Ret) {
        if (i.type != IRType::Void) {
            // 有返回值
            loadValue(i.operands[0], "a0");
        }

        if (hasCall) {
            genStackAccess("lw", "ra", frameSize - 4);
        }

        if (frameSize > 0) {
            genStackAddress("sp", frameSize);
        }

        emit("ret");
        return;
    }

    if (i.op == Op::Call) {
        // 实参
        long long index = 0;
        for (const Value &arg : i.operands) {
            if (arg.type == IRType::Void) {
                throw std::runtime_error("invalid void argument: " + i.str());
            }
            if (index < 8) {
                std::string reg = "a" + std::to_string(index);
                loadValue(arg, reg);
            }
            else {
                long long offset = (index - 8) * 4;
                loadValue(arg, "t0");
                genStackAccess("sw", "t0", offset);
            }
            ++index;
        }

        emit("call " + i.callee);
        // returnValue存在a0
        if (i.type != IRType::Void) {
            saveValue(i.result, "a0");
        }
        return;
    }

    if (i.op == Op::Alloca) {
        return;
    }

    if (i.op == Op::Store) {
        loadValue(i.operands[0], "t0"); // 值
        loadValue(i.operands[1], "t1"); // 地址

        if (i.type == IRType::I1 || i.type == IRType::I8) {
            emit("sb t0, 0(t1)");
        }
        else if (i.type == IRType::I32 || i.type == IRType::Ptr) {
            emit("sw t0, 0(t1)");
        }
        else {
            throw std::runtime_error("unsupported store: " + i.str());
        }
        return;
    }

    if (i.op == Op::Load) {
        loadValue(i.operands[0], "t0"); // 地址

        if (i.type == IRType::I1 || i.type == IRType::I8) {
            emit("lbu t1, 0(t0)");
        }
        else if (i.type == IRType::I32 || i.type == IRType::Ptr) {
            emit("lw t1, 0(t0)");
        }
        else {
            throw std::runtime_error("unsupported load: " + i.str());
        }

        saveValue(i.result, "t1");
        return;
    }

    // alu
    std::string op;
    if (i.op == Op::Add || i.op == Op::Gep) op = "add";
    else if (i.op == Op::Sub) op = "sub";
    else if (i.op == Op::Mul) op = "mul";
    else if (i.op == Op::SDiv) op = "div";
    else if (i.op == Op::UDiv) op = "divu";
    else if (i.op == Op::SRem) op = "rem";
    else if (i.op == Op::URem) op = "remu";
    else if (i.op == Op::And) op = "and";
    else if (i.op == Op::Or) op = "or";
    else if (i.op == Op::Xor) op = "xor";
    else if (i.op == Op::Shl) op = "sll";
    else if (i.op == Op::LShr) op = "srl";
    else if (i.op == Op::AShr) op = "sra";
    if (!op.empty()) {
        loadValue(i.operands[0], "t0");
        loadValue(i.operands[1], "t1");
        emit(op + " t2, t0, t1");
        saveValue(i.result, "t2");
        return;
    }

    if (isCompareOp(i.op)) {
        loadValue(i.operands[0], "t0");
        loadValue(i.operands[1], "t1");

        if (i.op == Op::Eq || i.op == Op::Ne) {
            // == / !=
            emit("xor t2, t0, t1");
            if (i.op == Op::Eq) emit("seqz t2, t2");
            else emit("snez t2, t2");
        }
        else {
            bool isUnsigned = (i.op == Op::ULt || i.op == Op::ULe || i.op == Op::UGt || i.op == Op::UGe);
            std::string cmp = isUnsigned ? "sltu" : "slt";

            if (i.op == Op::SLt || i.op == Op::ULt) {
                // <
                emit(cmp + " t2, t0, t1");
            }
            else if (i.op == Op::SGt || i.op == Op::UGt) {
                // >
                emit(cmp + " t2, t1, t0");
            }
            else if (i.op == Op::SLe || i.op == Op::ULe) {
                // <=
                emit(cmp + " t2, t1, t0");
                emit("xori t2, t2, 1");
            }
            else if (i.op == Op::SGe || i.op == Op::UGe) {
                // >=
                emit(cmp + " t2, t0, t1");
                emit("xori t2, t2, 1");
            }
        }
        saveValue(i.result, "t2");
        return;
    }

    if (i.op == Op::ZExt) {
        const Value &v = i.operands[0];
        loadValue(v, "t0");

        if (v.type == IRType::I1 && (i.type == IRType::I8 || i.type == IRType::I32)) {
            emit("andi t1, t0, 1");
        }
        else if (v.type == IRType::I8 && i.type == IRType::I32) {
            emit("andi t1, t0, 255");
        }
        else {
            throw std::runtime_error("unsupported zext: " + i.str());
        }
        saveValue(i.result, "t1");
        return;
    }

    if (i.op == Op::Br) {
        emit("j " + blockName + i.targets[0]);
        return;
    }

    if (i.op == Op::CondBr) {
        loadValue(i.operands[0], "t0");
        // 避免jump距离过远
        std::string falseLabel = blockName + "br.false" + std::to_string(branchCounter++);
        emit("beqz t0, " + falseLabel); // false
        emit("j " + blockName + i.targets[0]); // true
        output += falseLabel + ":\n";
        emit("j " + blockName + i.targets[1]); // false
        return;
    }

    if (i.op == Op::Unreachable) {
        return;
    }

    throw std::runtime_error("unsupported instruction: " + i.str());
}


static long long alignUp(long long offset, long long align) {
    long long remainder = offset % align;
    if (remainder == 0) return offset;
    return offset + (align - remainder);
}

void Codegen::layoutFrame(const Function &f) {
    hasCall = false;
    allocaOffsets.clear();
    valueOffsets.clear();

    // 当前函数参数最多的一次调用
    long long maxArgs = 0;
    for (const BasicBlock &b : f.blocks) {
        for (const Instruction &i : b.instructions) {
            if (i.op != Op::Call) continue;
            hasCall = true;
            long long count = static_cast<long long>(i.operands.size());
            if (count > maxArgs) maxArgs = count;
        }
    }

    long long offset = 0;
    if (maxArgs > 8) offset = (maxArgs - 8) * 4;

    for (const Param &p : f.params) {
        valueOffsets[p.name] = offset;
        offset += 4;
    }

    for (const BasicBlock &b : f.blocks) {
        for (const Instruction &i : b.instructions) {
            if (i.op == Op::Alloca) {
                long long size = 4;
                if (i.type == IRType::I1 || i.type == IRType::I8) {
                    size = 1;
                }

                long long count = 1;
                if (!i.operands.empty()) {
                    count = i.operands[0].constant;
                }

                long long align = i.alignment == 0 ? size : i.alignment;
                offset = alignUp(offset, align);
                allocaOffsets[i.result.name] = offset;
                offset += size * count;
            }
            else if (!i.result.name.empty()) {
                // 普通临时变量 %t0
                offset = alignUp(offset, 4);
                valueOffsets[i.result.name] = offset;
                offset += 4;
            }
        }
    }

    if (hasCall) offset += 4;
    frameSize = alignUp(offset, 16);
}


static bool fitsImm(long long value) {
    return value >= -2048 && value <= 2047;
}


// destination 是结果放入的寄存器
void Codegen::genStackAddress(const std::string &destination, long long offset) {
    if (fitsImm(offset)) {
        emit("addi " + destination + ", sp, " + std::to_string(offset));
    }
    else {
        emit("li t6, " + std::to_string(offset));
        emit("add " + destination + ", sp, t6");
    }
}


void Codegen::genStackAccess(const std::string &op, const std::string &reg, long long offset) {
    // t6 专门用来算地址
    if (reg == "t6") {
        throw std::runtime_error("genStackAccess: t6 is reserved");
    }

    if (fitsImm(offset)) {
        emit(op + " " + reg + ", " + std::to_string(offset) + "(sp)");
    }
    else {
        genStackAddress("t6", offset);
        emit(op + " " + reg + ", 0(t6)");
    }
}


// IR 中 value 放入 reg
void Codegen::loadValue(const Value &v, const std::string &reg) {
    if (reg == "t6") {
        throw std::runtime_error("loadValue: t6 is reserved");
    }

    // 常量
    if (v.isConst) {
        emit("li " + reg + ", " + std::to_string(v.constant));
        return;
    }

    // alloca
    auto allocaIt = allocaOffsets.find(v.name);
    if (allocaIt != allocaOffsets.end()) {
        genStackAddress(reg, allocaIt->second);
        return;
    }

    // 临时值
    auto valueIt = valueOffsets.find(v.name);
    if (valueIt == valueOffsets.end()) {
        throw std::runtime_error("loadValue: unknown value: " + v.str());
    }
    genStackAccess("lw", reg, valueIt->second);
}


// v 保存到栈
void Codegen::saveValue(const Value &v, const std::string &reg) {
    auto it = valueOffsets.find(v.name);
    if (v.isConst || it == valueOffsets.end()) {
        throw std::runtime_error("saveValue: invalid result: " + v.str());
    }
    genStackAccess("sw", reg, it->second);
}