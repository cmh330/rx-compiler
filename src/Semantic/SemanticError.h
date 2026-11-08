#pragma once
#include <stdexcept>
#include <string>

class SemanticError : public std::runtime_error {
public:
    const int line;

    SemanticError(int l, const std::string &message) :
                  std::runtime_error("line " + std::to_string(l) + ": " + message), line(l) {}
};