#pragma once
#include "lr1.h"
#include <string>
#include <vector>
#include <iostream>

struct ParseStep {
    std::vector<int>         stateStack;
    std::vector<std::string> symbolStack;
    std::vector<std::string> remainingInput;       
    std::string              action;     
    std::string              actionType;  
    int                      reduceProduction; 
};

struct ParseResult {
    bool                    accepted;
    std::string             errorMessage;
    std::vector<ParseStep>  steps;
};

//Stack-driven
class Parser {
public:
    Parser(Grammar& g, ParseTable& t);
    ParseResult parse(const std::vector<std::string>& tokens);

private:
    Grammar&    grammar_;
    ParseTable& table_;
};

std::string serializeToJSON(
    const Grammar&                                   g,
    const std::vector<State>&                        states,
    const std::map<int, std::map<std::string, int>>& transitions,
    const ParseTable&                                table,
    const ParseResult&                               result
);

void printParseTrace(const ParseResult& result, std::ostream& out = std::cout);


void printFullReport(
    const Grammar&     g,
    const LR1Builder&  builder,
    const ParseResult& result,
    std::ostream&      out = std::cout
);
