#include "slim/core/Lexer.h"
#include "slim/core/Parser.h"
#include "slim/core/Diagnostics.h"
#include "slim/plugin/PluginRegistry.h"
#include "slim/vm/VM.h"
#include "slim/vm/VMContext.h"

// Include backends so they self-register via SLIM_REGISTER_BACKEND
#include "slim/backends/GLSLBackend.h"
#include "slim/backends/HLSLBackend.h"
#include "slim/backends/MSLBackend.h"
#include "slim/backends/SPIRVBackend.h"
#include "slim/backends/CppBackend.h"

#include <cstdlib>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

static void printUsage(const char* progName) {
    std::cerr << "Usage: " << progName << " <input.slim> [--compile | --backend <name> | --run] [-o <output>] [-I <path>]\n\n";
    std::cerr << "Modes:\n";
    std::cerr << "  --compile          Compile to a native executable (uses cpp backend + system compiler)\n";
    std::cerr << "  --backend <name>   Emit code via a backend\n";
    std::cerr << "  --run              Execute the program directly via the VM\n\n";
    std::cerr << "Options:\n";
    std::cerr << "  -o <output>        Write output to a file (default: a.out for --compile)\n";
    std::cerr << "  -I <path>          Add include search path (can be repeated)\n";
    std::cerr << "  --list-backends    List available backends\n\n";
    std::cerr << "Available backends:\n";
    for (auto& name : slim::PluginRegistry::instance().availableBackends()) {
        std::cerr << "  " << name << "\n";
    }
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printUsage(argv[0]);
        return 1;
    }

    std::string inputFile;
    std::string backendName;
    std::string outputFile;
    bool runMode = false;
    bool compileMode = false;
    std::vector<std::string> includePaths;

    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "--backend" && i + 1 < argc) {
            backendName = argv[++i];
        } else if (arg == "--run") {
            runMode = true;
        } else if (arg == "--compile") {
            compileMode = true;
        } else if (arg == "-o" && i + 1 < argc) {
            outputFile = argv[++i];
        } else if (arg == "-I" && i + 1 < argc) {
            includePaths.push_back(argv[++i]);
        } else if (arg == "--help" || arg == "-h") {
            printUsage(argv[0]);
            return 0;
        } else if (arg == "--list-backends") {
            for (auto& name : slim::PluginRegistry::instance().availableBackends()) {
                std::cout << name << "\n";
            }
            return 0;
        } else {
            inputFile = arg;
        }
    }

    if (inputFile.empty()) {
        std::cerr << "error: no input file specified\n";
        return 1;
    }

    // ─── VM Run Mode ──────────────────────────────────────────────
    if (runMode) {
        slim::vm::VMContext ctx;
        for (auto& path : includePaths) {
            ctx.addIncludePath(path);
        }

        // Bind a basic print function
        ctx.bindFunction("print", [](slim::vm::VMContext&, const std::vector<slim::vm::Value>& args) -> slim::vm::Value {
            for (size_t i = 0; i < args.size(); i++) {
                if (i > 0) std::cout << " ";
                std::cout << args[i].toString();
            }
            std::cout << "\n";
            return slim::vm::Value::makeVoid();
        });

        slim::vm::VM vm(ctx);
        auto result = vm.run(inputFile);

        if (ctx.diagnostics().hasErrors()) {
            std::cerr << ctx.diagnostics().errorCount() << " error(s) found.\n";
            return 1;
        }

        // If main returned a non-void value, print it
        if (result.type != slim::vm::ValueType::Void) {
            std::cout << result.toString() << "\n";
        }
        return 0;
    }

    // ─── Compile Mode ─────────────────────────────────────────────
    if (compileMode) {
        // Default to cpp backend for compilation
        if (backendName.empty()) {
            backendName = "cpp";
        }

        // Read input file
        std::ifstream ifs(inputFile);
        if (!ifs) {
            std::cerr << "error: cannot open file '" << inputFile << "'\n";
            return 1;
        }
        std::ostringstream ss;
        ss << ifs.rdbuf();
        std::string source = ss.str();

        // Lex
        slim::Lexer lexer(source, inputFile);
        auto tokens = lexer.tokenize();

        // Parse
        slim::DiagnosticEngine diag;
        diag.setHandler(slim::defaultDiagnosticHandler);
        slim::Parser parser(std::move(tokens), diag);
        auto unit = parser.parse();
        unit.filename = inputFile;

        if (diag.hasErrors()) {
            std::cerr << diag.errorCount() << " error(s) found.\n";
            return 1;
        }

        // Create backend
        auto backend = slim::PluginRegistry::instance().createBackend(backendName);
        if (!backend) {
            std::cerr << "error: unknown backend '" << backendName << "'\n";
            printUsage(argv[0]);
            return 1;
        }

        // Emit to a temporary file
        auto stem = std::filesystem::path(inputFile).stem().string();
        auto tempPath = std::filesystem::temp_directory_path() / (stem + backend->fileExtension());
        std::string tempFile = tempPath.string();

        {
            std::ofstream ofs(tempFile);
            if (!ofs) {
                std::cerr << "error: cannot create temporary file '" << tempFile << "'\n";
                return 1;
            }
            if (!backend->emit(unit, ofs)) {
                std::cerr << "error: backend '" << backendName << "' failed to emit\n";
                return 1;
            }
        }

        // For the cpp backend, invoke the system C++ compiler
        if (backendName == "cpp") {
            if (outputFile.empty()) {
                outputFile = "a.out";
            }

            std::string cmd = "c++ -std=c++17 -o " + outputFile + " " + tempFile;
            std::cerr << "compiling: " << cmd << "\n";
            int ret = std::system(cmd.c_str());
            std::filesystem::remove(tempFile);

            if (ret != 0) {
                std::cerr << "error: compilation failed (exit code " << ret << ")\n";
                return 1;
            }

            std::cerr << "compiled: " << outputFile << "\n";
            return 0;
        }

        // For other backends, just emit to a file
        if (outputFile.empty()) {
            outputFile = stem + backend->fileExtension();
        }

        std::filesystem::rename(tempPath, outputFile);
        std::cerr << "emitted: " << outputFile << "\n";
        return 0;
    }

    // ─── Backend Emit Mode ────────────────────────────────────────
    if (backendName.empty()) {
        std::cerr << "error: no backend specified (use --backend <name> or --run)\n";
        printUsage(argv[0]);
        return 1;
    }

    // Read input file
    std::ifstream ifs(inputFile);
    if (!ifs) {
        std::cerr << "error: cannot open file '" << inputFile << "'\n";
        return 1;
    }
    std::ostringstream ss;
    ss << ifs.rdbuf();
    std::string source = ss.str();

    // Lex
    slim::Lexer lexer(source, inputFile);
    auto tokens = lexer.tokenize();

    // Parse
    slim::DiagnosticEngine diag;
    diag.setHandler(slim::defaultDiagnosticHandler);
    slim::Parser parser(std::move(tokens), diag);
    auto unit = parser.parse();
    unit.filename = inputFile;

    if (diag.hasErrors()) {
        std::cerr << diag.errorCount() << " error(s) found.\n";
        return 1;
    }

    // Emit via backend
    auto backend = slim::PluginRegistry::instance().createBackend(backendName);
    if (!backend) {
        std::cerr << "error: unknown backend '" << backendName << "'\n";
        printUsage(argv[0]);
        return 1;
    }

    if (outputFile.empty()) {
        // Write to stdout
        if (!backend->emit(unit, std::cout)) {
            std::cerr << "error: backend '" << backendName << "' failed to emit\n";
            return 1;
        }
    } else {
        std::ofstream ofs(outputFile);
        if (!ofs) {
            std::cerr << "error: cannot open output file '" << outputFile << "'\n";
            return 1;
        }
        if (!backend->emit(unit, ofs)) {
            std::cerr << "error: backend '" << backendName << "' failed to emit\n";
            return 1;
        }
    }

    return 0;
}
