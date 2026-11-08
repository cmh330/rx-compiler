#include "ItemChecker.h"
#include "BodyChecker.h"
#include <set>

// names struct cannot use
static const std::set<std::string> unavailableTypeNames = {
    "i32", "u32", "isize", "usize", "bool", "Box", "Vec", "Copy", "Clone", "PartialEq", "Eq"
};

void ItemChecker::run(const Crate &crate) {
    addBuiltins();
    declareItems(crate);
    resolveAll();
    calculateAllConsts();
    checkDerives();
    checkAllStructCycles();
    checkMain();
    BodyChecker body(table, *this);
    for (auto &f : table.functions) {
        body.checkFunction(f.second.get());
    }
    for (auto &f : table.associatedFunctions) {
        body.checkFunction(f.get());
    }
}

void ItemChecker::addBuiltins() {
    // fn get_i32() -> i32
    auto getI32 = std::make_shared<FunctionInfo>();
    getI32->name = "get_i32";
    getI32->isBuiltin = true;
    getI32->returnType = SemanticType::i32();
    table.functions["get_i32"] = getI32;

    // fn print_i32(value: i32)
    auto printI32 = std::make_shared<FunctionInfo>();
    printI32->name = "print_i32";
    printI32->isBuiltin = true;
    printI32->params.push_back(ParamInfo{"value", false, SemanticType::i32()});
    printI32->returnType = SemanticType::unit();
    table.functions["print_i32"] = printI32;

    // fn println_i32(value: i32)
    auto printlnI32 = std::make_shared<FunctionInfo>();
    printlnI32->name = "println_i32";
    printlnI32->isBuiltin = true;
    printlnI32->params.push_back(ParamInfo{"value", false, SemanticType::i32()});
    printlnI32->returnType = SemanticType::unit();
    table.functions["println_i32"] = printlnI32;
}


void ItemChecker::declareItems(const Crate &crate) {
    std::vector<const ImplDefinition*> impls; // 等所有struct收集完才能处理
    for (const auto &item : crate.items) {
        if (auto *s = dynamic_cast<const StructDefinition*>(item.get())) {
            declareStruct(*s);
        }
        else if (auto *f = dynamic_cast<const FunctionDefinition*>(item.get())) {
            declareFunction(*f);
        }
        else if (auto *c = dynamic_cast<const ConstantItem*>(item.get())) {
            declareConst(*c);
        }
        else if (auto *i = dynamic_cast<const ImplDefinition*>(item.get())) {
            impls.push_back(i);
        }
    }
    for (auto *i : impls) {
        declareImpl(*i);
    }
}


void ItemChecker::declareStruct(const StructDefinition &node) {
    if (unavailableTypeNames.count(node.name)) {
        fail(node.line, "unavailable type name '" + node.name + "'");
    }
    if (table.findStruct(node.name) != nullptr) {
        fail(node.line, "duplicate struct '" + node.name + "'");
    }

    auto info = std::make_shared<StructInfo>();
    info->name = node.name;
    info->line = node.line;
    info->node = &node;

    // derive
    for (const auto &d : node.derives) {
        if (info->hasDerive(d)) {
            fail(node.line, "repeated derive '" + d + "'");
        }
        info->derives.push_back(d);
    }

    // Copy 必须写 Clone，Eq 必须写 PartialEq
    if (info->hasDerive("Copy") && !info->hasDerive("Clone")) {
        fail(node.line, "Copy requires Clone to be derived");
    }
    if (info->hasDerive("Eq") && !info->hasDerive("PartialEq")) {
        fail(node.line, "Eq requires PartialEq to be derived");
    }

    // 字段不能重名
    for (const auto &f : node.fields) {
        for (const auto &existing : info->fields) {
            if (existing.name == f.name) {
                fail(node.line, "duplicate field '" + f.name + "'");
            }
        }
        info->fields.push_back(FieldInfo{node.line, f.name, nullptr});
    }

    table.structs[node.name] = info;
}


