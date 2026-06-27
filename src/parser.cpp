#include "parser.h"
#include <sstream>
#include <algorithm>
#include <stdexcept>

Parser::Parser(Grammar& g, ParseTable& t) : grammar_(g), table_(t) {}

// Run the LR(1) stack-driven parse and record every step for the trace.
ParseResult Parser::parse(const std::vector<std::string>& tokens) {
    ParseResult result;
    result.accepted = false;

    // Append end-of-input marker
    std::vector<std::string> input = tokens;
    input.push_back("$");

    std::vector<int>         stateStack  = {0};
    std::vector<std::string> symbolStack = {};
    int pos = 0;

    while (true) {
        int curState        = stateStack.back();
        const std::string& curToken = input[static_cast<size_t>(pos)];

        // Capture snapshot before acting
        ParseStep step;
        step.stateStack        = stateStack;
        step.symbolStack       = symbolStack;
        step.input             = std::vector<std::string>(input.begin() + pos, input.end());
        step.reduceProduction  = -1;

        // Look up action
        auto rowIt = table_.action.find(curState);
        if (rowIt == table_.action.end() ||
            rowIt->second.find(curToken) == rowIt->second.end() ||
            rowIt->second.at(curToken).type == ActionType::ERROR) {

            step.action     = "Error: no action for state " + std::to_string(curState) +
                              " on '" + curToken + "'";
            step.actionType = "error";
            result.steps.push_back(step);
            result.errorMessage = step.action;
            return result;
        }

        const Action& act = rowIt->second.at(curToken);

        if (act.type == ActionType::SHIFT) {
            step.action     = "Shift " + curToken + ", go to state " + std::to_string(act.value);
            step.actionType = "shift";
            result.steps.push_back(step);

            stateStack.push_back(act.value);
            symbolStack.push_back(curToken);
            pos++;

        } else if (act.type == ActionType::REDUCE) {
            const Production& prod  = grammar_.productions[static_cast<size_t>(act.value)];
            int               rhsLen = static_cast<int>(prod.rhs.size());

            std::string prodStr = prod.lhs.name + " ->";
            for (const auto& s : prod.rhs) prodStr += " " + s.name;

            step.action            = "Reduce by: " + prodStr;
            step.actionType        = "reduce";
            step.reduceProduction  = act.value;
            result.steps.push_back(step);

            // Pop rhs length worth of states and symbols
            for (int i = 0; i < rhsLen; i++) {
                stateStack.pop_back();
                symbolStack.pop_back();
            }

            // Push lhs symbol and look up GOTO
            symbolStack.push_back(prod.lhs.name);
            int topState = stateStack.back();

            auto gotoRow = table_.gotoTable.find(topState);
            if (gotoRow == table_.gotoTable.end() ||
                gotoRow->second.find(prod.lhs.name) == gotoRow->second.end()) {
                result.errorMessage = "GOTO error: no entry for state " +
                                      std::to_string(topState) + " on " + prod.lhs.name;
                return result;
            }
            stateStack.push_back(gotoRow->second.at(prod.lhs.name));

        } else if (act.type == ActionType::ACCEPT) {
            step.action     = "Accept! Input parsed successfully.";
            step.actionType = "accept";
            result.steps.push_back(step);
            result.accepted = true;
            return result;
        }
    }
}

// ---- JSON helpers ----

static std::string jsonStr(const std::string& s) {
    std::string out = "\"";
    for (char c : s) {
        if      (c == '"')  out += "\\\"";
        else if (c == '\\') out += "\\\\";
        else if (c == '\n') out += "\\n";
        else                out += c;
    }
    out += "\"";
    return out;
}

static std::string actionToStr(const Action& act) {
    switch (act.type) {
        case ActionType::SHIFT:  return "s" + std::to_string(act.value);
        case ActionType::REDUCE: return "r" + std::to_string(act.value);
        case ActionType::ACCEPT: return "acc";
        default:                 return "";
    }
}

// ---- JSON serializer ----

