#include "slim/core/Lexer.h"
#include "slim/core/Parser.h"
#include "slim/core/Diagnostics.h"
#include "slim/plugin/PluginRegistry.h"

// Include backends so they self-register via SLIM_REGISTER_BACKEND
#include "slim/backends/GLSLBackend.h"
#include "slim/backends/HLSLBackend.h"
#include "slim/backends/MSLBackend.h"
#include "slim/backends/SPIRVBackend.h"
#include "slim/backends/CppBackend.h"

#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

static void printUsage(const char* progName) {
    std::cerr << "Usage: " << progName << " <input.slim> --backend <name> [-o <output>]\n\n";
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

    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "--backend" && i + 1 < argc) {
            backendName = argv[++i];
        } else if (arg == "-o" && i + 1 < argc) {
            outputFile = argv[++i];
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

    if (backendName.empty()) {
        std::cerr << "error: no backend specified (use --backend <name>)\n";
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