void ItemChecker::declareFunction(const FunctionDefinition &node) {
    if (table.findFunction(node.name) != nullptr || table.findConst(node.name) != nullptr) {
        fail(node.line, "duplicate definition of '" + node.name + "'");
    }
    // self
    if (node.selfParam != nullptr) {
        fail(node.line, "'self' outside of impl");
    }

    auto f = std::make_shared<FunctionInfo>();
    f->name = node.name;
    f->line = node.line;
    f->node = &node;

    // 参数不能重名
    for (const auto &p : node.params) {
        for (const auto &existing : f->params) {
            if (existing.name == p.name) {
                fail(node.line, "duplicate parameter '" + p.name + "'");
            }
        }
        f->params.push_back(ParamInfo{p.name, p.isMut, nullptr});
    }

    table.functions[node.name] = f;
}


void ItemChecker::declareConst(const ConstantItem &node) {
    if (table.findFunction(node.name) != nullptr || table.findConst(node.name) != nullptr) {
        fail(node.line, "duplicate definition of '" + node.name + "'");
    }

    auto c = std::make_shared<ConstInfo>();
    c->name = node.name;
    c->line = node.line;
    c->node = &node;

    table.consts[node.name] = c;
}


void ItemChecker::declareImpl(const ImplDefinition &node) {
    auto *path = dynamic_cast<const TypePath*>(node.type.get());
    if (path == nullptr || path->segments.size() != 1 || !path->segments[0].genericArgs.empty()) {
        fail(node.line, "impl target must be a struct");
    }
    StructInfo *target = table.findStruct(path->segments[0].name);
    if (target == nullptr) {
        fail(node.line, "impl target must be a struct");
    }

    for (const auto &item : node.items) {
        if (auto *f = dynamic_cast<const FunctionDefinition*>(item.get())) {
            // 方法、关联函数、关联常量不能重名
            if (target->methods.count(f->name) > 0 || target->consts.count(f->name) > 0) {
                fail(f->line, "duplicate associated item '" + f->name + "'");
            }

            auto info = std::make_shared<FunctionInfo>();
            info->name = f->name;
            info->line = f->line;
            info->owner = target;
            info->node = f;

            if (auto *sp = dynamic_cast<const SelfParameter*>(f->selfParam.get())) {
                info->selfKind = sp->isReference ? SelfKind::Ref : SelfKind::Value;
                info->selfIsMut = sp->isMut;
            }

            // 参数不能重名
            for (const auto &p : f->params) {
                for (const auto &existing : info->params) {
                    if (p.name == existing.name) {
                        fail(f->line, "duplicate parameter '" + p.name + "'");
                    }
                }
                info->params.push_back(ParamInfo{p.name, p.isMut, nullptr});
            }

            target->methods[f->name] = info.get();
            table.associatedFunctions.push_back(info);
        }
        else if (auto *c = dynamic_cast<const ConstantItem*>(item.get())) {
            if (target->methods.count(c->name) > 0 || target->consts.count(c->name) > 0) {
                fail(c->line, "duplicate associated item '" + c->name + "'");
            }

            auto info = std::make_shared<ConstInfo>();
            info->line = c->line;
            info->name= c->name;
            info->owner = target;
            info->node = c;

            target->consts[c->name] = info.get();
            table.associatedConsts.push_back(info);
        }
    }
}


void ItemChecker::resolveAll() {
    // struct
    for (auto &p : table.structs) {
        StructInfo &s = *p.second;
        Context context{&s};
        for (int i = 0; i < s.fields.size(); ++i) {
            s.fields[i].type = resolveType(s.node->fields[i].type, context);
        }
    }

    // 所有函数（包括顶层）
    std::vector<FunctionInfo*> all;
    for (auto &p : table.functions) {
        if (!p.second->isBuiltin) all.push_back(p.second.get());
    }
    for (auto &f : table.associatedFunctions) {
        all.push_back(f.get());
    }
    
    for (FunctionInfo *f : all) {
        Context context{f->owner};
        for (int i = 0; i < f->params.size(); ++i) {
            f->params[i].type = resolveType(f->node->params[i].type, context);
        }
        if (f->node->returnType != nullptr) {
            f->returnType = resolveType(f->node->returnType, context);
        } else {
            f->returnType = SemanticType::unit();
        }
    }
}


