#include "BodyChecker.h"
#include "SemanticError.h"
#include "../AST/Expression.h"
#include "../AST/Statement.h"
#include <set>

TypePtr BodyChecker::checkExpression_(const ASTNode *node, TypePtr expected) {
    if (auto *i = dynamic_cast<const IntLiteral*>(node)) {
        if (!i->suffix.empty()) {
            TypePtr t = makePrimitiveByName(i->suffix);
            if (t == nullptr || !t->isInteger()) {
                throw SemanticError(i->line, "invalid literal suffix");
            }
            return t;
        }
        if (expected != nullptr && expected->isInteger()) {
            return expected;
        }
        return SemanticType::i32();
    }

    if (dynamic_cast<const BoolLiteral*>(node)) {
        return SemanticType::boolean();
    }

    if (dynamic_cast<const UnitLiteral*>(node)) {
        return SemanticType::unit();
    }

    if (auto *i = dynamic_cast<const Identifier*>(node)) {
        if (!i->isSimple()) {
            for (const auto &seg : i->segments) {
                if (!seg.genericArgs.empty()) {
                    throw SemanticError(i->line, "unexpected generic arguments in path");
                }
            }
            if (i->segments.size() == 2) {
                const std::string &structName = i->segments[0].name;
                StructInfo *owner = (structName == "Self") ? context.self : table.findStruct(structName);
                if (owner != nullptr) {
                    auto it = owner->consts.find(i->segments[1].name);
                    if (it != owner->consts.end()) return it->second->type;
                }
            }
            throw SemanticError(i->line, "unknown path: " + i->name);
        }

        // 单段
        Variable *v = scopes.find(i->name);
        if (v != nullptr) {
            return v->type;
        }
        ConstInfo *c = table.findConst(i->name);
        if (c != nullptr) {
            return c->type;
        }
        throw SemanticError(i->line, "undefined name: " + i->name);
    }

    if (auto *b = dynamic_cast<const BinaryExpression*>(node)) {
        const std::string &op = b->op;
        bool isBitwise = (op == "&" || op == "|" || op == "^");
        bool isShift = (op == ">>" || op == "<<");
        bool isLogic = (op == "&&" || op == "||");
        bool isCompare = (op == ">" || op == ">=" || op == "<" || op == "<=" || op == "==" || op == "!=");

        TypePtr lt = checkExpression(b->left.get(), nullptr);
        TypePtr rt = checkExpression(b->right.get(), nullptr);

        if (isLogic) {
            if ((lt->kind != TypeKind::BOOL && lt->kind != TypeKind::NEVER) || (rt->kind != TypeKind::BOOL && rt->kind != TypeKind::NEVER)) {
                throw SemanticError(b->line, "operands of && and || must be bool");
            }
            if (lt->kind == TypeKind::NEVER) return SemanticType::never();
            return SemanticType::boolean();
        }
        if (lt->kind == TypeKind::NEVER || rt->kind == TypeKind::NEVER) {
            return SemanticType::never();
        }

        // check
        if (isCompare) {
            if (!canCoerce(rt, lt)) {
                throw SemanticError(b->line, "operands have different types");
            }
            TypePtr base = lt;
            while (base->kind == TypeKind::REF) base = base->element;
            if (op == "==" || op == "!=") {
                if (!isEq(base)) {
                    throw SemanticError(b->line, "type does not support == or !=");
                }
            }
            else if (!base->isInteger() && base->kind != TypeKind::BOOL) {
                throw SemanticError(b->line, "cannot compare these types");
            }
            return SemanticType::boolean();
        }

        TypePtr l = removeOneShared(lt);
        TypePtr r = removeOneShared(rt);
        if (isShift) {
            if (!l->isInteger() || !r->isInteger()) {
                throw SemanticError(b->line, "operands of shift must be integers");
            }
            return l;
        }
        if (!sameType(l, r)) {
            throw SemanticError(b->line, "operands have different types");
        }
        if (isBitwise) {
            if (l->isInteger() || l->kind == TypeKind::BOOL) return l;
        }
        // 只剩加减乘除
        if (l->isInteger()) return l;
        throw SemanticError(b->line, "operator " + op + " needs integers");
    }

    if (auto *u = dynamic_cast<const UnaryExpression*>(node)) {
        if (u->op == "-") {
            TypePtr t = checkExpression(u->operand.get(), nullptr);
            if (t->kind == TypeKind::NEVER) return t;
            t = removeOneShared(t);
            if (!t->isSigned()) throw SemanticError(u->line, "operator - needs a signed integer");
            return t;
        }

        else if (u->op == "!") {
            TypePtr t = checkExpression(u->operand.get(), nullptr);
            if (t->kind == TypeKind::NEVER) return t;
            t = removeOneShared(t);
            if (!t->isInteger() && t->kind != TypeKind::BOOL) throw SemanticError(u->line, "operator ! needs bool or integer");
            return t;
        }

        else if (u->op == "*") {
            TypePtr t = checkExpression(u->operand.get(), nullptr);
            if (t->kind == TypeKind::NEVER) return t;
            if (t->kind != TypeKind::BOX && t->kind != TypeKind::REF) throw SemanticError(u->line, "cannot dereference this type");
            return t->element;
        }

        else if (u->op == "&" || u->op == "&mut" || u->op == "&&" || u->op == "&&mut") {
            bool isMut = (u->op == "&mut" || u->op == "&&mut");
            bool twice = (u->op == "&&" || u->op == "&&mut");

            TypePtr t;
            if (isPlace(u->operand.get())) {
                bool targetMutable = false;
                bool crossed = false;
                t = checkPlace(u->operand.get(), targetMutable, crossed);
                if (isMut && !targetMutable && t->kind != TypeKind::NEVER) {
                    throw SemanticError(u->line, "cannot borrow as mutable");
                }
            }
            else {
                t = checkExpression(u->operand.get(), nullptr);
            }

            if (t->kind == TypeKind::NEVER) return SemanticType::never();
            TypePtr result = SemanticType::ref(t, isMut);
            if (twice) result = SemanticType::ref(result, false);
            return result;
        }
    }

    if (auto *b = dynamic_cast<const BlockExpression*>(node)) {
        scopes.push();
        bool neverReached = false;
        for (const ASTNodePtr &s : b->statements) {
            if (auto *let = dynamic_cast<const LetStatement*>(s.get())) {
                TypePtr declared = nullptr;
                if (let->type != nullptr) {
                    declared = items.resolveType(let->type, context);
                }
                TypePtr finalType = declared;
                if (let->value != nullptr) {
                    TypePtr actual = checkExpression(let->value.get(), declared);
                    if (actual->kind == TypeKind::NEVER) neverReached = true;
                    if (declared == nullptr) {
                        finalType = actual;
                    } else if (actual->kind != TypeKind::NEVER && !canCoerce(actual, declared)) {
                        throw SemanticError(let->line, "let: type mismatch");
                    }
                    if (actual->kind != TypeKind::NEVER && declared != nullptr && declared->kind == TypeKind::REF && declared->isMut) {
                        checkReborrow(let->value.get(), actual, let->line);
                    }
                }
                else if (declared == nullptr) {
                    throw SemanticError(let->line, "let needs a type or a value");
                }
                table.exprTypes[let] = finalType;
                scopes.declare(Variable{let->name, let->isMut, finalType});
            }

            else if (auto *e = dynamic_cast<const ExpressionStatement*>(s.get())) {
                TypePtr t = checkExpression(e->expression.get(), nullptr);
                if (t->kind == TypeKind::NEVER) neverReached = true;
                if (!e->hasSemi && t->kind != TypeKind::NEVER && !sameType(t, SemanticType::unit())) {
                    throw SemanticError(e->line, "expression statement without ; must have type ()");
                }
            }

            else if (dynamic_cast<const EmptyStatement*>(s.get())) {}

            else {
                throw SemanticError(s->line, "wrong statement");
            }
        }
        
        TypePtr result = SemanticType::unit();
        if (b->tail != nullptr) {
            result = checkExpression(b->tail.get(), expected);
            if (neverReached && expected != nullptr && !canCoerce(result, expected)) {
                throw SemanticError(b->tail->line, "block tail type mismatch");
            }
        } 
        if (neverReached) {
            result = SemanticType::never();
        }
        scopes.pop();
        return result;
    }

    if (auto *ifExpr = dynamic_cast<const IfExpression*>(node)) {
        TypePtr conditionType = checkExpression(ifExpr->condition.get(), SemanticType::boolean());
        if (conditionType->kind != TypeKind::BOOL && conditionType->kind != TypeKind::NEVER) {
            throw SemanticError(ifExpr->line, "if condition must be bool");
        }
        bool conditionNever = (conditionType->kind == TypeKind::NEVER);

        if (ifExpr->elseBranch == nullptr) {
            TypePtr thenType = checkExpression(ifExpr->thenBranch.get(), SemanticType::unit());
            if (thenType->kind != TypeKind::UNIT && thenType->kind != TypeKind::NEVER) {
                throw SemanticError(ifExpr->line, "if without else must have type ()");
            }
            return conditionNever ? SemanticType::never() : SemanticType::unit();
        }

        TypePtr thenType = checkExpression(ifExpr->thenBranch.get(), expected);
        TypePtr elseType = checkExpression(ifExpr->elseBranch.get(), expected);
        
        TypePtr merged;
        if (thenType->kind == TypeKind::NEVER) {
            merged = elseType;
        } else if (elseType->kind == TypeKind::NEVER) {
            merged = thenType;
        } else {
            merged = mergeTypes(thenType, elseType, expected);
            if (merged == nullptr) {
                throw SemanticError(ifExpr->line, "if branches have different types");
            }
        }
        return conditionNever ? SemanticType::never() : merged;
    }

    if (auto *r = dynamic_cast<const ReturnExpression*>(node)) {
        if (r->value == nullptr) {
            if (!sameType(returnType, SemanticType::unit())) {
                throw SemanticError(r->line, "return needs a value");
            }
        }
        else {
            TypePtr t = checkExpression(r->value.get(), returnType);
            if (t->kind != TypeKind::NEVER && !canCoerce(t, returnType)) {
                throw SemanticError(r->line, "return type mismatch");
            }
        }
        return SemanticType::never();
    }

    if (auto *w = dynamic_cast<const WhileExpression*>(node)) {
        std::vector<LoopInfo> outerLoops;
        outerLoops.swap(loops);
        TypePtr conditionType = checkExpression(w->condition.get(), SemanticType::boolean());
        loops.swap(outerLoops);

        if (conditionType->kind != TypeKind::BOOL && conditionType->kind != TypeKind::NEVER) {
            throw SemanticError(w->line, "while condition must be bool");
        }
        bool conditionNever = (conditionType->kind == TypeKind::NEVER);

        loops.push_back(LoopInfo{false, nullptr, nullptr});
        TypePtr bodyType = checkExpression(w->body.get(), SemanticType::unit());
        loops.pop_back();
        if (bodyType->kind != TypeKind::UNIT && bodyType->kind != TypeKind::NEVER) {
            throw SemanticError(w->line, "while body must have type ()");
        }
        return conditionNever ? SemanticType::never() : SemanticType::unit();
    }

    if (auto *l = dynamic_cast<const LoopExpression*>(node)) {
        loops.push_back(LoopInfo{true, expected, nullptr});
        TypePtr bodyType = checkExpression(l->body.get(), SemanticType::unit());
        LoopInfo info = loops.back();
        loops.pop_back();
        if (bodyType->kind != TypeKind::UNIT && bodyType->kind != TypeKind::NEVER) {
            throw SemanticError(l->line, "loop body must have type ()");
        }
        if (info.breakType == nullptr) {
            return SemanticType::never();
        }
        return info.breakType;
    }

    if (auto *c = dynamic_cast<const ContinueExpression*>(node)) {
        if (loops.empty()) {
            throw SemanticError(c->line, "continue outside of loop");
        }
        return SemanticType::never();
    }

    if (auto *b = dynamic_cast<const BreakExpression*>(node)) {
        if (loops.empty()) {
            throw SemanticError(b->line, "break outside of loop");
        }

        TypePtr valueType = SemanticType::unit();
        if (b->value != nullptr) {
            if (!loops.back().isLoop) {
                throw SemanticError(b->line, "break with value is only allowed in loop");
            }

            TypePtr temp = loops.back().expected;
            valueType = checkExpression(b->value.get(), temp);
        }

        LoopInfo &info = loops.back();
        if (valueType->kind != TypeKind::NEVER) {
            TypePtr m = mergeTypes(info.breakType, valueType, info.expected);
            if (m == nullptr) {
                throw SemanticError(b->line, "break values have different types");
            }
            info.breakType = m;
        }
        return SemanticType::never();
    }

    if (auto *a = dynamic_cast<const AssignmentExpression*>(node)) {
        const std::string op = a->op;
        bool isShift = (op == "<<=" || op == ">>=");
        bool isBitwise = (op == "&=" || op == "|=" || op == "^=");

        bool targetMutable = false;
        bool crossed = false;
        TypePtr targetType = checkPlace(a->target.get(), targetMutable, crossed);
        if (!targetMutable) {
            throw SemanticError(a->line, "cannot assign to immutable place");
        }
        TypePtr valueType = checkExpression(a->value.get(), op == "=" ? targetType : nullptr);
        bool targetNever = (targetType->kind == TypeKind::NEVER);

        if (valueType->kind == TypeKind::NEVER || targetNever) {
            return SemanticType::never();
        }

        if (op != "=") valueType = removeOneShared(valueType);
        if (op == "=") {
            if (!canCoerce(valueType, targetType)) {
                throw SemanticError(a->line, "assignment type mismatch");
            }
        }
        else if (isShift) {
            if (!targetType->isInteger() || !valueType->isInteger()) {
                throw SemanticError(a->line, "operands of shift must be integers");
            }
        }
        else {
            if (!sameType(targetType, valueType)) {
                throw SemanticError(a->line, "operands must have a same type");
            }
            if (!targetType->isInteger() && !(isBitwise && targetType->kind == TypeKind::BOOL)) {
                throw SemanticError(a->line, "operator " + op + " has invalid operands");
            }
        }
        return SemanticType::unit();
    }

    if (auto *c = dynamic_cast<const CastExpression*>(node)) {
        TypePtr target = items.resolveType(c->type, context);
        TypePtr operand = checkExpression(c->operand.get(), nullptr);

        if (operand->kind == TypeKind::NEVER) {
            return SemanticType::never();
        }

        bool ok = sameType(operand, target)
                  || (operand->isInteger() && target->isInteger())
                  || (operand->kind == TypeKind::BOOL && target->isInteger());
        if (!ok) {
            throw SemanticError(c->line, "invalid cast");
        }
        return target;
    }

    if (auto *se = dynamic_cast<const StructExpression*>(node)) {
        StructInfo *s = (se->name == "Self") ? context.self : table.findStruct(se->name);
        if (s == nullptr) {
            throw SemanticError(se->line, "unknown struct: " + se->name);
        }

        std::set<std::string> seen;
        bool neverReached = false;
        for (const StructExpressionField &f : se->fields) {
            const FieldInfo *info = s->findField(f.name);
            if (info == nullptr) {
                throw SemanticError(se->line, "unknown field: " + f.name);
            }
            if (!seen.insert(f.name).second) {
                throw SemanticError(se->line, "duplicate field: " + f.name);
            }

            TypePtr valueType = checkExpression(f.value.get(), info->type);
            if (valueType->kind == TypeKind::NEVER) {
                neverReached = true;
            }
            else if (!canCoerce(valueType, info->type)) {
                throw SemanticError(se->line, "field type mismatch: " + f.name);
            }
        }

        if (seen.size() != s->fields.size()) {
            throw SemanticError(se->line, "missing field in struct " + s->name);
        }

        return neverReached ? SemanticType::never() : SemanticType::structType(s->name);
    }

    if (auto *f = dynamic_cast<const FieldAccessExpression*>(node)) {
        TypePtr t = checkExpression(f->object.get(), nullptr);
        if (t->kind == TypeKind::NEVER) {
            return SemanticType::never();
        }

        while(t->kind == TypeKind::REF || t->kind == TypeKind::BOX) {
            t = t->element;
        }

        if (t->kind != TypeKind::STRUCT) {
            throw SemanticError(f->line, "field access on non-struct type");
        }

        StructInfo *s = table.findStruct(t->structName);
        const FieldInfo *info = s->findField(f->field);
        if (info == nullptr) {
            throw SemanticError(f->line, "unknown field: " + f->field);
        }
        return info->type;
    }

    if (auto *a = dynamic_cast<const Array*>(node)) {
        TypePtr temp = nullptr;
        if (expected != nullptr && expected->kind == TypeKind::ARRAY) temp = expected->element;

        TypePtr elementType = nullptr;
        bool neverReached = false;
        for (const ASTNodePtr &e : a->elements) {
            TypePtr t = checkExpression(e.get(), temp);
            if (t->kind == TypeKind::NEVER) {
                neverReached = true;
            }
            else {
                TypePtr m = mergeTypes(elementType, t, temp);
                if (m == nullptr) {
                    throw SemanticError(a->line, "array elements have different types");
                }
                elementType = m;
            }
        }

        if (neverReached) {
            return SemanticType::never();
        }
        if (elementType == nullptr) {
            if (temp == nullptr) throw SemanticError(a->line, "cannot infer type of empty array");
            elementType = temp;
        }
        return SemanticType::array(elementType, a->elements.size());
    }

    if (auto *r = dynamic_cast<const ArrayRepeat*>(node)) {
        TypePtr temp = nullptr;
        if (expected != nullptr && expected->kind == TypeKind::ARRAY) temp = expected->element;

        TypePtr t = checkExpression(r->value.get(), temp);
        long long n = items.calculateConstExpression(r->count, SemanticType::usize(), context);
        if (n < 0) {
            throw SemanticError(r->line, "invalid array length");
        }
        if (t->kind == TypeKind::NEVER) {
            return SemanticType::never();
        }
        if (temp != nullptr) {
            if (!canCoerce(t, temp)) {
                throw SemanticError(r->line, "array element type mismatch");
            }
            t = temp;
        }
        if (n > 1 && !isCopy(t)) {
            throw SemanticError(r->line, "array element must be Copy to repeat");
        }
        return SemanticType::array(t, n);
    }

    if (auto *i = dynamic_cast<const IndexExpression*>(node)) {
        TypePtr t = checkExpression(i->array.get(), nullptr);
        TypePtr indexType = checkExpression(i->index.get(), SemanticType::usize());
        if (indexType->kind != TypeKind::NEVER && !sameType(indexType, SemanticType::usize())) {
            throw SemanticError(i->line, "index must be usize");
        }
        if (t->kind == TypeKind::NEVER) {
            return SemanticType::never();
        }

        while(t->kind == TypeKind::REF || t->kind == TypeKind::BOX) {
            t = t->element;
        }
        if (t->kind != TypeKind::ARRAY && t->kind != TypeKind::VEC) {
            throw SemanticError(i->line, "index on non-array type");
        }
        if (indexType->kind == TypeKind::NEVER) {
            return SemanticType::never();
        }
        return t->element;
    }

    if (auto *c = dynamic_cast<const CallExpression*>(node)) {
        auto *path = dynamic_cast<const Identifier*>(c->function.get());
        if (path == nullptr) {
            throw SemanticError(c->line, "callee must be a path");
        }
        // Box::<T>::new(x) 和 Vec::<T>::new()
        if (path->segments.size() == 2 && path->segments[1].name == "new" && (path->segments[0].name == "Box" || path->segments[0].name == "Vec")) {
            const auto &seg = path->segments[0];
            if (seg.genericArgs.size() != 1 || !path->segments[1].genericArgs.empty()) {
                throw SemanticError(c->line, "expected exactly one genericArgs");
            }
            TypePtr inner = items.resolveType(seg.genericArgs[0], context);
            if (seg.name == "Vec") {
                if (!c->args.empty()) throw SemanticError(c->line, "Vec::new takes no arguments");
                return SemanticType::vec(inner);
            }
            if (c->args.size() != 1) throw SemanticError(c->line, "Box::new takes one argument");
            TypePtr t = checkExpression(c->args[0].get(), inner);
            if (t->kind == TypeKind::NEVER) return SemanticType::never();
            if (!canCoerce(t, inner)) throw SemanticError(c->line, "Box::new argument type mismatch");
            return SemanticType::box(inner);
        }

        // Vec::<T>::len(&v), Vec::<T>::is_empty(&v)
        if (path->segments.size() == 2 && path->segments[0].name == "Vec" && (path->segments[1].name == "len" || path->segments[1].name == "is_empty")) {
            const auto &seg = path->segments[0];
            if (seg.genericArgs.size() != 1) throw SemanticError(c->line, "expected exactly one genericArgs");
            TypePtr v = SemanticType::vec(items.resolveType(seg.genericArgs[0], context));
            if (c->args.size() != 1) throw SemanticError(c->line, "method takes one argument");
            TypePtr want = SemanticType::ref(v, false);
            TypePtr t = checkExpression(c->args[0].get(), want);
            if (t->kind == TypeKind::NEVER) return SemanticType::never();
            if (!canCoerce(t, want)) throw SemanticError(c->line, "argument type mismatch");
            return path->segments[1].name == "len" ? SemanticType::usize() : SemanticType::boolean();
        }

        // Vec::<T>::push(&mut v, x), Vec::<T>::remove(&mut v, i)
        if (path->segments.size() == 2 && path->segments[0].name == "Vec" && (path->segments[1].name == "push" || path->segments[1].name == "remove")) {
            const auto &seg = path->segments[0];
            if (seg.genericArgs.size() != 1) throw SemanticError(c->line, "expected exactly one genericArgs");
            TypePtr element = items.resolveType(seg.genericArgs[0], context);
            bool isPush = (path->segments[1].name == "push");
            if (c->args.size() != 2) throw SemanticError(c->line, "method takes two arguments");
            TypePtr wantSelf = SemanticType::ref(SemanticType::vec(element), true);
            TypePtr wantArg = isPush ? element : SemanticType::usize();
            TypePtr t0 = checkExpression(c->args[0].get(), wantSelf);
            TypePtr t1 = checkExpression(c->args[1].get(), wantArg);
            bool neverReached = (t0->kind == TypeKind::NEVER || t1->kind == TypeKind::NEVER);
            if (t0->kind != TypeKind::NEVER && !canCoerce(t0, wantSelf)) throw SemanticError(c->line, "argument type mismatch");
            if (t1->kind != TypeKind::NEVER && !canCoerce(t1, wantArg)) throw SemanticError(c->line, "argument type mismatch");
            if (neverReached) return SemanticType::never();
            return isPush ? SemanticType::unit() : element;
        }
        
        // Box::<T>::clone(&x), Vec::<T>::clone(&x), S::clone(&x)
        if (path->segments.size() == 2 && path->segments[1].name == "clone") {
            const auto &seg = path->segments[0];
            TypePtr self = nullptr;
            if (seg.name == "Box" || seg.name == "Vec") {
                if (seg.genericArgs.size() != 1) throw SemanticError(c->line, "expected exactly one genericArgs");
                TypePtr inner = items.resolveType(seg.genericArgs[0], context);
                self = (seg.name == "Box") ? SemanticType::box(inner) : SemanticType::vec(inner);
            } else {
                StructInfo *s = (seg.name == "Self") ? context.self : table.findStruct(seg.name);
                if (s != nullptr && s->methods.count("clone") == 0) {
                    self = SemanticType::structType(s->name);
                }
            }
            if (self != nullptr) {
                if (!isClone(self)) throw SemanticError(c->line, "type is not Clone");
                if (c->args.size() != 1) throw SemanticError(c->line, "clone takes one argument");
                TypePtr want = SemanticType::ref(self, false);
                TypePtr t = checkExpression(c->args[0].get(), want);
                if (t->kind == TypeKind::NEVER) return SemanticType::never();
                if (!canCoerce(t, want)) throw SemanticError(c->line, "clone argument type mismatch");
                return self;
            }
        }

        for (const auto &seg : path->segments) {
            if (!seg.genericArgs.empty()) {
                throw SemanticError(c->line, "unexpected generic arguments in path");
            }
        }

        FunctionInfo *f = nullptr;
        if (path->segments.size() == 1) {
            if (scopes.find(path->segments[0].name) != nullptr) {
                throw SemanticError(c->line, "local variable is not callable");
            }
            f = table.findFunction(path->segments[0].name);
        }
        else if (path->segments.size() == 2) {
            const std::string &typeName = path->segments[0].name;
            StructInfo *owner = (typeName == "Self") ? context.self : table.findStruct(typeName);
            if (owner != nullptr) {
                auto it = owner->methods.find(path->segments[1].name);
                if (it != owner->methods.end()) f = it->second;
            }
        }
        if (f == nullptr) {
            throw SemanticError(c->line, "unknown function");
        }
        return checkArguments(f, c->args, f->selfKind != SelfKind::None, c->line);
    }

    if (auto *m = dynamic_cast<const MethodCallExpression*>(node)) {
        // obj类型
        bool objMutable = true;
        bool objCrossed = false;
        TypePtr t;
        if (isPlace(m->object.get())) {
            t = checkPlace(m->object.get(), objMutable, objCrossed);
        }
        else {
            t = checkExpression(m->object.get(), nullptr);
        }
        if (t->kind == TypeKind::NEVER) {
            for (const ASTNodePtr &a : m->args) checkExpression(a.get(), nullptr);
            return SemanticType::never();
        }

        // clone
        if (m->method == "clone") {
            TypePtr base = t;
            while (true) {
                TypePtr candidates[] = {
                    base,
                    SemanticType::ref(base, false),
                    SemanticType::ref(base, true)
                };

                bool found = false;

                for (const TypePtr &candidate : candidates) {
                    bool isRef = (candidate->kind == TypeKind::REF);
                    TypePtr ownerType = isRef ? candidate->element : candidate;

                    if (ownerType->kind == TypeKind::STRUCT) {
                        StructInfo *s = table.findStruct(ownerType->structName);
                        auto it = s->methods.find("clone");

                        if (it != s->methods.end()) {
                            FunctionInfo *f = it->second;
                            if ((!isRef && f->selfKind == SelfKind::Value) ||
                                (isRef && f->selfKind == SelfKind::Ref &&
                                 f->selfIsMut == candidate->isMut)) {
                                found = true;
                                break;
                            }
                        }
                    }

                    if (isRef && !candidate->isMut && isClone(candidate->element)) {
                        if (!m->args.empty()) {
                            throw SemanticError(m->line, "clone takes no arguments");
                        }
                        return candidate->element;
                    }
                }

                if (found) break;

                if (base->kind != TypeKind::REF && base->kind != TypeKind::BOX) {
                    throw SemanticError(m->line, "type is not clone");
                }

                base = base->element;
            }
        }

        // obj解引用
        while (t->kind == TypeKind::REF || t->kind == TypeKind::BOX) {
            if (t->kind == TypeKind::REF) {
                if (!t->isMut) {
                    objMutable = false;
                    objCrossed = true;
                }
                else if (!objCrossed) {
                    objMutable = true;
                }
            }
            t = t->element;
        }

        // 找stuct
        if (t->kind == TypeKind::STRUCT) {
            StructInfo *s = table.findStruct(t->structName);
            auto it = s->methods.find(m->method);
            if (it == s->methods.end() || it->second->selfKind == SelfKind::None) {
                throw SemanticError(m->line, "no method named " + m->method);
            }
            FunctionInfo *f = it->second;
            if (f->selfKind == SelfKind::Ref && f->selfIsMut && !objMutable) {
                throw SemanticError(m->line, "receiver must be mutable");
            }
            table.methodTargets[m] = f;
            return checkArguments(f, m->args, false, m->line);
        }

        // vec的方法
        if (t->kind == TypeKind::VEC) {
            if (m->method == "push") {
                if (!objMutable) throw SemanticError(m->line, "obj must be mutable");
                if (m->args.size() != 1) throw SemanticError(m->line, "push takes exactly one argument");
                TypePtr a = checkExpression(m->args[0].get(), t->element);
                if (a->kind == TypeKind::NEVER) return SemanticType::never();
                if (!canCoerce(a, t->element)) throw SemanticError(m->line, "push argument type mismatch");
                return SemanticType::unit();
            }
            if (m->method == "remove") {
                if (!objMutable) throw SemanticError(m->line, "obj must be mutable");
                if (m->args.size() != 1) throw SemanticError(m->line, "remove takes exactly one argument");
                TypePtr a = checkExpression(m->args[0].get(), SemanticType::usize());
                if (a->kind == TypeKind::NEVER) return SemanticType::never();
                if (!sameType(a, SemanticType::usize())) throw SemanticError(m->line, "index must be usize");
                return t->element;
            }
            if (m->method == "len" || m->method == "is_empty") {
                if (!m->args.empty()) throw SemanticError(m->line, "method takes no arguments");
                return m->method == "len" ? SemanticType::usize() : SemanticType::boolean();
            }
            
        }

        // array的len
        if (t->kind == TypeKind::ARRAY && m->method == "len") {
            if (!m->args.empty()) throw SemanticError(m->line, "method takes no arguments");
            return SemanticType::usize();
        }

        throw SemanticError(m->line, "no method named " + m->method);
    }

    throw SemanticError(node->line, "wrong expression");
}


