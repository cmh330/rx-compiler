#include "ASTToIR.h"
#include "../AST/Expression.h"
#include "../AST/Statement.h"
#include <cstdint>
#include <stdexcept>
#include <algorithm>


void ASTToIR::declareBuiltins() {
    ir.module.declares.push_back({"get_i32", IRType::I32, {}});
    ir.module.declares.push_back({"print_i32", IRType::Void, {IRType::I32}});
    ir.module.declares.push_back({"println_i32", IRType::Void, {IRType::I32}});
    ir.module.declares.push_back({"__rx_alloc", IRType::Ptr, {IRType::I32, IRType::I32}});
    ir.module.declares.push_back({"memcpy", IRType::Ptr, {IRType::Ptr, IRType::Ptr, IRType::I32}});
}


void ASTToIR::genEntry() {
    ir.newFunction("main", IRType::I32);
    ir.newCall("rx.main", IRType::Void, {});
    ir.newRet(Value::makeConst(IRType::I32, 0));
}


Module ASTToIR::generate() {
    declareBuiltins();

    for (auto &entry : table.functions) {
        FunctionInfo *f = entry.second.get();
        if (f->isBuiltin || f->node == nullptr) continue;
        genFunction(f);
    }

    for (const auto &entry : table.associatedFunctions) {
        FunctionInfo *f = entry.get();
        genFunction(f);
    }

    for (int i = 0; i < cloneStructs.size(); ++i) {
        StructInfo *s = cloneStructs[i];

        ir.newFunction("rx.clone.struct." + s->name, IRType::Void, {{IRType::Ptr, "source"}, {IRType::Ptr, "dest"}});

        Value sourcePtr = Value::makeReg(IRType::Ptr, "source");
        Value destinationPtr = Value::makeReg(IRType::Ptr, "dest");
        TypeLayout layout = getLayout(SemanticType::structType(s->name));

        for (int j = 0; j < s->fields.size(); ++j) {
            Value offset = Value::makeConst(IRType::I32, layout.fieldOffsets[j]);
            Value sourceField = ir.newGep(sourcePtr, offset);
            Value destField = ir.newGep(destinationPtr, offset);

            genCloneInto(s->fields[j].type, sourceField, destField);
        }

        ir.newRet();
    }

    for (int i = 0; i < equalStructs.size(); ++i) {
        StructInfo *s = equalStructs[i];

        ir.newFunction("rx.eq.struct." + s->name, IRType::I1, {{IRType::Ptr, "left"}, {IRType::Ptr, "right"}});

        Value leftPtr = Value::makeReg(IRType::Ptr, "left");
        Value rightPtr = Value::makeReg(IRType::Ptr, "right");
        TypeLayout layout = getLayout(SemanticType::structType(s->name));
        int failBlock = ir.newBlock("eq.fail");

        for (int j = 0; j < s->fields.size(); ++j) {
            Value offset = Value::makeConst(IRType::I32, layout.fieldOffsets[j]);
            Value leftField = ir.newGep(leftPtr, offset);
            Value rightField = ir.newGep(rightPtr, offset);

            Value equal = genEqual(s->fields[j].type, leftField, rightField);

            int nextBlock = ir.newBlock("eq.next");
            ir.newCondBr(equal, nextBlock, failBlock);
            ir.setBlock(nextBlock);
        }

        ir.newRet(Value::makeConst(IRType::I1, 1));

        ir.setBlock(failBlock);
        ir.newRet(Value::makeConst(IRType::I1, 0));
    }

    genEntry();
    return ir.module;
}


void ASTToIR::genFunction(FunctionInfo *f) {
    currentOwner = f->owner;
    currentReturnType = f->returnType;
    returnSlot = Slot{};
    bool returnsAggregate = (f->returnType->kind == TypeKind::STRUCT || f->returnType->kind == TypeKind::ARRAY || f->returnType->kind == TypeKind::VEC);
    IRType retType = returnsAggregate ? IRType::Void : toIRType(f->returnType);

    std::vector<ParamInfo> allParams = getAllParams(f);
    std::vector<Param> params;
    if (returnsAggregate) {
        params.push_back({IRType::Ptr, "ret.addr"});
        Value ptr = Value::makeReg(IRType::Ptr, "ret.addr");
        returnSlot = Slot{ptr, f->returnType};
    }

    for (const ParamInfo &p : allParams) {
        bool isAggregate = (p.type->kind == TypeKind::STRUCT || p.type->kind == TypeKind::ARRAY || p.type->kind == TypeKind::VEC);
        IRType t = isAggregate ? IRType::Ptr : toIRType(p.type);
        if (t == IRType::Void) {
            throw std::runtime_error("genFunction: unit-typed parameter not supported yet");
        }
        params.push_back({t, p.name + ".arg"});
    }

    ir.newFunction(getFunctionName(f), retType, params);
    scopes.clear();
    loops.clear();
    pushScope();

    for (const ParamInfo &p : allParams) {
        if (p.type->kind == TypeKind::STRUCT || p.type->kind == TypeKind::ARRAY || p.type->kind == TypeKind::VEC) {
            Value ptr = Value::makeReg(IRType::Ptr, p.name + ".arg");
            declareVariable(p.name, Slot{ptr, p.type});
            continue;
        }

        IRType t = toIRType(p.type);
        Value ptr = ir.newAlloca(t, p.name);
        ir.newStore(Value::makeReg(t, p.name + ".arg"), ptr);
        declareVariable(p.name, Slot{ptr, p.type});
    }

    if (returnsAggregate) {
        bool ok = genAggregateInto(f->node->body.get(), returnSlot);
        popScope();

        if (ok) ir.newRet();
        else ir.newUnreachable();
        return;
    }

    Value result = genExpression(f->node->body.get(), currentReturnType);
    popScope();
    if (retType == IRType::Void) ir.newRet();
    else if (result.type == IRType::Void) ir.newUnreachable();
    else ir.newRet(result);
}


TypePtr ASTToIR::getType(const ASTNode *node) {
    auto it = table.exprTypes.find(node);
    if (it == table.exprTypes.end()) {
        throw std::runtime_error("getType: no type recorded for this node");
    }
    return it->second;
}