TypePtr ItemChecker::resolveType(const ASTNodePtr &node, const Context &context) {
    if (dynamic_cast<const UnitType*>(node.get())) {
        return SemanticType::unit();
    }

    if (auto *ref = dynamic_cast<const ReferenceType*>(node.get())) {
        return SemanticType::ref(resolveType(ref->inner, context), ref->isMut);
    }

    if (auto *array = dynamic_cast<const ArrayType*>(node.get())) {
        TypePtr element = resolveType(array->elementType, context);
        long long length = calculateConstExpression(array->size, SemanticType::usize(), context);
        return SemanticType::array(element, length);
    }

    if (auto *path = dynamic_cast<const TypePath*>(node.get())) {
        if (path->segments.size() != 1) {
            fail(path->line, "wrong type path");
        }
        const auto &seg = path->segments[0];
        const std::string &name = seg.name;

        if (TypePtr primitive = makePrimitiveByName(name)) {
            // 是基本类型之一
            if (!seg.genericArgs.empty()) {
                fail(path->line, "primitive type '" + name + "' do not take type arguments");
            }
            return primitive;
        }

        if (name == "Box" || name == "Vec") {
            if (seg.genericArgs.size() != 1) {
                fail(path->line, name + " requires exactly one type argument");
            }
            TypePtr inner = resolveType(seg.genericArgs[0], context);
            return name == "Box" ? SemanticType::box(inner) : SemanticType::vec(inner);
        }

        if (name == "Self") {
            if (context.self == nullptr) {
                fail(path->line, "self outside of a struct or impl");
            }
            if (!seg.genericArgs.empty()) {
                fail(path->line, "self do not take type arguments");
            }
            return SemanticType::structType(context.self->name);
        }

        // only struct left
        if (table.findStruct(name) == nullptr) {
            fail(path->line, "undefined type '" + name + "'");
        }
        if (!seg.genericArgs.empty()) {
            fail(path->line, "struct '" + name + "' do not take type arguments");
        }
        return SemanticType::structType(name);
    }

    fail(node->line, "unsupported type");
    return nullptr;
}


void ItemChecker::calculateAllConsts() {
    for (auto &p : table.consts) {
        calculateConst(*p.second);
    }
    for (auto &c : table.associatedConsts) {
        calculateConst(*c);
    }
}


void ItemChecker::calculateConst(ConstInfo &c) {
    if (c.state == ConstInfo::State::Done) return;
    if (c.state == ConstInfo::State::Processing) {
        fail(c.line, "cyclic constant dependency");
    }
    c.state = ConstInfo::State::Processing;

    Context context{c.owner};
    c.type = resolveType(c.node->type, context);
    if (!c.type->isInteger() && c.type->kind != TypeKind::BOOL) {
        fail(c.line, "constant '" + c.name + "' must be an integer or bool");
    }

    c.value = calculateConstExpression(c.node->value, c.type, context);
    c.state = ConstInfo::State::Done;
}


