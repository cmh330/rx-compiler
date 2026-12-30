#pragma once
#include "../IR/IR.h"
#include <string>
#include <unordered_map>


class Codegen {
private:
    std::string output;
    bool hasCall = false; // 当前函数是否调用其他函数
    long long frameSize = 0;
    std::string blockName; // 当前函数前缀 ".Lrx.main."
    int branchCounter = 0; // 条件跳转的标签
    std::unordered_map<std::string, long long> allocaOffsets;
    std::unordered_map<std::string, long long> valueOffsets;

    void emit(const std::string &line);
    void genFunction(const Function &f);
    void genInstruction(const Instruction &i);
    void layoutFrame(const Function &f);
    void genStackAddress(const std::string &destination, long long offset); // 计算 sp + offset
    void genStackAccess(const std::string &op, const std::string &reg, long long offset); // 访问 sp + offset
    void loadValue(const Value &v, const std::string &reg);
    void saveValue(const Value &v, const std::string &reg);

public:
    std::string generate(const Module &module);
};