BUILD = cmake -S oj -B target/oj -DCMAKE_CXX_FLAGS=-O1 && \
        cmake --build target/oj --target code --parallel 1 && \
        cp oj/runtime.s {runtime}

SEMANTIC = ./target/oj/code --stage semantic {source}

IR = ./target/oj/code --stage ir {source} -o {output}

CODEGEN = ./target/oj/code --stage codegen {source} -o {output}