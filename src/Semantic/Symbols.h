#pragma once
#include "SemanticType.h"
#include "../AST/Item.h"
#include <memory>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <unordered_map>

enum class SelfKind {
    None,   // 没有self的函数
    Value,  // self或mut self
    Ref,    // &self或&mut self
};

struct ParamInfo {
    std::string name;
    bool isMut = false;
    TypePtr type;
};

struct StructInfo;

struct FunctionInfo {
    int line = 0;
    std::string name;
    StructInfo *owner = nullptr; // 属于哪个的impl
    SelfKind selfKind = SelfKind::None;
    bool selfIsMut = false;
    std::vector<ParamInfo> params;
    TypePtr returnType; // 没有返回类型的话返回的是unit
    const FunctionDefinition *node = nullptr; // 内建无
    bool isBuiltin = false;
};


struct ConstInfo {
    enum class State{Unprocessed, Processing, Done};

    int line = 0;
    std::string name;
    StructInfo *owner = nullptr;
    const ConstantItem *node = nullptr;
    State state = State::Unprocessed;
    TypePtr type;
    long long value = 0;
};


struct FieldInfo {
    int line = 0;
    std::string name;
    TypePtr type;
};

struct StructInfo {
    int line = 0;
    std::string name;
    const StructDefinition *node = nullptr;
    std::vector<std::string> derives;
    std::vector<FieldInfo> fields;
    // impl中不能重命名
    std::map<std::string, FunctionInfo*> methods;
    std::map<std::string, ConstInfo*> consts;

    bool hasDerive(const std::string &d) const {
        return std::find(derives.begin(), derives.end(), d) != derives.end(); 
    }

    const FieldInfo* findField(const std::string &name) const {
        for (const FieldInfo &f : fields) {
            if (f.name == name) return &f;
        }
        return nullptr;
    }
};


class SymbolTable {
public:
    std::map<std::string, std::shared_ptr<StructInfo>> structs;
    std::map<std::string, std::shared_ptr<FunctionInfo>> functions; // 顶层&内建
    std::map<std::string, std::shared_ptr<ConstInfo>> consts; // 顶层
    std::vector<std::shared_ptr<FunctionInfo>> associatedFunctions; // 方法&关联函数
    std::vector<std::shared_ptr<ConstInfo>> associatedConsts; // 关联常量
    std::unordered_map<const ASTNode*, TypePtr> exprTypes;
    std::unordered_map<const ASTNode*, FunctionInfo*> methodTargets;

    StructInfo *findStruct(const std::string &name) const {
        auto it = structs.find(name);
        return it == structs.end() ? nullptr : it->second.get();
    }
    FunctionInfo *findFunction(const std::string &name) const {
        auto it = functions.find(name);
        return it == functions.end() ? nullptr : it->second.get();
    }
    ConstInfo *findConst(const std::string &name) const {
        auto it = consts.find(name);
        return it == consts.end() ? nullptr : it->second.get();
    }
};