void BodyChecker::checkFunction(FunctionInfo *f) {
    if (f->isBuiltin || f->node == nullptr) return;

    scopes = Scopes();
    scopes.push();
    context.self = f->owner;
    returnType = f->returnType;
    loops.clear();

    if (f->selfKind != SelfKind::None) {
        TypePtr selfType = SemanticType::structType(f->owner->name);
        if (f->selfKind == SelfKind::Ref) {
            selfType = SemanticType::ref(selfType, f->selfIsMut);
        }
        bool isBindingMut = (f->selfKind == SelfKind::Value && f->selfIsMut);
        scopes.declare(Variable{"self", isBindingMut, selfType});
    }

    for (const ParamInfo &p : f->params) {
        scopes.declare(Variable{p.name, p.isMut, p.type});
    }

    TypePtr result = checkExpression(f->node->body.get(), f->returnType);
    if (result->kind != TypeKind::NEVER && !canCoerce(result, f->returnType)) {
        throw SemanticError(f->line, "function return type mismatch");
    }
    scopes.pop();
}


TypePtr BodyChecker::checkPlace_(const ASTNode *node, bool &isMutable, bool &crossRef) {
    if (auto *i = dynamic_cast<const Identifier*>(node)) {
        if (i->isSimple()) {
            Variable *v = scopes.find(i->name);
            if (v != nullptr) {
                isMutable = v->isMut;
                crossRef = false;
                return v->type;
            }
        }
    }

    if (auto *f = dynamic_cast<const FieldAccessExpression*>(node)) {
        bool baseMutable = true;
        bool baseCrossed = false;
        TypePtr t;
        if (isPlace(f->object.get())) {
            t = checkPlace(f->object.get(), baseMutable, baseCrossed);
        }
        else {
            // 临时值
            t = checkExpression(f->object.get(), nullptr);
        }

        if (t->kind == TypeKind::NEVER) {
            isMutable = true;
            crossRef = false;
            return t;
        }

        while (t->kind == TypeKind::REF || t->kind == TypeKind::BOX) {
            if (t->kind == TypeKind::REF) {
                if (!t->isMut) {
                    baseMutable = false;
                    baseCrossed = true;
                } 
                else if (!baseCrossed) {
                    baseMutable = true;
                }
            }
            t = t->element;
        }

        if (t->kind != TypeKind::STRUCT) {
            throw SemanticError(f->line, "field access on non-struct type");
        }
        StructInfo *s = table.findStruct(t->structName);
        const FieldInfo *info = s->findField(f->field);
        if (info == nullptr) {
            throw SemanticError(f->line, "unknown field: " + f->field);
        }
        isMutable = baseMutable;
        crossRef = baseCrossed;
        return info->type;
    }

    if (auto *i = dynamic_cast<const IndexExpression*>(node)) {
        bool baseMutable = true;
        bool baseCrossed = false;
        TypePtr t;
        if (isPlace(i->array.get())) {
            t = checkPlace(i->array.get(), baseMutable, baseCrossed);
        }
        else {
            t = checkExpression(i->array.get(), nullptr);
        }
        TypePtr indexType = checkExpression(i->index.get(), SemanticType::usize());
        if (indexType->kind != TypeKind::NEVER && !sameType(indexType, SemanticType::usize())) {
            throw SemanticError(i->line, "index must be usize");
        }

        if (t->kind == TypeKind::NEVER) {
            isMutable = true;
            crossRef = false;
            return SemanticType::never();
        }

        while (t->kind == TypeKind::REF || t->kind == TypeKind::BOX) {
            if (t->kind == TypeKind::REF) {
                if (!t->isMut) {
                    baseMutable = false;
                    baseCrossed = true;
                } 
                else if (!baseCrossed) {
                    baseMutable = true;
                }
            }
            t = t->element;
        }

        if (t->kind != TypeKind::ARRAY && t->kind != TypeKind::VEC) {
            throw SemanticError(i->line, "index on non-array type");
        }
        if (t->kind == TypeKind::VEC && !baseMutable) {
            baseCrossed = true;
        }
        if (indexType->kind == TypeKind::NEVER) {
            isMutable = true;
            crossRef = false;
            return SemanticType::never();
        }
        isMutable = baseMutable;
        crossRef = baseCrossed;
        return t->element;
    }

    if (auto *u = dynamic_cast<const UnaryExpression*>(node)) {
        if (u->op == "*") {
            bool baseMutable = true;
            bool baseCrossed = false;
            TypePtr t;
            if (isPlace(u->operand.get())) {
                t = checkPlace(u->operand.get(), baseMutable, baseCrossed);
            }
            else {
                t = checkExpression(u->operand.get(), nullptr);
            }

            if (t->kind == TypeKind::NEVER) {
                isMutable = true;
                crossRef = false;
                return t;
            }

            if (t->kind == TypeKind::REF) {
                if (!t->isMut) {
                    baseMutable = false;
                    baseCrossed = true;
                }
                else if (!baseCrossed) {
                    baseMutable = true;
                }
            }
            else if (t->kind != TypeKind::BOX) {
                throw SemanticError(u->line, "cannot dereference this type");
            }

            isMutable = baseMutable;
            crossRef = baseCrossed;
            return t->element;
        }
    }

    throw SemanticError(node->line, "invalid assignment target");
}