Value ASTToIR::genExpression(const ASTNode *node, const TypePtr &expected) {
    // 引用转换
    if (expected != nullptr && expected->kind == TypeKind::REF) {
        TypePtr actual = getType(node);
        if (actual->kind == TypeKind::REF && !sameType(actual->element, expected->element)) {
            return genAggregateSource(node, expected->element);
        }
    }

    if (dynamic_cast<const CallExpression*>(node) == nullptr && dynamic_cast<const MethodCallExpression*>(node) == nullptr) {
        TypePtr type = getType(node);
        if (type->kind == TypeKind::ARRAY || type->kind == TypeKind::STRUCT || type->kind == TypeKind::VEC) {
            return genAggregateSource(node, type);
        }
    }

    if (auto *i = dynamic_cast<const IntLiteral*>(node)) {
        int32_t v = static_cast<int32_t>(static_cast<uint32_t>(i->value));
        return Value::makeConst(toIRType(getType(node)), v);
    }

    if (auto *b = dynamic_cast<const BoolLiteral*>(node)) {
        return Value::makeConst(IRType::I1, b->value ? 1 : 0);
    }

    if (dynamic_cast<const UnitLiteral*>(node)) {
        return Value();
    }

    if (auto *u = dynamic_cast<const UnaryExpression*>(node)) {
        bool twice = (u->op == "&&" || u->op == "&&mut");
        if (u->op == "&" || u->op == "&mut" || twice) {
            const ASTNode *operand = u->operand.get();
            Value ptr;
            auto *arr = dynamic_cast<const Array*>(operand);
            auto *repeat = dynamic_cast<const ArrayRepeat*>(operand);

            if (isPlace(operand)) {
                ptr = genPlace(operand).ptr;
            }
            else if (auto *st = dynamic_cast<const StructExpression*>(operand)) {
                std::vector<Value> fieldValues;
                if (!collectStructValues(st, fieldValues)) {
                    return Value();
                }

                TypePtr type = getType(operand);
                TypeLayout layout = getLayout(type);
                ptr = ir.newAlloca(IRType::I8, "borrow", layout.size, layout.align);

                int index = 0;
                storeStructValues(st, Slot{ptr, type}, fieldValues, index);
            }
            else if (arr != nullptr || repeat != nullptr) {
                std::vector<Value> elementValues;
                if (!collectArrayValues(arr, repeat, elementValues)) {
                    return Value();
                }

                TypePtr type = getType(operand);
                TypeLayout layout = getLayout(type);
                ptr = ir.newAlloca(IRType::I8, "borrow", layout.size, layout.align);
                storeArrayValues(Slot{ptr, type}, repeat != nullptr, elementValues);
            }
            else if (getType(operand)->kind == TypeKind::VEC || getType(operand)->kind == TypeKind::ARRAY || getType(operand)->kind == TypeKind::STRUCT) {
                // like &Vec::<i32>::new()
                TypePtr type = getType(operand);
                TypeLayout layout = getLayout(type);
                ptr = ir.newAlloca(IRType::I8, "borrow", layout.size, layout.align);

                if (!genAggregateInto(operand, Slot{ptr, type})) {
                    return Value();
                }
            }
            else {
                // 临时值
                Value v = genExpression(operand);
                TypePtr type = getType(operand);
                if (type->kind == TypeKind::NEVER || type->kind == TypeKind::UNIT) {
                    return Value();
                }

                ptr = ir.newAlloca(toIRType(type), "borrow");
                ir.newStore(v, ptr);
            }

            if (!twice || ptr.type == IRType::Void) {
                return ptr;
            }

            // && and &&mut
            Value outer = ir.newAlloca(IRType::Ptr, "borrow");
            ir.newStore(ptr, outer);
            return outer;
        }

        if (u->op == "*") {
            Slot slot = genPlace(node);
            if (slot.type->kind == TypeKind::NEVER || slot.type->kind == TypeKind::UNIT) {
                return Value();
            }
            return ir.newLoad(toIRType(slot.type), slot.ptr);
        }

        if (u->op != "-" && u->op != "!") {
            throw std::runtime_error("genExpression: unary operator " + u->op + " not supported yet");
        }

        Value v = genExpression(u->operand.get());
        TypePtr type = getType(node);
        if (type->kind == TypeKind::NEVER) return Value();

        IRType irType = toIRType(type);
        if (v.type == IRType::Ptr) {
            v = ir.newLoad(irType, v);
        }

        if (u->op == "-") {
            return ir.newBinary(Op::Sub, irType, Value::makeConst(irType, 0), v);
        }

        Value mask = Value::makeConst(irType, irType == IRType::I1 ? 1 : -1);
        return ir.newBinary(Op::Xor, irType, v, mask);
    }

    if (auto *b = dynamic_cast<const BinaryExpression*>(node)) {
        if (b->op == "&&" || b->op == "||") {
            Value left = genExpression(b->left.get());
            if (getType(b->left.get())->kind == TypeKind::NEVER) {
                return Value();
            }

            Value slot = ir.newAlloca(IRType::I1, "logic");
            ir.newStore(left, slot);

            int rightBlock = ir.newBlock("logic.right");
            int endBlock = ir.newBlock("logic.end");

            if (b->op == "&&") {
                ir.newCondBr(left, rightBlock, endBlock);
            } else {
                ir.newCondBr(left, endBlock, rightBlock);
            }

            ir.setBlock(rightBlock);
            Value right = genExpression(b->right.get());
            if (getType(b->right.get())->kind == TypeKind::NEVER) {
                ir.newUnreachable();
            } else {
                ir.newStore(right, slot);
                ir.newBr(endBlock);
            }

            ir.setBlock(endBlock);
            return ir.newLoad(IRType::I1, slot);
        }

        if (b->op == "==" || b->op == "!=") {
            TypePtr type = getType(b->left.get());
            while (type->kind == TypeKind::REF) {
                type = type->element;
            }

            if (type->kind == TypeKind::ARRAY || type->kind == TypeKind::STRUCT ||
                type->kind == TypeKind::BOX || type->kind == TypeKind::VEC) {
                Value leftPtr = genAggregateSource(b->left.get(), type);
                if (leftPtr.type == IRType::Void) return Value();

                Value rightPtr = genAggregateSource(b->right.get(), type);
                if (rightPtr.type == IRType::Void) return Value();

                Value equal = genEqual(type, leftPtr, rightPtr);
                if (b->op == "==") return equal;
                else return ir.newBinary(Op::Xor, IRType::I1, equal, Value::makeConst(IRType::I1, 1));
            }
        }

        Value left = genExpression(b->left.get());
        if (getType(b->left.get())->kind == TypeKind::NEVER) {
            return Value();
        }

        bool isCompare = (b->op == "==" || b->op == "!=" || b->op == "<" || b->op == "<=" || b->op == ">" || b->op == ">=");
        TypePtr type = isCompare ? getType(b->left.get()) : getType(node);

        Value right = genExpression(b->right.get(), isCompare ? type : nullptr);
        if (getType(b->right.get())->kind == TypeKind::NEVER) {
            return Value();
        }
        if (isCompare) {
            while (type->kind == TypeKind::REF) {
                type = type->element;
                IRType irType = toIRType(type);
                left = ir.newLoad(irType, left);
                right = ir.newLoad(irType, right);
            }

            if (!type->isInteger() && type->kind != TypeKind::BOOL) {
                throw std::runtime_error("genExpression: only scalar comparisons supported yet");
            }
        }
        else {
            TypePtr leftType = getType(b->left.get());
            if (leftType->kind == TypeKind::REF) {
                left = ir.newLoad(toIRType(leftType->element), left);
            }

            TypePtr rightType = getType(b->right.get());
            if (rightType->kind == TypeKind::REF) {
                right = ir.newLoad(toIRType(rightType->element), right);
            }
        }
        return genBinary(b->op, type, left, right);
    }

    if (auto *block = dynamic_cast<const BlockExpression*>(node)) {
        pushScope();
        for (const ASTNodePtr &s : block->statements) {
            if (!genStatement(s.get())) {
                popScope();
                return Value();
            }
        }
        Value result;
        if (block->tail != nullptr) result = genExpression(block->tail.get());
        popScope();
        return result;
    }

    if (auto *c = dynamic_cast<const CallExpression*>(node)) {
        auto *path = dynamic_cast<const Identifier*>(c->function.get());

        if (path != nullptr && path->segments.size() == 2 &&
            path->segments[0].name == "Box" && path->segments[1].name == "new") {
            const ASTNode *arg = c->args[0].get();
            auto *st = dynamic_cast<const StructExpression*>(arg);
            Value v;
            Value sourcePtr;
            std::vector<Value> fieldValues;

            auto *arr = dynamic_cast<const Array*>(arg);
            auto *repeat = dynamic_cast<const ArrayRepeat*>(arg);
            std::vector<Value> elementValues;

            if (st != nullptr) {
                if (!collectStructValues(st, fieldValues)) {
                    return Value();
                }
            }
            else if (arr != nullptr || repeat != nullptr) {
                if (!collectArrayValues(arr, repeat, elementValues)) {
                    return Value();
                }
            }
            else {
                TypePtr argType = getType(arg);
                if (argType->kind == TypeKind::STRUCT || argType->kind == TypeKind::ARRAY || argType->kind == TypeKind::VEC) {
                    if (isPlace(arg)) {
                        Slot source = genPlace(arg);
                        if (source.type->kind == TypeKind::NEVER) return Value();
                        sourcePtr = source.ptr;
                    }
                    else {
                        TypeLayout argLayout = getLayout(argType);
                        sourcePtr = ir.newAlloca(IRType::I8, "box.tmp", argLayout.size, argLayout.align);
                        if (!genAggregateInto(arg, Slot{sourcePtr, argType})) {
                            return Value();
                        }
                    }
                }
                else {
                    v = genExpression(arg, getType(node)->element);
                    if (argType->kind == TypeKind::NEVER) {
                        return Value();
                    }
                }
            }

            TypePtr inner = getType(node)->element;
            TypeLayout layout = getLayout(inner);
            Value size = Value::makeConst(IRType::I32, layout.size);
            Value align = Value::makeConst(IRType::I32, layout.align);
            Value ptr = ir.newCall("__rx_alloc", IRType::Ptr, {size, align});

            if (st != nullptr) {
                int index = 0;
                storeStructValues(st, Slot{ptr, inner}, fieldValues, index);
            }
            else if (arr != nullptr || repeat != nullptr) {
                storeArrayValues(Slot{ptr, inner}, repeat != nullptr, elementValues);
            }
            else if (inner->kind == TypeKind::STRUCT || inner->kind == TypeKind::ARRAY || inner->kind == TypeKind::VEC) {
                ir.newCall("memcpy", IRType::Ptr, {ptr, sourcePtr, size});
            }
            else {
                ir.newStore(v, ptr);
            }
            return ptr;
        }

        if (path != nullptr && path->segments.size() == 2 &&
            path->segments[0].name == "Vec" && path->segments[1].name == "new") {
            TypePtr type = getType(node);
            TypeLayout layout = getLayout(type);
            Value ptr = ir.newAlloca(IRType::I8, "vec.tmp", layout.size, layout.align);

            Value zero = Value::makeConst(IRType::I32, 0);
            ir.newStore(Value::makeConst(IRType::Ptr, 0), ptr);

            // initialize len(0)
            Value lenOffset = Value::makeConst(IRType::I32, layout.fieldOffsets[1]);
            Value lenPtr = ir.newGep(ptr, lenOffset);
            ir.newStore(zero, lenPtr);

            // initialize capacity(0)
            Value capacityOffset = Value::makeConst(IRType::I32, layout.fieldOffsets[2]);
            Value capacityPtr = ir.newGep(ptr, capacityOffset);
            ir.newStore(zero, capacityPtr);

            return ptr;
        }

        if (path != nullptr && path->segments.size() == 2 && path->segments[0].name == "Vec") {
            const std::string &method = path->segments[1].name;

            if (method == "len" || method == "is_empty" || method == "push" || method == "remove") {
                const ASTNodePtr &object = c->args[0];
                if (getType(object.get())->kind == TypeKind::NEVER) {
                    genExpression(object.get());
                    return Value();
                }

                std::vector<ASTNodePtr> args;
                if (c->args.size() == 2) {
                    args.push_back(c->args[1]);
                }

                MethodCallExpression call(c->line, object, method, args);
                return genExpression(&call);
            }
        }

        if (path == nullptr) {
            throw std::runtime_error("genExpression: expected a function path");
        }

        if (path->segments.size() == 2 && path->segments[1].name == "clone") {
            const std::string &typeName = path->segments[0].name;
            if (typeName == "Box" || typeName == "Vec") {
                return genAggregateClone(c->args[0].get(), getType(node));
            }

            StructInfo *owner = (typeName == "Self") ? currentOwner : table.findStruct(typeName);
            if (owner != nullptr && owner->hasDerive("Clone") && owner->methods.count("clone") == 0) {
                return genAggregateClone(c->args[0].get(), getType(node));
            }
        }

        FunctionInfo *f = nullptr;
        if (path->isSimple()) {
            f = table.findFunction(path->name);
        }
        else if (path->segments.size() == 2) {
            const std::string &typeName = path->segments[0].name;
            StructInfo *owner = (typeName == "Self") ? currentOwner : table.findStruct(typeName);

            if (owner != nullptr) {
                auto it = owner->methods.find(path->segments[1].name);
                if (it != owner->methods.end()) {
                    f = it->second;
                }
            }
        }

        if (f == nullptr) {
            throw std::runtime_error("genExpression: function not found: " + path->name);
        }

        std::vector<ParamInfo> allParams = getAllParams(f);
        std::vector<Value> args;
        for (int i = 0; i < c->args.size(); ++i) {
            const ASTNode *arg = c->args[i].get();
            TypePtr type = getType(arg);
            bool isAggregate = (type->kind == TypeKind::STRUCT || type->kind == TypeKind::ARRAY || type->kind == TypeKind::VEC);

            // 已有变量、字段、下标等需要按值传递，先复制到别的地方
            if (isAggregate && isPlace(arg)) {
                TypeLayout layout = getLayout(type);
                Value ptr = ir.newAlloca(IRType::I8, "arg.tmp", layout.size, layout.align);
                if (!genAggregateInto(arg, Slot{ptr, type})) return Value();
                args.push_back(ptr);
            }
            else {
                Value v = genExpression(arg, allParams[i].type);
                if (type->kind == TypeKind::NEVER || v.type == IRType::Void) return Value();
                args.push_back(v);
            }
        }

        TypePtr resultType = f->returnType;
        if (resultType->kind == TypeKind::STRUCT || resultType->kind == TypeKind::ARRAY || resultType->kind == TypeKind::VEC) {
            TypeLayout layout = getLayout(resultType);
            Value ptr = ir.newAlloca(IRType::I8, "ret.tmp", layout.size, layout.align);

            args.insert(args.begin(), ptr);
            ir.newCall(getFunctionName(f), IRType::Void, args);
            return ptr;
        }
        return ir.newCall(getFunctionName(f), toIRType(f->returnType), args);
    }

    if (auto *i = dynamic_cast<const Identifier*>(node)) {
        ConstInfo *c = nullptr;

        if (i->isSimple()) {
            Slot *slot = findVariable(i->name);
            if (slot != nullptr) {
                if (slot->type->kind == TypeKind::UNIT) {
                    return Value();
                }
                return ir.newLoad(toIRType(slot->type), slot->ptr);
            }
            c = table.findConst(i->name);
        } 
        else if (i->segments.size() == 2) {
            // 关联常量
            const std::string &typeName = i->segments[0].name;
            StructInfo *owner = (typeName == "Self") ? currentOwner : table.findStruct(typeName);
            if (owner != nullptr) {
                auto it = owner->consts.find(i->segments[1].name);
                if (it != owner->consts.end()) {
                    c = it->second;
                }
            }
        }

        if (c != nullptr) {
            IRType irType = toIRType(c->type);
            int32_t value = static_cast<int32_t>(static_cast<uint32_t>(c->value));
            return Value::makeConst(irType, value);
        }

        throw std::runtime_error("genExpression: identifier not supported yet: " + i->name);
    }

    if (auto *i = dynamic_cast<const IfExpression*>(node)) {
        IRType irType = toIRType(getType(node));
        bool hasValue = (irType != IRType::Void);
        Value slot;
        if (hasValue) slot = ir.newAlloca(irType, "if");

        Value condition = genExpression(i->condition.get());
        if (getType(i->condition.get())->kind == TypeKind::NEVER) {
            return Value();
        }

        bool hasElse = (i->elseBranch != nullptr);
        int thenBlock = ir.newBlock("if.then");
        int elseBlock = hasElse ? ir.newBlock("if.else") : -1;
        int endBlock = ir.newBlock("if.end");
        ir.newCondBr(condition, thenBlock, hasElse ? elseBlock : endBlock);

        ir.setBlock(thenBlock);
        Value thenValue = genExpression(i->thenBranch.get(), getType(node));
        if (hasValue && thenValue.type != IRType::Void) ir.newStore(thenValue, slot);
        ir.newBr(endBlock);

        if (hasElse) {
            ir.setBlock(elseBlock);
            Value elseValue = genExpression(i->elseBranch.get(), getType(node));
            if (hasValue && elseValue.type != IRType::Void) ir.newStore(elseValue, slot);
            ir.newBr(endBlock);
        }

        ir.setBlock(endBlock);
        if (hasValue) return ir.newLoad(irType, slot);
        else return Value();
    }

    if (auto *a = dynamic_cast<const AssignmentExpression*>(node)) {
        auto *st = dynamic_cast<const StructExpression*>(a->value.get());
        if (a->op == "=" && st != nullptr) {
            std::vector<Value> fieldValues;
            if (!collectStructValues(st, fieldValues)) {
                return Value();
            }

            Slot slot = genPlace(a->target.get());
            if (slot.type->kind == TypeKind::NEVER) {
                return Value();
            }

            int index = 0;
            storeStructValues(st, slot, fieldValues, index);
            return Value();
        }

        const ASTNode *value = a->value.get();
        auto *arr = dynamic_cast<const Array*>(value);
        auto *repeat = dynamic_cast<const ArrayRepeat*>(value);
        if (a->op == "=" && (arr != nullptr || repeat != nullptr)) {
            std::vector<Value> elementValues;
            if (!collectArrayValues(arr, repeat, elementValues)) {
                return Value();
            }

            Slot slot = genPlace(a->target.get());
            if (slot.type->kind == TypeKind::NEVER) {
                return Value();
            }

            storeArrayValues(slot, repeat != nullptr, elementValues);
            return Value();
        }

        TypePtr rightType = getType(value);
        if (a->op == "=" && (rightType->kind == TypeKind::STRUCT || rightType->kind == TypeKind::ARRAY || rightType->kind == TypeKind::VEC)) {
            TypeLayout layout = getLayout(rightType);
            Value temp = ir.newAlloca(IRType::I8, "assign.tmp", layout.size, layout.align);

            if (!genAggregateInto(value, Slot{temp, rightType})) {
                return Value();
            }

            Slot slot = genPlace(a->target.get());
            if (slot.type->kind == TypeKind::NEVER) {
                return Value();
            }

            Value size = Value::makeConst(IRType::I32, layout.size);
            ir.newCall("memcpy", IRType::Ptr, {slot.ptr, temp, size});
            return Value();
        }

        Value right = genExpression(value, a->op == "=" ? getType(a->target.get()) : nullptr);
        if (rightType->kind == TypeKind::NEVER) {
            return Value();
        }

        Slot slot = genPlace(a->target.get());
        if (slot.type->kind == TypeKind::NEVER || slot.type->kind == TypeKind::UNIT) {
            return Value();
        }

        if (a->op != "=") {
            Value old = ir.newLoad(toIRType(slot.type), slot.ptr);
            if (rightType->kind == TypeKind::REF) {
                right = ir.newLoad(toIRType(rightType->element), right);
            }
            right = genBinary(a->op.substr(0, a->op.size() - 1), slot.type, old, right);
        }
        ir.newStore(right, slot.ptr);
        return Value();
    }

    if (auto *w = dynamic_cast<const WhileExpression*>(node)) {
        int condBlock = ir.newBlock("while.cond");
        ir.newBr(condBlock);

        ir.setBlock(condBlock);
        Value condition = genExpression(w->condition.get());
        if (getType(w->condition.get())->kind == TypeKind::NEVER) {
            return Value();
        }

        int bodyBlock = ir.newBlock("while.body");
        int endBlock = ir.newBlock("while.end");
        ir.newCondBr(condition, bodyBlock, endBlock);

        ir.setBlock(bodyBlock);
        loops.push_back({condBlock, endBlock, Value(), false});
        genExpression(w->body.get());
        loops.pop_back();
        ir.newBr(condBlock);

        ir.setBlock(endBlock);
        return Value();
    }

    if (auto *l = dynamic_cast<const LoopExpression*>(node)) {
        IRType irType = toIRType(getType(node));
        bool hasValue = (irType != IRType::Void);
        Value slot;
        if (hasValue) slot = ir.newAlloca(irType, "loop");

        int bodyBlock = ir.newBlock("loop.body");
        int endBlock = ir.newBlock("loop.end");
        ir.newBr(bodyBlock);

        ir.setBlock(bodyBlock);
        loops.push_back({bodyBlock, endBlock, slot, hasValue, getType(node)});
        genExpression(l->body.get());
        loops.pop_back();
        ir.newBr(bodyBlock);

        ir.setBlock(endBlock);
        if (hasValue) return ir.newLoad(irType, slot);
        else return Value();
    }

    if (auto *b = dynamic_cast<const BreakExpression*>(node)) {
        LoopContext context = loops.back();

        if (b->value != nullptr) {
            const ASTNode *value = b->value.get();
            TypePtr type = getType(value);
            if (type->kind == TypeKind::NEVER) {
                genExpression(value);
                return Value();
            }
            if (context.hasValue && (type->kind == TypeKind::ARRAY || type->kind == TypeKind::STRUCT || type->kind == TypeKind::VEC)) {
                if (!genAggregateInto(value, Slot{context.slot, type})) {
                    return Value();
                }
            }
            else {
                Value v = genExpression(value, context.resultType);
                if (context.hasValue && v.type != IRType::Void) {
                    ir.newStore(v, context.slot);
                }
            }
        }

        ir.newBr(context.breakBlock);
        ir.setBlock(ir.newBlock("neverReached"));
        return Value();
    }

    if (dynamic_cast<const ContinueExpression*>(node)) {
        ir.newBr(loops.back().continueBlock);
        ir.setBlock(ir.newBlock("neverReached"));
        return Value();
    }

    if (auto *r = dynamic_cast<const ReturnExpression*>(node)) {
        if (returnSlot.type != nullptr) {
            bool ok = genAggregateInto(r->value.get(), returnSlot);
            if (ok) ir.newRet();
            else ir.newUnreachable();

            ir.setBlock(ir.newBlock("neverReached"));
            return Value();
        }

        if (r->value == nullptr) {
            ir.newRet();
        }

        else {
            Value v = genExpression(r->value.get(), currentReturnType);
            if (getType(r->value.get())->kind == TypeKind::NEVER) {
                ir.newUnreachable();
            }
            else if (v.type == IRType::Void) {
                ir.newRet();
            }
            else {
                ir.newRet(v);
            }
        }

        ir.setBlock(ir.newBlock("neverReached"));
        return Value();
    }

    if (auto *c = dynamic_cast<const CastExpression*>(node)) {
        Value v = genExpression(c->operand.get());
        TypePtr type = getType(node);
        if (type->kind == TypeKind::NEVER) return Value();

        IRType targetType = toIRType(type);
        if (v.type == targetType) return v;

        if (v.type == IRType::I1 && targetType == IRType::I32) {
            return ir.newZExt(targetType, v);
        }

        throw std::runtime_error("genExpression: cast not supported yet");
    }

    if (dynamic_cast<const FieldAccessExpression*>(node) || dynamic_cast<const IndexExpression*>(node) != nullptr) {
        Slot slot = genPlace(node);
        if (slot.type->kind == TypeKind::NEVER || slot.type->kind == TypeKind::UNIT) {
            return Value();
        }
        return ir.newLoad(toIRType(slot.type), slot.ptr);
    }

    if (auto *m = dynamic_cast<const MethodCallExpression*>(node)) {
        const ASTNode *object = m->object.get();
        TypePtr objectType = getType(object);
        
        auto method = table.methodTargets.find(m);

        if (m->method == "clone" && method == table.methodTargets.end()) {
            TypePtr resultType = getType(node);

            if (resultType->isInteger() || resultType->kind == TypeKind::BOOL ||
                resultType->kind == TypeKind::UNIT || resultType->kind == TypeKind::REF) {
                Value v = genExpression(object);
                if (v.type == IRType::Void || resultType->kind == TypeKind::UNIT) {
                    return Value();
                }

                TypePtr type = objectType;
                while (!sameType(type, resultType)) {
                    if (type->kind != TypeKind::REF && type->kind != TypeKind::BOX) {
                        throw std::runtime_error("genExpression: unexpected clone receiver type");
                    }

                    type = type->element;
                    v = ir.newLoad(toIRType(type), v);
                }
                return v;
            }

            if (resultType->kind == TypeKind::ARRAY || resultType->kind == TypeKind::STRUCT ||
                resultType->kind == TypeKind::BOX || resultType->kind == TypeKind::VEC) {
                return genAggregateClone(object, resultType);
            }
        }

        TypePtr receiverType = objectType;
        int refs = 0;
        while (receiverType->kind == TypeKind::REF || receiverType->kind == TypeKind::BOX) {
            receiverType = receiverType->element;
            ++refs;
        }

        if (method != table.methodTargets.end()) {
            FunctionInfo *f = method->second;
            bool receiverIsPlace = isPlace(object);
            Value base;

            if (refs > 0) {
                base = genExpression(object);
                if (base.type == IRType::Void) return Value();

                for (int i = 1; i < refs; ++i) {
                    base = ir.newLoad(IRType::Ptr, base);
                }
            }
            else if (receiverIsPlace) {
                Slot slot = genPlace(object);
                if (slot.type->kind == TypeKind::NEVER) return Value();
                base = slot.ptr;
            }
            else if (dynamic_cast<const CallExpression*>(object) != nullptr|| dynamic_cast<const MethodCallExpression*>(object) != nullptr) {
                base = genExpression(object);
                if (base.type == IRType::Void) return Value();
            }
            else {
                // 结构体字面量
                TypeLayout layout = getLayout(receiverType);
                base = ir.newAlloca(IRType::I8, "self.tmp", layout.size, layout.align);
                if (!genAggregateInto(object, Slot{base, receiverType})) {
                    return Value();
                }
            }

            std::vector<Value> args;
            if (f->selfKind == SelfKind::Ref) {
                args.push_back(base);
            }
            else if (f->selfKind == SelfKind::Value) {
                if (refs > 0 || receiverIsPlace) {
                    TypeLayout layout = getLayout(receiverType);
                    Value ptr = ir.newAlloca(IRType::I8, "self.tmp", layout.size, layout.align);
                    Value size = Value::makeConst(IRType::I32, layout.size);
                    ir.newCall("memcpy", IRType::Ptr, {ptr, base, size});
                    base = ptr;
                }
                args.push_back(base);
            }
            else {
                throw std::runtime_error("genExpression: unsupported method receiver");
            }

            for (int i = 0; i < m->args.size(); ++i) {
                const ASTNode *arg = m->args[i].get();
                TypePtr type = f->params[i].type;

                if (type->kind == TypeKind::STRUCT || type->kind == TypeKind::ARRAY || type->kind == TypeKind::VEC) {
                    TypeLayout layout = getLayout(type);
                    Value ptr = ir.newAlloca(IRType::I8, "arg.tmp", layout.size, layout.align);
                    if (!genAggregateInto(arg, Slot{ptr, type})) return Value();
                    args.push_back(ptr);
                }
                else {
                    Value v = genExpression(arg, type);
                    if (getType(arg)->kind == TypeKind::NEVER) return Value();
                    args.push_back(v);
                }
            }

            TypePtr resultType = f->returnType;
            if (resultType->kind == TypeKind::STRUCT || resultType->kind == TypeKind::ARRAY || resultType->kind == TypeKind::VEC) {
                TypeLayout layout = getLayout(resultType);
                Value ptr = ir.newAlloca(IRType::I8, "ret.tmp", layout.size, layout.align);
                args.insert(args.begin(), ptr);
                ir.newCall(getFunctionName(f), IRType::Void, args);
                return ptr;
            }

            return ir.newCall(getFunctionName(f), toIRType(resultType), args);
        }

        if (receiverType->kind == TypeKind::VEC && (m->method == "len" || m->method == "is_empty")) {
            // vec.len & vec.is_empty
            Value base;
            if (refs == 0 && isPlace(object)) {
                Slot slot = genPlace(object);
                if (slot.type->kind == TypeKind::NEVER) return Value();
                base = slot.ptr;
            }
            else {
                base = genExpression(object);
                if (base.type == IRType::Void) return Value();

                for (int i = 1; i < refs; ++i) {
                    base = ir.newLoad(IRType::Ptr, base);
                }
            }

            TypeLayout layout = getLayout(receiverType);
            Value lenOffset = Value::makeConst(IRType::I32, layout.fieldOffsets[1]);
            Value lenPtr = ir.newGep(base, lenOffset);
            Value len = ir.newLoad(IRType::I32, lenPtr);

            if (m->method == "len") return len;

            Value zero = Value::makeConst(IRType::I32, 0);
            return ir.newBinary(Op::Eq, IRType::I32, len, zero);
        }

        if (receiverType->kind == TypeKind::VEC && m->method == "push") {
            // find vec's addr
            Value base;
            if (refs == 0 && isPlace(object)) {
                Slot slot = genPlace(object);
                if (slot.type->kind == TypeKind::NEVER) return Value();
                base = slot.ptr;
            }
            else {
                base = genExpression(object);
                if (base.type == IRType::Void) return Value();

                for (int i = 1; i < refs; ++i) {
                    base = ir.newLoad(IRType::Ptr, base);
                }
            }

            // calculate v
            const ASTNode *arg = m->args[0].get();
            if (getType(arg)->kind == TypeKind::NEVER) {
                genExpression(arg);
                return Value();
            }

            TypePtr elementType = receiverType->element;
            bool isAggregate = (elementType->kind == TypeKind::STRUCT || elementType->kind == TypeKind::ARRAY || elementType->kind == TypeKind::VEC);

            if (!isAggregate && !elementType->isInteger() && elementType->kind != TypeKind::BOOL &&
                elementType->kind != TypeKind::REF && elementType->kind != TypeKind::BOX) {
                throw std::runtime_error("genExpression: unsupported Vec push element type");
            }

            TypeLayout elementLayout = getLayout(elementType);
            Value value;
            Value temp;

            if (isAggregate) {
                temp = ir.newAlloca(IRType::I8, "push.tmp", elementLayout.size, elementLayout.align);
                if (!genAggregateInto(arg, Slot{temp, elementType})) {
                    return Value();
                }
            }
            else {
                value = genExpression(arg, elementType);
                if (value.type == IRType::Void) return Value();
            }

            // get len and capacity(可能要扩容)
            TypeLayout layout = getLayout(receiverType);
            Value lenOffset = Value::makeConst(IRType::I32, layout.fieldOffsets[1]);
            Value lenPtr = ir.newGep(base, lenOffset);
            Value len = ir.newLoad(IRType::I32, lenPtr);

            Value capacityOffset = Value::makeConst(IRType::I32, layout.fieldOffsets[2]);
            Value capacityPtr = ir.newGep(base, capacityOffset);
            Value capacity = ir.newLoad(IRType::I32, capacityPtr);

            Value stride = Value::makeConst(IRType::I32, elementLayout.size);
            Value align = Value::makeConst(IRType::I32, elementLayout.align);

            int growBlock = ir.newBlock("push.grow");
            int firstBlock = ir.newBlock("push.first");
            int resizeBlock = ir.newBlock("push.resize");
            int appendBlock = ir.newBlock("push.append");

            // append or resize
            Value full = ir.newBinary(Op::Eq, IRType::I32, len, capacity);
            ir.newCondBr(full, growBlock, appendBlock);

            ir.setBlock(growBlock);
            Value zero = Value::makeConst(IRType::I32, 0);
            Value first = ir.newBinary(Op::Eq, IRType::I32, capacity, zero);
            ir.newCondBr(first, firstBlock, resizeBlock);

            // 第一次分配，capacity = 4
            ir.setBlock(firstBlock);
            Value four = Value::makeConst(IRType::I32, 4);
            Value firstBytes = Value::makeConst(IRType::I32, 4 * elementLayout.size);
            Value firstData = ir.newCall("__rx_alloc", IRType::Ptr, {firstBytes, align});
            ir.newStore(firstData, base);
            ir.newStore(four, capacityPtr);
            ir.newBr(appendBlock);

            // double capacity, copy data
            ir.setBlock(resizeBlock);
            Value two = Value::makeConst(IRType::I32, 2);
            Value newCapacity = ir.newBinary(Op::Mul, IRType::I32, capacity, two);
            Value newBytes = ir.newBinary(Op::Mul, IRType::I32, newCapacity, stride);
            Value newData = ir.newCall("__rx_alloc", IRType::Ptr, {newBytes, align});

            Value oldData = ir.newLoad(IRType::Ptr, base);
            Value oldBytes = ir.newBinary(Op::Mul, IRType::I32, len, stride);
            ir.newCall("memcpy", IRType::Ptr, {newData, oldData, oldBytes});

            ir.newStore(newData, base);
            ir.newStore(newCapacity, capacityPtr);
            ir.newBr(appendBlock);

            // wirte in v, update len
            ir.setBlock(appendBlock);
            Value data = ir.newLoad(IRType::Ptr, base);
            Value offset = ir.newBinary(Op::Mul, IRType::I32, len, stride);
            Value elementPtr = ir.newGep(data, offset);
            if (isAggregate) {
                ir.newCall("memcpy", IRType::Ptr, {elementPtr, temp, stride});
            }
            else {
                ir.newStore(value, elementPtr);
            }

            Value one = Value::makeConst(IRType::I32, 1);
            Value newLen = ir.newBinary(Op::Add, IRType::I32, len, one);
            ir.newStore(newLen, lenPtr);
            return Value();
        }

        if (receiverType->kind == TypeKind::VEC && m->method == "remove") {
            // find addr
            Value base;
            if (refs == 0 && isPlace(object)) {
                Slot slot = genPlace(object);
                if (slot.type->kind == TypeKind::NEVER) return Value();
                base = slot.ptr;
            }
            else {
                base = genExpression(object);
                if (base.type == IRType::Void) return Value();

                for (int i = 1; i < refs; ++i) {
                    base = ir.newLoad(IRType::Ptr, base);
                }
            }

            // calculate index
            const ASTNode *indexNode = m->args[0].get();
            Value index = genExpression(indexNode);
            if (getType(indexNode)->kind == TypeKind::NEVER ||
                index.type == IRType::Void) {
                return Value();
            }

            TypePtr elementType = receiverType->element;
            bool isAggregate = (elementType->kind == TypeKind::STRUCT || elementType->kind == TypeKind::ARRAY || elementType->kind == TypeKind::VEC);
            if (!isAggregate && !elementType->isInteger() && elementType->kind != TypeKind::BOOL &&
                elementType->kind != TypeKind::REF && elementType->kind != TypeKind::BOX) {
                throw std::runtime_error("genExpression: unsupported Vec remove element type");
            }

            TypeLayout layout = getLayout(receiverType);
            Value lenOffset = Value::makeConst(IRType::I32, layout.fieldOffsets[1]);
            Value lenPtr = ir.newGep(base, lenOffset);
            Value len = ir.newLoad(IRType::I32, lenPtr);
            Value data = ir.newLoad(IRType::Ptr, base);

            // 保存返回值
            TypeLayout elementLayout = getLayout(elementType);
            Value stride = Value::makeConst(IRType::I32, elementLayout.size);
            Value offset = ir.newBinary(Op::Mul, IRType::I32, index, stride);
            Value elementPtr = ir.newGep(data, offset);
            Value removed;
            if (isAggregate) {
                removed = ir.newAlloca(IRType::I8, "remove.tmp", elementLayout.size, elementLayout.align);
                ir.newCall("memcpy", IRType::Ptr, {removed, elementPtr, stride});
            }
            else {
                removed = ir.newLoad(toIRType(elementType), elementPtr);
            }

            Value one = Value::makeConst(IRType::I32, 1);
            Value newLen = ir.newBinary(Op::Sub, IRType::I32, len, one);

            Value posPtr = ir.newAlloca(IRType::I32, "remove.index");
            ir.newStore(index, posPtr);

            int condBlock = ir.newBlock("remove.cond");
            int bodyBlock = ir.newBlock("remove.body");
            int endBlock = ir.newBlock("remove.end");
            ir.newBr(condBlock);

            ir.setBlock(condBlock);
            Value pos = ir.newLoad(IRType::I32, posPtr);
            Value hasNext = ir.newBinary(Op::ULt, IRType::I32, pos, newLen);
            ir.newCondBr(hasNext, bodyBlock, endBlock);

            ir.setBlock(bodyBlock);
            Value destOffset = ir.newBinary(Op::Mul, IRType::I32, pos, stride);
            Value destPtr = ir.newGep(data, destOffset);
            Value sourcePtr = ir.newGep(destPtr, stride);
            ir.newCall("memcpy", IRType::Ptr, {destPtr, sourcePtr, stride});

            Value next = ir.newBinary(Op::Add, IRType::I32, pos, one);
            ir.newStore(next, posPtr);
            ir.newBr(condBlock);

            ir.setBlock(endBlock);
            ir.newStore(newLen, lenPtr);
            return removed;
        }

        if (m->method == "len" || objectType->kind == TypeKind::NEVER) {
            // arr.len
            const ASTNode* object = m->object.get();
            TypePtr type = getType(object);
            TypePtr arrayType = type;

            while(arrayType->kind == TypeKind::REF || arrayType->kind == TypeKind::BOX) {
                arrayType = arrayType->element;
            }

            if (type->kind != TypeKind::NEVER && arrayType->kind != TypeKind::ARRAY) {
                throw std::runtime_error("genExpression: len only supported for fixed arrays yet");
            }

            std::vector<const ASTNode*> pending = {object};
            while (!pending.empty()) {
                const ASTNode *current = pending.back();
                pending.pop_back();

                if (auto *arr = dynamic_cast<const Array*>(current)) {
                    for (int i = arr->elements.size(); i > 0; --i) {
                        pending.push_back(arr->elements[i - 1].get());
                    }
                }
                else if (auto *repeat = dynamic_cast<const ArrayRepeat*>(current)) {
                    pending.push_back(repeat->value.get());
                }
                else if (auto *st = dynamic_cast<const StructExpression*>(current)) {
                    for (int i = st->fields.size(); i > 0; --i) {
                        pending.push_back(st->fields[i - 1].value.get());
                    }
                }
                else if (isPlace(current)) {
                    Slot slot = genPlace(current);
                    if (slot.type->kind == TypeKind::NEVER) {
                        return Value();
                    }
                }
                else {
                    genExpression(current);
                    if (getType(current)->kind == TypeKind::NEVER) {
                        return Value();
                    }
                }
            }

            if (type->kind == TypeKind::NEVER) {
                return Value();
            }
            return Value::makeConst(IRType::I32, static_cast<std::int32_t>(arrayType->length));
        }
    }

    if (getType(node)->kind == TypeKind::NEVER) {
        std::vector<Value> values;

        if (auto *st = dynamic_cast<const StructExpression*>(node)) {
            collectStructValues(st, values);
            return Value();
        }

        auto *arr = dynamic_cast<const Array*>(node);
        auto *repeat = dynamic_cast<const ArrayRepeat*>(node);
        if (arr != nullptr || repeat != nullptr) {
            collectArrayValues(arr, repeat, values);
            return Value();
        }
    }

    throw std::runtime_error("genExpression: expression not supported yet");
}