long long ItemChecker::calculateConstExpression(const ASTNodePtr &node, const TypePtr &expected, const Context &context) {
    if (auto *i = dynamic_cast<const IntLiteral*>(node.get())) {
        if (!expected->isInteger()) {
            fail(i->line, "expected type mismatch");
        }
        if (!i->suffix.empty() && !sameType(makePrimitiveByName(i->suffix), expected)) {
            fail(i->line, "literal suffix '" + i->suffix + "' does not match the expected type");
        }
        return i->value;
    }

    if (auto *b = dynamic_cast<const BoolLiteral*>(node.get())) {
        if (expected->kind != TypeKind::BOOL) {
            fail(b->line, "expected type mismatch");
        }
        return b->value ? 1 : 0;
    }

    if (auto *u = dynamic_cast<const UnaryExpression*>(node.get())) {
        if (u->op != "-") {
            fail(u->line, "not a constant expression");
        }
        if (!expected->isSigned()) {
            fail(u->line, "cannot negate a constant of an unsigned type");
        }
        return -calculateConstExpression(u->operand, expected, context);
    }

    if (auto *i = dynamic_cast<const Identifier*>(node.get())) {
        for (const auto &seg : i->segments) {
            if (!seg.genericArgs.empty()) {
                fail(i->line, "constant path do not take type arguments");
            }
        }

        // 顶层， self，struct
        ConstInfo *target = nullptr;
        if (i->segments.size() == 1) {
            target = table.findConst(i->segments[0].name);
        }
        else if (i->segments.size() == 2) {
            const std::string &typeName = i->segments[0].name;
            StructInfo *owner = (typeName == "Self") ? context.self : table.findStruct(typeName);
            if (owner != nullptr) {
                auto it = owner->consts.find(i->segments[1].name);
                if (it != owner->consts.end()) target = it->second;
            }
        }

        if (target == nullptr) {
            fail(i->line, "error");
        }

        calculateConst(*target);
        if (!sameType(target->type, expected)) {
            fail(i->line, "error");
        }
        return target->value;
    }

    fail(node->line, "not a constant expression");
    return 0;
}


void ItemChecker::checkDerives() {
    for (const auto &p : table.structs) {
        const StructInfo &s = *p.second;
        for (const auto &d : s.derives) {
            for (const auto &f : s.fields) {
                if (!support(f.type, d)) {
                    fail(s.line, "field '" + f.name + "' does not support derive(" + d + ")");
                }
            }
        }
    }
}


bool ItemChecker::support(const TypePtr &t, const std::string &derive) const {
    switch (t->kind) {
        case TypeKind::I32:
        case TypeKind::U32:
        case TypeKind::ISIZE:
        case TypeKind::USIZE:
        case TypeKind::BOOL:
        case TypeKind::UNIT:
        case TypeKind::NEVER: {
            return true;
        }
        case TypeKind::STRUCT: {
            return table.findStruct(t->structName)->hasDerive(derive);
        }
        case TypeKind::ARRAY: {
            return support(t->element, derive);
        }
        case TypeKind::REF: {
            if (derive == "Copy" || derive == "Clone") return !t->isMut;
            return support(t->element, derive);
        }
        case TypeKind::BOX:
        case TypeKind::VEC: {
            if (derive == "Copy") return false;
            return support(t->element, derive);
        }
    }
    return false;
}


// 0: unprocessed, 1: processing, 2: done
void ItemChecker::checkAllStructCycles() {
    std::map<std::string, int> status;
    for (auto &p : table.structs) {
        if (status[p.first] == 0) {
            checkStructCycle(*p.second, status);
        }
    }
}


void ItemChecker::checkStructCycle(const StructInfo &s, std::map<std::string, int> &status) {
    status[s.name] = 1;
    for (const auto &f : s.fields) {
        TypePtr t = f.type;
        while (t->kind == TypeKind::ARRAY) {
            t = t->element;
        }
        if (t->kind != TypeKind::STRUCT) continue; 

        if (status[t->structName] == 1) {
            fail(s.line, "struct '" + s.name + "' has infinite cycle");
        } 
        else if (status[t->structName] == 0) {
            checkStructCycle(*table.findStruct(t->structName), status);
        }
    }
    status[s.name] = 2;
}


void ItemChecker::checkMain() {
    FunctionInfo *m = table.findFunction("main");
    if (m == nullptr) {
        fail(0, "missing main function");
    }
    if (!m->params.empty()) {
        fail(m->line, "main cannot have parameters");
    }
    if (m->node->hasGenericParams) {
        fail(m->line, "main cannot have generic parameters");
    }
    if (m->returnType->kind != TypeKind::UNIT) {
        fail(m->line, "main must return ()");
    }
}