bool BodyChecker::isPlace(const ASTNode *node) {
    if (auto *i = dynamic_cast<const Identifier*>(node)) {
        return i->isSimple() && scopes.find(i->name) != nullptr;
    }
    if (dynamic_cast<const FieldAccessExpression*>(node) || dynamic_cast<const IndexExpression*>(node)) {
        return true;
    }
    if (auto *u = dynamic_cast<const UnaryExpression*>(node)) {
        return u->op == "*";
    }
    return false;
}


bool BodyChecker::isCopy(TypePtr t) {
    switch (t->kind) {
        case TypeKind::I32: case TypeKind::U32: case TypeKind::ISIZE: case TypeKind::USIZE:
        case TypeKind::BOOL: case TypeKind::UNIT: case TypeKind::NEVER: return true;
        case TypeKind::REF: return !t->isMut;
        case TypeKind::ARRAY: return isCopy(t->element);
        case TypeKind::STRUCT: {
            StructInfo *s = table.findStruct(t->structName);
            return s != nullptr && s->hasDerive("Copy");
        }
        default: return false;
    }
}


bool BodyChecker::isClone(TypePtr t) {
    switch (t->kind) {
        case TypeKind::I32: case TypeKind::U32: case TypeKind::ISIZE: case TypeKind::USIZE:
        case TypeKind::BOOL: case TypeKind::UNIT: case TypeKind::NEVER: return true;
        case TypeKind::REF: return !t->isMut;
        case TypeKind::ARRAY: case TypeKind::BOX: case TypeKind::VEC: return isClone(t->element);
        case TypeKind::STRUCT: {
            StructInfo *s = table.findStruct(t->structName);
            return s != nullptr && s->hasDerive("Clone");
        }
        default: return false;
    }
}