Value ASTToIR::genBinary(const std::string &opName, const TypePtr &type, Value left, Value right) {
    bool s = type->isSigned();
    Op op;
    if (opName == "+") op = Op::Add;
    else if (opName == "-") op = Op::Sub;
    else if (opName == "*") op = Op::Mul;
    else if (opName == "/") op = s ? Op::SDiv : Op::UDiv;
    else if (opName == "%") op = s ? Op::SRem : Op::URem;
    else if (opName == "&") op = Op::And;
    else if (opName == "|") op = Op::Or;
    else if (opName == "^") op = Op::Xor;
    else if (opName == "<<") op = Op::Shl;
    else if (opName == ">>") op = s ? Op::AShr : Op::LShr;
    else if (opName == "==") op = Op::Eq;
    else if (opName == "!=") op = Op::Ne;
    else if (opName == "<") op = s ? Op::SLt : Op::ULt;
    else if (opName == "<=") op = s ? Op::SLe : Op::ULe;
    else if (opName == ">") op = s ? Op::SGt : Op::UGt;
    else if (opName == ">=") op = s ? Op::SGe : Op::UGe;
    else throw std::runtime_error("genBinary: operator " + opName + " not supported yet");

    if (opName == "<<" || opName == ">>") {
        if (right.isConst) right.constant &= 31;
        else right = ir.newBinary(Op::And, IRType::I32, right, Value::makeConst(IRType::I32, 31));
    }
    return ir.newBinary(op, toIRType(type), left, right);
}


