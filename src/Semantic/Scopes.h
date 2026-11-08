#pragma once
#include <string>
#include <vector>
#include "SemanticType.h"

struct Variable {
    std::string name;
    bool isMut;
    TypePtr type;
};

class Scopes {
private:
    std::vector<std::vector<Variable>> stack;
public:
    void push() {
        stack.push_back({});
    }
    void pop() {
        stack.pop_back();
    }
    void declare(const Variable &v) {
        stack.back().push_back(v);
    }
    Variable *find(const std::string &name) {
        for (int i = stack.size() - 1; i >= 0; --i) {
            for (int j = stack[i].size() - 1; j >= 0; --j) {
                if (stack[i][j].name == name) {
                    return &stack[i][j];
                }
            }
        }
        return nullptr;
    }
};