bool BodyChecker::canCoerce(TypePtr actual, TypePtr expected) {
    if (actual->kind == TypeKind::NEVER) return true;
    if (sameType(actual, expected)) return true;
    if (actual->kind != TypeKind::REF || expected->kind != TypeKind::REF) return false;
    if (expected->isMut && !actual->isMut) return false;

    TypePtr t = actual->element;
    while (true) {
        if (sameType(t, expected->element)) return true;
        if (t->kind == TypeKind::BOX) {
            t = t->element;
        }
        else if (t->kind == TypeKind::REF && (!expected->isMut || t->isMut)) {
            t = t->element;
        }
        else {
            return false;
        }
    }
}


bool BodyChecker::isEq(TypePtr t) {
    switch (t->kind) {
        case TypeKind::STRUCT: {
            StructInfo *s = table.findStruct(t->structName);
            return s != nullptr && s->hasDerive("PartialEq");
        }
        case TypeKind::REF: case TypeKind::BOX: case TypeKind::VEC: case TypeKind::ARRAY: return isEq(t->element);
        default: return true;
    }
}


TypePtr BodyChecker::mergeTypes(TypePtr a, TypePtr b, TypePtr expected) {
    if (expected != nullptr) {
        if (a != nullptr && !canCoerce(a, expected)) return nullptr;
        if (!canCoerce(b, expected)) return nullptr;
        return expected;
    }

    if (a == nullptr) return b;
    if (canCoerce(b, a)) return a;
    if (canCoerce(a, b)) return b;
    return nullptr;
}