bool ASTToIR::genStatement(const ASTNode *node) {
    if (dynamic_cast<const EmptyStatement*>(node)) {
        return true;
    }

    if (auto *e = dynamic_cast<const ExpressionStatement*>(node)) {
        genExpression(e->expression.get());
        return getType(e->expression.get())->kind != TypeKind::NEVER;
    }

    if (auto *let = dynamic_cast<const LetStatement*>(node)) {
        const ASTNode *value = let->value.get();
        TypePtr type = getType(node);

        if (value != nullptr && getType(value)->kind == TypeKind::NEVER) {
            genExpression(value);
            return false;
        }

        if (type->kind == TypeKind::STRUCT || type->kind == TypeKind::ARRAY || type->kind == TypeKind::VEC) {
            Value ptr;
            if (dynamic_cast<const CallExpression*>(value) != nullptr || dynamic_cast<const MethodCallExpression*>(value) != nullptr) {
                ptr = genExpression(value);
                if (ptr.type == IRType::Void) return false;
            }
            else {
                TypeLayout layout = getLayout(type);
                ptr = ir.newAlloca(IRType::I8, let->name, layout.size, layout.align);
                if (value != nullptr && !genAggregateInto(value, Slot{ptr, type})) {
                    return false;
                }
            }

            declareVariable(let->name, Slot{ptr, type});
            return true;
        }

        Value v;
        if (value != nullptr) v = genExpression(value, type);

        if (type->kind == TypeKind::UNIT) {
            declareVariable(let->name, Slot{Value(), type});
            return true;
        }

        IRType irType = toIRType(type);
        Value ptr = ir.newAlloca(irType, let->name);
        if (value != nullptr) ir.newStore(v, ptr);

        declareVariable(let->name, Slot{ptr, type});
        return true;
    }

    throw std::runtime_error("genStatement: statement not supported yet");
}