std::string toJSON(
    const Grammar&                                    g,
    const std::vector<State>&                         states,
    const std::map<int, std::map<std::string, int>>& transitions,
    const ParseTable&                                 table,
    const ParseResult&                                result
) {
    std::ostringstream o;
    o << "{\n";

    // Productions
    o << "\"productions\": [\n";
    for (int i = 0; i < static_cast<int>(g.productions.size()); i++) {
        const auto& p = g.productions[static_cast<size_t>(i)];
        o << "  {\"id\":" << p.id
          << ", \"lhs\":"  << jsonStr(p.lhs.name)
          << ", \"rhs\":[";
        for (int j = 0; j < static_cast<int>(p.rhs.size()); j++) {
            if (j > 0) o << ",";
            o << jsonStr(p.rhs[static_cast<size_t>(j)].name);
        }
        o << "]}";
        if (i + 1 < static_cast<int>(g.productions.size())) o << ",";
        o << "\n";
    }
    o << "],\n";

    // States with LR(1) items
    o << "\"states\": [\n";
    for (int i = 0; i < static_cast<int>(states.size()); i++) {
        const auto& s = states[static_cast<size_t>(i)];
        o << "  {\"id\":" << s.id << ", \"items\":[\n";
        bool firstItem = true;
        for (const auto& item : s.items) {
            if (!firstItem) o << ",\n";
            firstItem = false;
            const auto& prod = g.productions[static_cast<size_t>(item.productionId)];
            // Build: A -> alpha . beta , la
            std::string str = prod.lhs.name + " ->";
            for (int j = 0; j <= static_cast<int>(prod.rhs.size()); j++) {
                if (j == item.dotPos) str += " .";
                if (j < static_cast<int>(prod.rhs.size()))
                    str += " " + prod.rhs[static_cast<size_t>(j)].name;
            }
            str += ", " + item.lookahead.name;
            o << "    " << jsonStr(str);
        }
        o << "\n  ]}";
        if (i + 1 < static_cast<int>(states.size())) o << ",";
        o << "\n";
    }
    o << "],\n";

    // Transitions (for the state graph)
    o << "\"transitions\": [\n";
    bool firstTrans = true;
    for (const auto& [from, edges] : transitions) {
        for (const auto& [sym, to] : edges) {
            if (!firstTrans) o << ",\n";
            firstTrans = false;
            o << "  {\"from\":" << from
              << ", \"to\":"    << to
              << ", \"label\":" << jsonStr(sym) << "}";
        }
    }
    o << "\n],\n";

    // ACTION table
    o << "\"actionTable\": {\n";
    bool firstRow = true;
    for (const auto& [stId, row] : table.action) {
        if (!firstRow) o << ",\n";
        firstRow = false;
        o << "  \"" << stId << "\": {";
        bool firstCell = true;
        for (const auto& [tok, act] : row) {
            if (!firstCell) o << ", ";
            firstCell = false;
            o << jsonStr(tok) << ":" << jsonStr(actionToStr(act));
        }
        o << "}";
    }
    o << "\n},\n";

    // GOTO table
    o << "\"gotoTable\": {\n";
    firstRow = true;
    for (const auto& [stId, row] : table.gotoTable) {
        if (!firstRow) o << ",\n";
        firstRow = false;
        o << "  \"" << stId << "\": {";
        bool firstCell = true;
        for (const auto& [nt, nextSt] : row) {
            if (!firstCell) o << ", ";
            firstCell = false;
            o << jsonStr(nt) << ":" << nextSt;
        }
        o << "}";
    }
    o << "\n},\n";

    // Terminal and non-terminal lists (for table column headers)
    o << "\"terminals\": [";
    bool ft = true;
    for (const auto& t : g.terminals) {
        if (!ft) o << ",";
        ft = false;
        o << jsonStr(t.name);
    }
    o << "],\n";

    o << "\"nonTerminals\": [";
    ft = true;
    for (const auto& nt : g.nonTerminals) {
        if (!ft) o << ",";
        ft = false;
        o << jsonStr(nt.name);
    }
    o << "],\n";

    // Conflict summary
    o << "\"hasConflict\":" << (table.hasConflict ? "true" : "false") << ",\n";
    o << "\"conflicts\": [";
    for (int i = 0; i < static_cast<int>(table.conflicts.size()); i++) {
        if (i > 0) o << ",";
        o << jsonStr(table.conflicts[static_cast<size_t>(i)]);
    }
    o << "],\n";

    // Parse trace
    o << "\"parseResult\": {\n";
    o << "  \"accepted\":"     << (result.accepted ? "true" : "false") << ",\n";
    o << "  \"errorMessage\":" << jsonStr(result.errorMessage)         << ",\n";
    o << "  \"steps\": [\n";
    for (int i = 0; i < static_cast<int>(result.steps.size()); i++) {
        const auto& step = result.steps[static_cast<size_t>(i)];
        o << "    {\n";

        o << "      \"stateStack\":[";
        for (int j = 0; j < static_cast<int>(step.stateStack.size()); j++) {
            if (j > 0) o << ",";
            o << step.stateStack[static_cast<size_t>(j)];
        }
        o << "],\n";

        o << "      \"symbolStack\":[";
        for (int j = 0; j < static_cast<int>(step.symbolStack.size()); j++) {
            if (j > 0) o << ",";
            o << jsonStr(step.symbolStack[static_cast<size_t>(j)]);
        }
        o << "],\n";

        o << "      \"input\":[";
        for (int j = 0; j < static_cast<int>(step.input.size()); j++) {
            if (j > 0) o << ",";
            o << jsonStr(step.input[static_cast<size_t>(j)]);
        }
        o << "],\n";

        o << "      \"action\":"          << jsonStr(step.action)     << ",\n";
        o << "      \"actionType\":"      << jsonStr(step.actionType) << ",\n";
        o << "      \"reduceProduction\":" << step.reduceProduction   << "\n";
        o << "    }";
        if (i + 1 < static_cast<int>(result.steps.size())) o << ",";
        o << "\n";
    }
    o << "  ]\n";
    o << "}\n}\n";
    return o.str();
}
