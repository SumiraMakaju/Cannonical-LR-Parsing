#include "grammar.h"
#include "lr1.h"
#include "parser.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <string>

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

    if (argc >= 2) inputStr = argv[1];
    if (argc >= 3) outFile  = argv[2];

    //Build grammar and LR(1) automaton
    Grammar    g       = buildGrammar();
    LR1Builder builder(g);
    builder.build();

    // Parse the input string and record every step
    std::vector<std::string> tokens = tokenize(inputStr);
    Parser      parser(g, builder.getTable());
    ParseResult result = parser.parse(tokens);

    //Serialize everything to JSON for the frontend
    std::string json = toJSON(
        g,
        builder.getStates(),
        builder.transitions_,
        builder.getTable(),
        result
    );

    std::ofstream out(outFile);
    if (!out) {
        std::cerr << "Error: cannot open " << outFile << " for writing\n";
        return 1;
    }
    out << json;
    out.close();

    // Print summary to stdout
    std::cout << "States     : " << builder.getStates().size()         << "\n";
    std::cout << "Conflicts  : " << (builder.getTable().hasConflict ? "YES" : "NONE") << "\n";
    std::cout << "Result     : " << (result.accepted ? "ACCEPTED" : "REJECTED")       << "\n";
    std::cout << "Steps      : " << result.steps.size()                << "\n";
    std::cout << "Output     : " << outFile                            << "\n";

    if (!result.accepted && !result.errorMessage.empty()) {
        std::cerr << "Parse error: " << result.errorMessage << "\n";
    }

    return result.accepted ? 0 : 1;
}