std::string ASTToIR::getFunctionName(const FunctionInfo *f) {
    if (f->isBuiltin) return f->name;
    if (f->owner != nullptr) return "rx." + f->owner->name + "." + f->name;
    return "rx." + f->name;
}


void ASTToIR::pushScope() {
    scopes.push_back({});
}


void ASTToIR::popScope() {
    scopes.pop_back();
}


void ASTToIR::declareVariable(const std::string &name, Slot slot) {
    scopes.back()[name] = slot;
}


ASTToIR::Slot *ASTToIR::findVariable(const std::string &name) {
    for (int i = scopes.size() - 1; i >= 0; --i) {
        auto it = scopes[i].find(name);
        if (it != scopes[i].end()) return &it->second;
    }
    return nullptr;
}


ASTToIR::Slot ASTToIR::genPlace(const ASTNode *node) {
    if (auto *i = dynamic_cast<const Identifier*>(node)) {
        if (i->isSimple()) {
            Slot *slot = findVariable(i->name);
            if (slot == nullptr) {
                throw std::runtime_error("genPlace: unknown variable: " + i->name);
            }
            return *slot;
        }
    }

    if (auto *u = dynamic_cast<const UnaryExpression*>(node)) {
        if (u->op == "*") {
            Value ptr = genExpression(u->operand.get());
            return Slot{ptr, getType(node)};
        }
    }

    if (auto *f = dynamic_cast<const FieldAccessExpression*>(node)) {
        const ASTNode *object = f->object.get();
        TypePtr type = getType(object);

        while (type->kind == TypeKind::REF || type->kind == TypeKind::BOX) {
            type = type->element;
        }

        Value base = genAggregateSource(object, type);
        if (base.type == IRType::Void) {
            return Slot{Value(), SemanticType::never()};
        }

        if (type->kind != TypeKind::STRUCT) {
            throw std::runtime_error("genPlace: field access requires a struct");
        }

        StructInfo *s = table.findStruct(type->structName);
        if (s == nullptr) {
            throw std::runtime_error("genPlace: unknown struct: " + type->structName);
        }

        TypeLayout layout = getLayout(type);
        for (int i = 0; i < s->fields.size(); ++i) {
            if (s->fields[i].name == f->field) {
                Value offset = Value::makeConst(IRType::I32, layout.fieldOffsets[i]);
                Value ptr = ir.newGep(base, offset);
                return Slot{ptr, s->fields[i].type};
            }
        }
        throw std::runtime_error("genPlace: unknown field: " + f->field);
    }

    if (auto *i = dynamic_cast<const IndexExpression*>(node)) {
        const ASTNode *array = i->array.get();
        TypePtr type = getType(array);

        while (type->kind == TypeKind::REF || type->kind == TypeKind::BOX) {
            type = type->element;
        }

        Value base = genAggregateSource(array, type);
        if (base.type == IRType::Void) {
            return Slot{Value(), SemanticType::never()};
        }

        if (type->kind != TypeKind::ARRAY && type->kind != TypeKind::VEC) {
            throw std::runtime_error("genPlace: indexing requires an array or Vec");
        }

        const ASTNode *indexNode = i->index.get();
        Value index = genExpression(indexNode);
        TypePtr indexType = getType(indexNode);
        if (indexType->kind == TypeKind::NEVER) {
            return Slot{index, indexType};
        }

        if (type->kind == TypeKind::VEC) {
            base = ir.newLoad(IRType::Ptr, base);
        }

        TypePtr elementType = type->element;
        TypeLayout elementLayout = getLayout(elementType);
        Value stride = Value::makeConst(IRType::I32, elementLayout.size);
        Value offset = ir.newBinary(Op::Mul, IRType::I32, index, stride);
        Value ptr = ir.newGep(base, offset);
        return Slot{ptr, elementType};
    }

    throw std::runtime_error("genPlace: place expression not supported yet");
}


