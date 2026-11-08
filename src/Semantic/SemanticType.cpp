#include "SemanticType.h"

static TypePtr makePrimitive(TypeKind k) {
    return std::make_shared<const SemanticType>(k);
}

TypePtr SemanticType::i32() {
    return makePrimitive(TypeKind::I32);
}

TypePtr SemanticType::u32() {
    return makePrimitive(TypeKind::U32);
}

TypePtr SemanticType::isize() {
    return makePrimitive(TypeKind::ISIZE);
}

TypePtr SemanticType::usize() {
    return makePrimitive(TypeKind::USIZE);
}

TypePtr SemanticType::boolean() {
    return makePrimitive(TypeKind::BOOL);
}

TypePtr SemanticType::unit() {
    return makePrimitive(TypeKind::UNIT);
}

TypePtr SemanticType::never() {
    return makePrimitive(TypeKind::NEVER);
}

TypePtr SemanticType::structType(const std::string &name) {
    auto t = std::make_shared<SemanticType>(TypeKind::STRUCT);
    t->structName = name;
    return t;
}

TypePtr SemanticType::array(TypePtr element, long long length) {
    auto t = std::make_shared<SemanticType>(TypeKind::ARRAY);
    t->element = std::move(element);
    t->length = length;
    return t;
}

TypePtr SemanticType::ref(TypePtr inner, bool isMut) {
    auto t = std::make_shared<SemanticType>(TypeKind::REF);
    t->element = std::move(inner);
    t->isMut = isMut;
    return t;
}

TypePtr SemanticType::box(TypePtr inner) {
    auto t = std::make_shared<SemanticType>(TypeKind::BOX);
    t->element = std::move(inner);
    return t;
}

TypePtr SemanticType::vec(TypePtr inner) {
    auto t = std::make_shared<SemanticType>(TypeKind::VEC);
    t->element = std::move(inner);
    return t;
}

bool SemanticType::isInteger() const {
    return kind == TypeKind::I32 || kind == TypeKind::U32 ||
           kind == TypeKind::ISIZE || kind == TypeKind::USIZE;
}

bool SemanticType::isSigned() const {
    return kind == TypeKind::I32 || kind == TypeKind::ISIZE;
}

bool SemanticType::isUnsigned() const {
    return kind == TypeKind::U32 || kind == TypeKind::USIZE;
}


bool sameType(const TypePtr &a, const TypePtr &b) {
    if (a == b) return true;
    if (a == nullptr || b == nullptr) return false;
    if (a->kind != b->kind) return false;

    switch (a->kind) {
        case TypeKind::STRUCT: return a->structName == b->structName;
        case TypeKind::ARRAY: return a->length == b->length && sameType(a->element, b->element);
        case TypeKind::REF: return a->isMut == b->isMut && sameType(a->element, b->element);
        case TypeKind::BOX:
        case TypeKind::VEC: return sameType(a->element, b->element);
        default: return true;
    }
}

TypePtr makePrimitiveByName(const std::string &name) {
    if (name == "i32") return SemanticType::i32();
    if (name == "u32") return SemanticType::u32();
    if (name == "isize") return SemanticType::isize();
    if (name == "usize") return SemanticType::usize();
    if (name == "bool") return SemanticType::boolean();
    return nullptr;
}