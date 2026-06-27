#include "grammar.h"
#include "lr1.h"
#include "parser.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <cstring>


Grammar                  buildGrammar();
std::vector<std::string> tokenize(const std::string& line);
void                     printUsage(const char* prog);

//augmented grammar
Grammar buildGrammar() {
    Grammar g;

    g.augmentedStart = nonTerminal("S'");
    g.startSymbol    = nonTerminal("S");

    // Terminals
    g.terminals.insert(terminal("="));
    g.terminals.insert(terminal("*"));
    g.terminals.insert(terminal("id"));
    g.terminals.insert(END_OF_INPUT);

    // Non-terminals
    g.nonTerminals.insert(nonTerminal("S'"));
    g.nonTerminals.insert(nonTerminal("S"));
    g.nonTerminals.insert(nonTerminal("L"));
    g.nonTerminals.insert(nonTerminal("R"));

    // Productions in order; index must match id field
    g.productions.push_back({nonTerminal("S'"), {nonTerminal("S")},                                           0});
    g.productions.push_back({nonTerminal("S"),  {nonTerminal("L"), terminal("="), nonTerminal("R")},           1});
    g.productions.push_back({nonTerminal("S"),  {nonTerminal("R")},                                           2});
    g.productions.push_back({nonTerminal("L"),  {terminal("*"),    nonTerminal("R")},                         3});
    g.productions.push_back({nonTerminal("L"),  {terminal("id")},                                             4});
    g.productions.push_back({nonTerminal("R"),  {nonTerminal("L")},                                           5});

    g.computeFirstSets();
    return g;
}

// Split an input line into whitespace-separated tokens
std::vector<std::string> tokenize(const std::string& line) {
    std::vector<std::string> tokens;
    std::istringstream ss(line);
    std::string tok;
    while (ss >> tok) tokens.push_back(tok);
    return tokens;
}

int main(int argc, char* argv[]) {
    //Defaults: canonical test string and output file
    std::string inputStr  = "id = * id";
    std::string outFile   = "lr1_data.json";

    bool        doReport  = false;
    bool        doTrace   = false;
    bool        quiet     = false;
    bool        jsonStdout = false;

     for (int i = 1; i < argc; i++) {
        if (std::strcmp(argv[i], "-h") == 0 || std::strcmp(argv[i], "--help") == 0) {
            printUsage(argv[0]);
            return 0;
        } else if (std::strcmp(argv[i], "-r") == 0 || std::strcmp(argv[i], "--report") == 0) {
            doReport = true;
        } else if (std::strcmp(argv[i], "-t") == 0 || std::strcmp(argv[i], "--trace") == 0) {
            doTrace = true;
        } else if (std::strcmp(argv[i], "-q") == 0 || std::strcmp(argv[i], "--quiet") == 0) {
            quiet = true;
        } else if (std::strcmp(argv[i], "-j") == 0 || std::strcmp(argv[i], "--json") == 0) {
            jsonStdout = true;
        } else if ((std::strcmp(argv[i], "-o") == 0 || std::strcmp(argv[i], "--output") == 0) && i + 1 < argc) {
            outFile = argv[++i];
        } else {
            // Treat as input string
            inputStr = argv[i];
        }
    }

    //Build grammar and LR(1) automaton
    Grammar    g       = buildGrammar();
    LR1Builder builder(g);
    builder.build();

    // Parse the input string and record every step
    std::vector<std::string> tokens = tokenize(inputStr);
    Parser      parser(g, builder.getTable());
    ParseResult result = parser.parse(tokens);

     if (!quiet) {
        std::cout << "Input      : " << inputStr                                       << "\n";
        std::cout << "States     : " << builder.getStates().size()                     << "\n";
        std::cout << "Conflicts  : " << (builder.getTable().hasConflict ? "YES" : "NONE") << "\n";
        std::cout << "Result     : " << (result.accepted ? "ACCEPTED" : "REJECTED")   << "\n";
        std::cout << "Steps      : " << result.steps.size()                            << "\n";
        if (!result.errorMessage.empty())
            std::cerr << "Error      : " << result.errorMessage << "\n";
    }

    std::string json = serializeToJSON(
        g,
        builder.getStates(),
        builder.transitions_,
        builder.getTable(),
        result
    );
 
    if (jsonStdout) {
        std::cout << json;
    } else {
        std::ofstream out(outFile);
        if (!out) {
            std::cerr << "Error: cannot open " << outFile << " for writing\n";
            return 1;
        }
        out << json;
        if (!quiet) std::cout << "JSON       : " << outFile << "\n";
    }
 
    return result.accepted ? 0 : 1;
}