bool ASTToIR::isPlace(const ASTNode *node) {
    if (auto *i = dynamic_cast<const Identifier*>(node)) {
        return i->isSimple() && findVariable(i->name) != nullptr;
    }

    if (auto *u = dynamic_cast<const UnaryExpression*>(node)) {
        return u->op == "*";
    }

    return dynamic_cast<const FieldAccessExpression*>(node) != nullptr || dynamic_cast<const IndexExpression*>(node) != nullptr;
}


static std::uint32_t alignUp(std::uint32_t offset, std::uint32_t align) {
    std::uint32_t remainder = offset % align;
    if (remainder == 0) return offset;
    return offset + (align - remainder);
}


ASTToIR::TypeLayout ASTToIR::getLayout(const TypePtr &type) {
    if (type->isInteger() || type->kind == TypeKind::BOX || type->kind == TypeKind::REF) {
        return {4, 4};
    }

    if (type->kind == TypeKind::BOOL) {
        return {1, 1};
    }

    if (type->kind == TypeKind::STRUCT) {
        StructInfo *s = table.findStruct(type->structName);
        if (s == nullptr) {
            throw std::runtime_error("getLayout: unknown struct: " + type->structName);
        }

        TypeLayout result{0, 1};
        for (const FieldInfo &field : s->fields) {
            TypeLayout fieldLayout = getLayout(field.type);

            result.size = alignUp(result.size, fieldLayout.align);
            result.fieldOffsets.push_back(result.size);
            result.size += fieldLayout.size;

            result.align = std::max(result.align, fieldLayout.align);
        }

        result.size = alignUp(result.size, result.align);
        return result;
    }

    if (type->kind == TypeKind::ARRAY) {
        TypeLayout elementLayout = getLayout(type->element);
        std::uint32_t length = static_cast<std::uint32_t>(type->length);
        return {elementLayout.size * length, elementLayout.align, {}};
    }

    if (type->kind == TypeKind::VEC) {
        return {12, 4, {0, 4, 8}}; // 大小，对齐，偏移(data, len, capacity)
    }

    throw std::runtime_error("getLayout: unsupported type");
}


bool ASTToIR::collectStructValues(const StructExpression *st, std::vector<Value> &fieldValues) {
    for (const StructExpressionField &field : st->fields) {
        const ASTNode *value = field.value.get();

        if (auto *inner = dynamic_cast<const StructExpression*>(value)) {
            if (!collectStructValues(inner, fieldValues)) {
                return false;
            }
            continue;
        }

        TypePtr fieldType = getType(value);
        auto *arr = dynamic_cast<const Array*>(value);
        auto *repeat = dynamic_cast<const ArrayRepeat*>(value);

        if (arr != nullptr || repeat != nullptr) {
            std::vector<Value> elementValues;
            if (!collectArrayValues(arr, repeat, elementValues)) {
                return false;
            }

            TypeLayout layout = getLayout(fieldType);
            Value temp = ir.newAlloca(IRType::I8, "field.tmp", layout.size, layout.align);
            storeArrayValues(Slot{temp, fieldType}, repeat != nullptr, elementValues);
            fieldValues.push_back(temp);
            continue;
        }

        if (fieldType->kind == TypeKind::STRUCT || fieldType->kind == TypeKind::ARRAY || fieldType->kind == TypeKind::VEC) {
            TypeLayout layout = getLayout(fieldType);
            Value temp = ir.newAlloca(IRType::I8, "field.tmp", layout.size, layout.align);

            if (!genAggregateInto(value, Slot{temp, fieldType})) {
                return false;
            }

            fieldValues.push_back(temp);
            continue;
        }

        TypePtr expected;
        if (fieldType->kind == TypeKind::REF) {
            StructInfo *s = (st->name == "Self") ? currentOwner : table.findStruct(st->name);
            const FieldInfo *info = s == nullptr ? nullptr : s->findField(field.name);
            if (info == nullptr) {
                throw std::runtime_error("collectStructValues: unknown field: " + field.name);
            }
            expected = info->type;
        }
        Value fieldValue = genExpression(value, expected);
        if (fieldType->kind == TypeKind::NEVER) {
            return false;
        }
        fieldValues.push_back(fieldValue);
    }
    return true;
}

void ASTToIR::storeStructValues(const StructExpression *st, const Slot &slot, const std::vector<Value> &fieldValues, int &index) {
    StructInfo *s = table.findStruct(slot.type->structName);
    if (s == nullptr) {
        throw std::runtime_error("storeStructValues: unknown struct: " + slot.type->structName);
    }

    TypeLayout layout = getLayout(slot.type);

    for (const StructExpressionField &field : st->fields) {
        int j = 0;
        while (j < s->fields.size() && s->fields[j].name != field.name) {
            ++j;
        }
        if (j == s->fields.size()) {
            throw std::runtime_error("storeStructValues: unknown field: " + field.name);
        }

        Value offset = Value::makeConst(IRType::I32, layout.fieldOffsets[j]);
        Value fieldPtr = ir.newGep(slot.ptr, offset);

        TypePtr fieldType = s->fields[j].type;
        if (auto *inner = dynamic_cast<const StructExpression*>(field.value.get())) {
            storeStructValues(inner, Slot{fieldPtr, s->fields[j].type}, fieldValues, index);
        }
        else {
            if (fieldType->kind == TypeKind::STRUCT || fieldType->kind == TypeKind::ARRAY || fieldType->kind == TypeKind::VEC) {
                TypeLayout fieldLayout = getLayout(fieldType);
                Value size = Value::makeConst(IRType::I32, fieldLayout.size);
                ir.newCall("memcpy", IRType::Ptr, {fieldPtr, fieldValues[index], size});
            }
            else {
                ir.newStore(fieldValues[index], fieldPtr);
            }
            ++index;
        }
    }
}


