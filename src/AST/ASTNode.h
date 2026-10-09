#pragma once
#include <memory>

class ASTNode {
public:
    const int line;

    ASTNode(int l) : line (l) {}
    virtual ~ASTNode() = default;
};

using ASTNodePtr = std::shared_ptr<ASTNode>;