TypePtr BodyChecker::removeOneShared(TypePtr t) {
    if (t != nullptr && t->kind == TypeKind::REF && !t->isMut) return t->element;
    return t;
}


TypePtr BodyChecker::checkArguments(FunctionInfo *f, const std::vector<ASTNodePtr> &args, bool selfInArgs, int line) {
    std::vector<TypePtr> expected;
    if (selfInArgs) {
        // 这里不处理点调用，只处理Struct::f()之类的
        TypePtr s = SemanticType::structType(f->owner->name);
        if (f->selfKind == SelfKind::Ref) s = SemanticType::ref(s, f->selfIsMut);
        expected.push_back(s);
    }
    for (const ParamInfo &p : f->params) {
        expected.push_back(p.type);
    }

    if (args.size() != expected.size()) {
        throw SemanticError(line, "wrong number of arguments");
    }
    bool neverReached = false;
    for (int i = 0; i < args.size(); ++i) {
        TypePtr t = checkExpression(args[i].get(), expected[i]);
        if (t->kind == TypeKind::NEVER) neverReached = true;
        else if (!canCoerce(t, expected[i])) {
            throw SemanticError(line, "argument type mismatch");
        }
        if (t->kind != TypeKind::NEVER && expected[i]->kind == TypeKind::REF && expected[i]->isMut) {
            checkReborrow(args[i].get(), t, line);
        }
    }
    return neverReached ? SemanticType::never() : f->returnType;
}


void BodyChecker::checkReborrow(const ASTNode *node, TypePtr actual, int line) {
    if (actual->kind != TypeKind::REF || !actual->isMut) return;
    if (!isPlace(node)) return;
    bool m = true;
    bool crossed = false;
    checkPlace(node, m, crossed);
    if (crossed) throw SemanticError(line, "cannot reborrow a stored &mut through shared");
}


TypePtr BodyChecker::checkExpression(const ASTNode *node, TypePtr expected) {
    TypePtr t = checkExpression_(node, expected);
    table.exprTypes[node] = t;
    return t;
}


TypePtr BodyChecker::checkPlace(const ASTNode *node, bool &isMutable, bool &crossRef) {
    TypePtr t = checkPlace_(node, isMutable, crossRef);
    table.exprTypes[node] = t;
    return t;
}