bool ASTToIR::collectArrayValues(const Array *arr, const ArrayRepeat *repeat, std::vector<Value> &elementValues) {
    TypePtr arrayType = arr != nullptr ? getType(arr) : getType(repeat);
    int cnt = arr != nullptr ? arr->elements.size() : 1;
    for (int i = 0; i < cnt; ++i) {
        const ASTNodePtr &e = arr != nullptr ? arr->elements[i] : repeat->value;
        TypePtr elementType = getType(e.get());

        auto *innerArr = dynamic_cast<const Array*>(e.get());
        auto *innerRepeat = dynamic_cast<const ArrayRepeat*>(e.get());

        if (innerArr != nullptr || innerRepeat != nullptr) {
            std::vector<Value> innerValues;
            if (!collectArrayValues(innerArr, innerRepeat, innerValues)) {
                return false;
            }

            TypeLayout layout = getLayout(elementType);
            Value temp = ir.newAlloca(IRType::I8, "row.tmp", layout.size, layout.align);
            storeArrayValues(Slot{temp, elementType}, innerRepeat != nullptr, innerValues);
            elementValues.push_back(temp);
            continue;
        }

        if (auto *st = dynamic_cast<const StructExpression*>(e.get())) {
            std::vector<Value> fieldValues;
            if (!collectStructValues(st, fieldValues)) {
                return false;
            }

            TypeLayout layout = getLayout(elementType);
            Value temp = ir.newAlloca(IRType::I8, "element.tmp", layout.size, layout.align);
            int index = 0;
            storeStructValues(st, Slot{temp, elementType}, fieldValues, index);

            elementValues.push_back(temp);
            continue;
        }

        if (elementType->kind == TypeKind::NEVER) {
            genExpression(e.get());
            return false;
        }

        if (elementType->kind == TypeKind::ARRAY || elementType->kind == TypeKind::STRUCT || elementType->kind == TypeKind::VEC) {
            TypeLayout layout = getLayout(elementType);
            Value temp = ir.newAlloca(IRType::I8, "row.tmp", layout.size, layout.align);

            if (!genAggregateInto(e.get(), Slot{temp, elementType})) {
                return false;
            }

            elementValues.push_back(temp);
            continue;
        }

        if (!elementType->isInteger() && elementType->kind != TypeKind::BOOL &&
            elementType->kind != TypeKind::REF && elementType->kind != TypeKind::BOX) {
            throw std::runtime_error("collectArrayValues: array element type not supported yet");
        }

        elementValues.push_back(genExpression(e.get(), arrayType->element));
    }
    return true;
}


void ASTToIR::storeArrayValues(const Slot &slot, bool isRepeat, const std::vector<Value> &elementValues) {
    TypePtr type = slot.type;
    Value ptr = slot.ptr;
    TypeLayout elementLayout = getLayout(type->element);
    Value stride = Value::makeConst(IRType::I32, elementLayout.size);
    bool needsMemcpy = (type->element->kind == TypeKind::ARRAY || type->element->kind == TypeKind::STRUCT || type->element->kind == TypeKind::VEC);

    if (!isRepeat) {
        // [1, 2, 3]
        for (int i = 0; i < elementValues.size(); ++i) {
            std::uint32_t offset = static_cast<std::uint32_t>(i) * elementLayout.size;
            Value fieldOffset = Value::makeConst(IRType::I32, offset);
            Value elementPtr = ir.newGep(ptr, fieldOffset);

            if (needsMemcpy) {
                ir.newCall("memcpy", IRType::Ptr, {elementPtr, elementValues[i], stride});
            }
            else {
                ir.newStore(elementValues[i], elementPtr);
            }
        }
        return;
    }

    // [e; N]
    Value length = Value::makeConst(IRType::I32, type->length);
    Value zero = Value::makeConst(IRType::I32, 0);
    Value one = Value::makeConst(IRType::I32, 1);

    Value indexPtr = ir.newAlloca(IRType::I32, "repeat.index");
    ir.newStore(zero, indexPtr);

    int condBlock = ir.newBlock("repeat.cond");
    int bodyBlock = ir.newBlock("repeat.body");
    int endBlock = ir.newBlock("repeat.end");
    ir.newBr(condBlock);

    ir.setBlock(condBlock);
    Value index = ir.newLoad(IRType::I32, indexPtr);
    Value hasNext = ir.newBinary(Op::ULt, IRType::I32, index, length);
    ir.newCondBr(hasNext, bodyBlock, endBlock);

    ir.setBlock(bodyBlock);
    Value offset = ir.newBinary(Op::Mul, IRType::I32, index, stride);
    Value elementPtr = ir.newGep(ptr, offset);

    if (needsMemcpy) {
        ir.newCall("memcpy", IRType::Ptr, {elementPtr, elementValues[0], stride});
    }
    else {
        ir.newStore(elementValues[0], elementPtr);
    }

    Value next = ir.newBinary(Op::Add, IRType::I32, index, one);
    ir.newStore(next, indexPtr);
    ir.newBr(condBlock);

    ir.setBlock(endBlock);
}


// 计算 node(struct or array)，写进 destination
bool ASTToIR::genAggregateInto(const ASTNode *node, const Slot &destination) {
    if (node == nullptr) {
        throw std::runtime_error("genAggregateInto: missing aggregate value");
    }

    if (auto *block = dynamic_cast<const BlockExpression*>(node)) {
        pushScope();
        for (const ASTNodePtr &s : block->statements) {
            if (!genStatement(s.get())) {
                popScope();
                return false;
            }
        }

        bool ok = genAggregateInto(block->tail.get(), destination);
        popScope();
        return ok;
    }

    if (auto *st = dynamic_cast<const StructExpression*>(node)) {
        std::vector<Value> fieldValues;
        if (!collectStructValues(st, fieldValues)) return false;

        int index = 0;
        storeStructValues(st, destination, fieldValues, index);
        return true;
    }

    auto *arr = dynamic_cast<const Array*>(node);
    auto *repeat = dynamic_cast<const ArrayRepeat*>(node);
    if (arr != nullptr || repeat != nullptr) {
        std::vector<Value> elementValues;
        if (!collectArrayValues(arr, repeat, elementValues)) return false;

        storeArrayValues(destination, repeat != nullptr, elementValues);
        return true;
    }

    if (getType(node)->kind == TypeKind::NEVER) {
        genExpression(node);
        return false;
    }

    if (auto *i = dynamic_cast<const IfExpression*>(node)) {
        if (i->elseBranch == nullptr) {
            throw std::runtime_error("genAggregateInto: aggregate if requires else");
        }

        Value condition = genExpression(i->condition.get());
        if (condition.type == IRType::Void) return false;

        int thenBlock = ir.newBlock("if.then");
        int elseBlock = ir.newBlock("if.else");
        int endBlock = ir.newBlock("if.end");
        ir.newCondBr(condition, thenBlock, elseBlock);

        ir.setBlock(thenBlock);
        bool thenOk = genAggregateInto(i->thenBranch.get(), destination);
        if (thenOk) ir.newBr(endBlock);
        else ir.newUnreachable();

        ir.setBlock(elseBlock);
        bool elseOk = genAggregateInto(i->elseBranch.get(), destination);
        if (elseOk) ir.newBr(endBlock);
        else ir.newUnreachable();

        ir.setBlock(endBlock);
        return thenOk || elseOk;
    }

    if (auto *l = dynamic_cast<const LoopExpression*>(node)) {
        int bodyBlock = ir.newBlock("loop.body");
        int endBlock = ir.newBlock("loop.end");
        ir.newBr(bodyBlock);

        ir.setBlock(bodyBlock);
        loops.push_back({bodyBlock, endBlock, destination.ptr, true});
        genExpression(l->body.get());
        loops.pop_back();
        ir.newBr(bodyBlock);

        ir.setBlock(endBlock);
        return true;
    }

    Value sourcePtr;
    if (dynamic_cast<const CallExpression*>(node) != nullptr || dynamic_cast<const MethodCallExpression*>(node) != nullptr) {
        // return pair(x), pair(x) 生成数组
        sourcePtr = genExpression(node);
        if (sourcePtr.type == IRType::Void) return false;
    }
    else {
        if (!isPlace(node)) {
            throw std::runtime_error("genAggregateInto: unsupported aggregate expression");
        }
        Slot source = genPlace(node);
        if (source.type->kind == TypeKind::NEVER) return false;
        sourcePtr = source.ptr;
    }

    TypeLayout layout = getLayout(destination.type);
    Value size = Value::makeConst(IRType::I32, layout.size);
    ir.newCall("memcpy", IRType::Ptr, {destination.ptr, sourcePtr, size});
    return true;
}


