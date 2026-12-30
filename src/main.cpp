#include "antlr4-runtime.h"
#include "RxLexer.h"
#include "RxParser.h"
#include "AST/ASTBuilder.h"
#include "Semantic/ItemChecker.h"
#include "IR/ASTToIR.h"
#include "Codegen/Codegen.h"

#include <any>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>


static int compile(std::istream &source, const std::string &stage, std::string &result) {
    antlr4::ANTLRInputStream input(source);
    RxLexer lexer(&input);
    antlr4::CommonTokenStream tokens(&lexer);
    RxParser parser(&tokens);

    auto *tree = parser.crate();
    if (lexer.getNumberOfSyntaxErrors() != 0 || parser.getNumberOfSyntaxErrors() != 0) {
        return 1;
    }

    // AST
    ASTBuilder builder;
    ASTNodePtr ast = std::any_cast<ASTNodePtr>(builder.visit(tree));
    auto crate = std::dynamic_pointer_cast<Crate>(ast);
    if (crate == nullptr) return 1;

    // semantic
    SymbolTable table;
    ItemChecker checker(table);
    checker.run(*crate);
    if (stage == "semantic") return 0;

    // IR
    ASTToIR gen(table);
    Module module = gen.generate();

    if (stage == "ir") {
        result = module.str();
    }
    else {
        // codegen
        Codegen codegen;
        result = codegen.generate(module);
    }
    return 0;
}


static int usage() {
    std::cerr << "usage: code --stage <semantic|ir|codegen|asm> <source> [-o output]\n";
    return 2;
}


int main(int argc, char **argv) {
    std::string stage, source, output;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];

        if (arg == "--stage") {
            if (i + 1 == argc || !stage.empty()) return usage();
            stage = argv[++i];
        }
        else if (arg == "-o") {
            if (i + 1 == argc || !output.empty()) return usage();
            output = argv[++i];
        }
        else if (source.empty() && (arg == "-" || arg[0] != '-')) {
            source = arg;
        }
        else {
            return usage();
        }
    }

    if (stage == "asm") stage = "codegen";

    if (source.empty() || (stage != "semantic" && stage != "ir" && stage != "codegen")) {
        return usage();
    }

    std::ifstream file;
    if (source != "-") {
        file.open(source);
        if (!file) {
            std::cerr << "cannot open " << source << '\n';
            return 2;
        }
    }

    try {
        std::string result;
        int status = compile(source == "-" ? std::cin : file, stage, result);

        if (status != 0 || stage == "semantic") return status;

        if (output.empty() || output == "-") {
            std::cout << result << std::flush;
            return std::cout ? 0 : 2;
        }

        std::ofstream out(output);
        out << result;
        out.close();

        if (!out) {
            std::cerr << "cannot write " << output << '\n';
            return 2;
        }
    }
    catch (const SemanticError &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    catch (const std::exception &e) {
        std::cerr << "internal error: " << e.what() << '\n';
        return 2;
    }

    return 0;
}