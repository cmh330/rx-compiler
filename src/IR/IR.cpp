#include "IR.h"

static const char *binaryName(Op op) {
    switch (op) {
        case Op::Add: return "add";
        case Op::Sub: return "sub";
        case Op::Mul: return "mul";
        case Op::SDiv: return "sdiv";
        case Op::UDiv: return "udiv";
        case Op::SRem: return "srem";
        case Op::URem: return "urem";
        case Op::And: return "and";
        case Op::Or: return "or";
        case Op::Xor: return "xor";
        case Op::Shl: return "shl";
        case Op::LShr: return "lshr";
        case Op::AShr: return "ashr";
        case Op::Eq: return "icmp eq";
        case Op::Ne: return "icmp ne";
        case Op::SLt: return "icmp slt";
        case Op::SLe: return "icmp sle";
        case Op::SGt: return "icmp sgt";
        case Op::SGe: return "icmp sge";
        case Op::ULt: return "icmp ult";
        case Op::ULe: return "icmp ule";
        case Op::UGt: return "icmp ugt";
        case Op::UGe: return "icmp uge";
        default: return "";
    }
}


std::string Instruction::str() const {
    switch (op) {
        case Op::Ret: {
            if (type == IRType::Void) return "ret void";
            return "ret " + typeName(type) + " " + operands[0].str();
        }

        case Op::Call: {
            std::string s;
            if (type != IRType::Void) s += result.str() + " = ";
            s += "call " + typeName(type) + " @" + callee + "(";
            for (int i = 0; i < operands.size(); ++i) {
                if (i > 0) s += ", ";
                s += typeName(operands[i].type) + " " + operands[i].str();
            }
            return s + ")";
        }

        case Op::Add: case Op::Sub: case Op::Mul:
        case Op::SDiv: case Op::UDiv: case Op::SRem: case Op::URem:
        case Op::And: case Op::Or: case Op::Xor:
        case Op::Shl: case Op::LShr: case Op::AShr:
        case Op::Eq: case Op::Ne:
        case Op::SLt: case Op::SLe: case Op::SGt: case Op::SGe:
        case Op::ULt: case Op::ULe: case Op::UGt: case Op::UGe: {
            return result.str() + " = " + binaryName(op) + " " + typeName(type) + " " + operands[0].str() + ", " + operands[1].str();
        }

        case Op::Alloca: {
            std::string s = result.str() + " = alloca " + typeName(type);
            if (!operands.empty()) {
                s += ", i32 " + operands[0].str();
            }
            if (alignment != 0) {
                s += ", align " + std::to_string(alignment);
            }
            return s;
        }
        case Op::Load: return result.str() + " = load " + typeName(type) + ", ptr " + operands[0].str();
        case Op::Store: return "store " + typeName(type) + " " + operands[0].str() + ", ptr " + operands[1].str();

        case Op::Br: return "br label %" + targets[0];
        case Op::CondBr: return "br i1 " + operands[0].str() + ", label %" + targets[0] + ", label %" + targets[1];

        case Op::Unreachable: return "unreachable";

        case Op::ZExt: 
            return result.str() + " = zext " + typeName(operands[0].type) + " " + operands[0].str() + " to " + typeName(type);

        case Op::Gep:
            return result.str() + " = getelementptr i8, ptr " + operands[0].str() + ", i32 " + operands[1].str();
    }
    return "";
}


std::string Function::str() const {
    std::string s = "define " + typeName(retType) + " @" + name + "(";
    for (int i = 0; i < params.size(); ++i) {
        if (i > 0) s += ", ";
        s += typeName(params[i].type) + " %" + params[i].name;
    }
    s += ") {\n";
    for (const BasicBlock &b : blocks) {
        s += b.label + ":\n";
        for (const Instruction &i : b.instructions) {
            s += "  " + i.str() + "\n";
        }
    }
    return s + "}\n";
}



std::string Module::str() const {
    std::string s = "target datalayout = \"e-m:e-p:32:32-i64:64-n32-S128\"\n";
    s += "target triple = \"riscv32-unknown-elf\"\n\n";
    for (const Declaration &d : declares) {
        s += "declare " + typeName(d.retType) + " @" + d.name + "(";
        for (int i = 0; i < d.paramTypes.size(); ++i) {
            if (i > 0) s += ", ";
            s += typeName(d.paramTypes[i]);
        }
        s += ")\n";
    }
    for (const Function &f : functions) {
        s += "\n" + f.str();
    }
    return s;
}