void ASTToIR::genCloneInto(const TypePtr &type, Value sourcePtr, Value destinationPtr) {
    if (type->isInteger() || type->kind == TypeKind::BOOL ||  (type->kind == TypeKind::REF && !type->isMut)) {
        Value v = ir.newLoad(toIRType(type), sourcePtr);
        ir.newStore(v, destinationPtr);
        return;
    }

    if (type->kind == TypeKind::STRUCT) {
        StructInfo *s = table.findStruct(type->structName);
        if (s == nullptr) {
            throw std::runtime_error("genCloneInto: unknown struct: " + type->structName);
        }

        if (std::find(cloneStructs.begin(), cloneStructs.end(), s) == cloneStructs.end()) {
            cloneStructs.push_back(s);
        }

        ir.newCall("rx.clone.struct." + s->name, IRType::Void, {sourcePtr, destinationPtr});
        return;
    }

    if (type->kind == TypeKind::BOX) {
        TypeLayout layout = getLayout(type->element);
        Value size = Value::makeConst(IRType::I32, layout.size);
        Value align = Value::makeConst(IRType::I32, layout.align);

        Value oldData = ir.newLoad(IRType::Ptr, sourcePtr);
        Value newData = ir.newCall("__rx_alloc", IRType::Ptr, {size, align});

        genCloneInto(type->element, oldData, newData);
        ir.newStore(newData, destinationPtr);
        return;
    }

    if (type->kind == TypeKind::ARRAY || type->kind == TypeKind::VEC) {
        TypeLayout elementLayout = getLayout(type->element);
        Value stride = Value::makeConst(IRType::I32, elementLayout.size);
        Value zero = Value::makeConst(IRType::I32, 0);
        Value one = Value::makeConst(IRType::I32, 1);
        Value length;
        int endBlock = ir.newBlock("clone.end");

        if (type->kind == TypeKind::ARRAY) {
            length = Value::makeConst(IRType::I32, type->length);
        }
        else {
            TypeLayout layout = getLayout(type);
            Value lenOffset = Value::makeConst(IRType::I32, layout.fieldOffsets[1]);
            Value capacityOffset = Value::makeConst(IRType::I32, layout.fieldOffsets[2]);
            length = ir.newLoad(IRType::I32, ir.newGep(sourcePtr, lenOffset));

            ir.newStore(Value::makeConst(IRType::Ptr, 0), destinationPtr);
            ir.newStore(length, ir.newGep(destinationPtr, lenOffset));
            ir.newStore(length, ir.newGep(destinationPtr, capacityOffset));

            int allocBlock = ir.newBlock("clone.alloc");
            Value empty = ir.newBinary(Op::Eq, IRType::I32, length, zero);
            ir.newCondBr(empty, endBlock, allocBlock);

            ir.setBlock(allocBlock);
            Value bytes = ir.newBinary(Op::Mul, IRType::I32, length, stride);
            Value align = Value::makeConst(IRType::I32, elementLayout.align);
            Value newData = ir.newCall("__rx_alloc", IRType::Ptr, {bytes, align});
            ir.newStore(newData, destinationPtr);

            sourcePtr = ir.newLoad(IRType::Ptr, sourcePtr);
            destinationPtr = newData;
        }

        Value indexPtr = ir.newAlloca(IRType::I32, "clone.index");
        ir.newStore(zero, indexPtr);

        int condBlock = ir.newBlock("clone.cond");
        int bodyBlock = ir.newBlock("clone.body");
        ir.newBr(condBlock);

        ir.setBlock(condBlock);
        Value index = ir.newLoad(IRType::I32, indexPtr);
        Value hasNext = ir.newBinary(Op::ULt, IRType::I32, index, length);
        ir.newCondBr(hasNext, bodyBlock, endBlock);

        ir.setBlock(bodyBlock);
        Value offset = ir.newBinary(Op::Mul, IRType::I32, index, stride);
        Value sourceElement = ir.newGep(sourcePtr, offset);
        Value destElement = ir.newGep(destinationPtr, offset);

        genCloneInto(type->element, sourceElement, destElement);

        Value next = ir.newBinary(Op::Add, IRType::I32, index, one);
        ir.newStore(next, indexPtr);
        ir.newBr(condBlock);

        ir.setBlock(endBlock);
        return;
    }

    throw std::runtime_error("genCloneInto: unsupported clone type");
}


Value ASTToIR::genAggregateSource(const ASTNode *object, const TypePtr &resultType) {
    TypePtr objectType = getType(object);
    if (objectType->kind == TypeKind::NEVER) {
        genExpression(object);
        return Value();
    }

    Value sourcePtr;

    if (objectType->kind == TypeKind::REF || (objectType->kind == TypeKind::BOX && !sameType(objectType, resultType))) {
        sourcePtr = genExpression(object);
        if (sourcePtr.type == IRType::Void) return Value();

        TypePtr type = objectType->element;
        while (!sameType(type, resultType)) {
            if (type->kind != TypeKind::REF && type->kind != TypeKind::BOX) {
                throw std::runtime_error("genAggregateSource: unexpected receiver type");
            }

            sourcePtr = ir.newLoad(IRType::Ptr, sourcePtr);
            type = type->element;
        }
    }
    else if (isPlace(object)) {
        Slot slot = genPlace(object);
        if (slot.type->kind == TypeKind::NEVER) return Value();
        sourcePtr = slot.ptr;
    }
    else if (resultType->kind == TypeKind::BOX) {
        Value box = genExpression(object);
        if (box.type == IRType::Void) return Value();

        sourcePtr = ir.newAlloca(IRType::Ptr, "aggregate.source");
        ir.newStore(box, sourcePtr);
    }
    else if (dynamic_cast<const CallExpression*>(object) || dynamic_cast<const MethodCallExpression*>(object)) {
        return genExpression(object);
    }
    else {
        TypeLayout layout = getLayout(resultType);
        sourcePtr = ir.newAlloca(IRType::I8, "aggregate.source", layout.size, layout.align);

        if (!genAggregateInto(object, Slot{sourcePtr, resultType})) {
            return Value();
        }
    }

    return sourcePtr;
}


Value ASTToIR::genAggregateClone(const ASTNode *object, const TypePtr &resultType) {
    Value sourcePtr = genAggregateSource(object, resultType);
    if (sourcePtr.type == IRType::Void) return Value();

    TypeLayout layout = getLayout(resultType);
    Value destinationPtr = ir.newAlloca(IRType::I8, "clone.tmp", layout.size, layout.align);
    genCloneInto(resultType, sourcePtr, destinationPtr);

    if (resultType->kind == TypeKind::BOX) {
        return ir.newLoad(IRType::Ptr, destinationPtr);
    }
    return destinationPtr;
}


Value ASTToIR::genEqual(const TypePtr &type, Value leftPtr, Value rightPtr) {
    if (type->isInteger() || type->kind == TypeKind::BOOL) {
        IRType irType = toIRType(type);
        Value left = ir.newLoad(irType, leftPtr);
        Value right = ir.newLoad(irType, rightPtr);
        return ir.newBinary(Op::Eq, irType, left, right);
    }

    if (type->kind == TypeKind::REF || type->kind == TypeKind::BOX) {
        Value left = ir.newLoad(IRType::Ptr, leftPtr);
        Value right = ir.newLoad(IRType::Ptr, rightPtr);
        return genEqual(type->element, left, right);
    }

    if (type->kind == TypeKind::STRUCT) {
        StructInfo *s = table.findStruct(type->structName);
        if (s == nullptr) {
            throw std::runtime_error("genEqual: unknown struct: " + type->structName);
        }

        if (std::find(equalStructs.begin(), equalStructs.end(), s) == equalStructs.end()) {
            equalStructs.push_back(s);
        }

        return ir.newCall("rx.eq.struct." + s->name, IRType::I1, {leftPtr, rightPtr});
    }

    if (type->kind == TypeKind::ARRAY || type->kind == TypeKind::VEC) {
        TypeLayout elementLayout = getLayout(type->element);
        Value stride = Value::makeConst(IRType::I32, elementLayout.size);
        Value zero = Value::makeConst(IRType::I32, 0);
        Value one = Value::makeConst(IRType::I32, 1);

        Value indexPtr = ir.newAlloca(IRType::I32, "eq.index");
        ir.newStore(zero, indexPtr);

        int condBlock = ir.newBlock("eq.cond");
        int bodyBlock = ir.newBlock("eq.body");
        int nextBlock = ir.newBlock("eq.next");
        int endBlock = ir.newBlock("eq.end");

        Value length;
        Value sameLength;
        if (type->kind == TypeKind::ARRAY) {
            length = Value::makeConst(IRType::I32, type->length);
        }
        else {
            TypeLayout layout = getLayout(type);
            Value lenOffset = Value::makeConst(IRType::I32, layout.fieldOffsets[1]);
            length = ir.newLoad(IRType::I32, ir.newGep(leftPtr, lenOffset));
            Value rightLength = ir.newLoad(IRType::I32, ir.newGep(rightPtr, lenOffset));
            sameLength = ir.newBinary(Op::Eq, IRType::I32, length, rightLength);

            int dataBlock = ir.newBlock("eq.data");
            ir.newCondBr(sameLength, dataBlock, endBlock);

            ir.setBlock(dataBlock);
            leftPtr = ir.newLoad(IRType::Ptr, leftPtr);
            rightPtr = ir.newLoad(IRType::Ptr, rightPtr);
        }
        ir.newBr(condBlock);

        ir.setBlock(condBlock);
        Value index = ir.newLoad(IRType::I32, indexPtr);
        Value hasNext = ir.newBinary(Op::ULt, IRType::I32, index, length);
        ir.newCondBr(hasNext, bodyBlock, endBlock);

        ir.setBlock(bodyBlock);
        Value offset = ir.newBinary(Op::Mul, IRType::I32, index, stride);
        Value leftElement = ir.newGep(leftPtr, offset);
        Value rightElement = ir.newGep(rightPtr, offset);

        Value equal = genEqual(type->element, leftElement, rightElement);
        ir.newCondBr(equal, nextBlock, endBlock);

        ir.setBlock(nextBlock);
        Value next = ir.newBinary(Op::Add, IRType::I32, index, one);
        ir.newStore(next, indexPtr);
        ir.newBr(condBlock);

        ir.setBlock(endBlock);
        // Vec 长度不同时会跳过 eq.cond，必须从 indexPtr 重新取值。
        Value count = ir.newLoad(IRType::I32, indexPtr);
        Value allEqual = ir.newBinary(Op::Eq, IRType::I32, count, length);
        if (type->kind == TypeKind::VEC) {
            return ir.newBinary(Op::And, IRType::I1, sameLength, allEqual);
        }
        return allEqual;
    }

    throw std::runtime_error("genEqual: unsupported comparison type");
}


std::vector<ParamInfo> ASTToIR::getAllParams(const FunctionInfo *f) {
    std::vector<ParamInfo> allParams = f->params;
    if (f->selfKind != SelfKind::None) {
        // self
        TypePtr selfType = SemanticType::structType(f->owner->name);
        if (f->selfKind == SelfKind::Ref) {
            selfType = SemanticType::ref(selfType, f->selfIsMut);
        }

        bool isBindingMut = (f->selfKind == SelfKind::Value && f->selfIsMut);
        allParams.insert(allParams.begin(), ParamInfo{"self", isBindingMut, selfType});
    }
    return allParams;
}