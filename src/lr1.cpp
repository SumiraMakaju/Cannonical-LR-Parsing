#include "lr1.h"
//#include <stdexcept>
#include <algorithm>
#include <iomanip>
#include <sstream>

std::string LR1Item::toString(const Grammar& g) const {
    const Production& prod = g.productions[static_cast<size_t>(productionId)];
    std::string s = prod.lhs.name + " ->";
    for (int i = 0; i <= static_cast<int>(prod.rhs.size()); i++) {
        if (i == dotPos) s += " .";
        if (i < static_cast<int>(prod.rhs.size()))
            s += " " + prod.rhs[static_cast<size_t>(i)].name;
    }
    s += ",  " + lookahead.name;
    return s;
}

LR1Builder::LR1Builder(Grammar& g) : grammar_(g) {}

ItemSet LR1Builder::closure(const ItemSet& items) {
    ItemSet result = items;
    bool changed = true;

    while (changed) {
        changed = false;
        ItemSet toAdd;

        for (const auto& item : result) {
            const Production& prod = grammar_.productions[item.productionId];

            // Dot at end: nothing to expand
            if (item.dotPos >= static_cast<int>(prod.rhs.size())) continue;

            const Symbol& nextSym = prod.rhs[item.dotPos];

            // Only expand non-terminals
            if (nextSym.isTerminal) continue;

            // beta = symbols after the dot's next symbol
            std::vector<Symbol> beta(
                prod.rhs.begin() + item.dotPos + 1,
                prod.rhs.end()
            );

            // For each production B -> gamma
            for (const auto& p : grammar_.productions) {
                if (!(p.lhs == nextSym)) continue;

                // New lookaheads = FIRST(beta + current lookahead)
                std::set<Symbol> newLookaheads = grammar_.first(beta, item.lookahead);

                for (const auto& la : newLookaheads) {
                    if (la == EPSILON) continue;
                    LR1Item newItem{p.id, 0, la};
                    if (result.find(newItem) == result.end() &&
                        toAdd.find(newItem)  == toAdd.end()) {
                        toAdd.insert(newItem);
                        changed = true;
                    }
                }
            }
        }

        result.insert(toAdd.begin(), toAdd.end());
    }

    return result;
}


ItemSet LR1Builder::gotoSet(const ItemSet& items, const Symbol& sym) {
    ItemSet kernel;

    for (const auto& item : items) {
        const Production& prod = grammar_.productions[item.productionId];
        if (item.dotPos >= static_cast<int>(prod.rhs.size())) continue;
        if (prod.rhs[item.dotPos] == sym) {
            kernel.insert({item.productionId, item.dotPos + 1, item.lookahead});
        }
    }

    if (kernel.empty()) return {};
    return closure(kernel);
}

// Return the id of an existing state whose items match, or create a new one.
int LR1Builder::findOrAddState(const ItemSet& items) {
    for (const auto& s : states_) {
        if (s.items == items) return s.id;
    }
    int id = static_cast<int>(states_.size());
    states_.push_back({id, items});
    return id;
}

// Build the full canonical LR(1) collection and record all transitions
void LR1Builder::build() {
    // Seed: [S' -> . S , $]
    LR1Item startItem{0, 0, END_OF_INPUT};
    ItemSet initialSet = closure({startItem});
    findOrAddState(initialSet);

    // BFS over all states
    for (int i = 0; i < static_cast<int>(states_.size()); i++) {
        // Collect every symbol that appears after a dot
        std::set<Symbol> symsAfterDot;
        for (const auto& item : states_[i].items) {
            const Production& prod = grammar_.productions[item.productionId];
            if (item.dotPos < static_cast<int>(prod.rhs.size())) {
                symsAfterDot.insert(prod.rhs[item.dotPos]);
            }
        }

        // Compute GOTO for each such symbol and record the transition
        for (const auto& sym : symsAfterDot) {
            ItemSet nextItems = gotoSet(states_[i].items, sym);
            if (nextItems.empty()) continue;
            int nextId = findOrAddState(nextItems);
            transitions_[states_[i].id][sym.name] = nextId;
        }
    }

    buildTable();
}

// Fill the ACTION and GOTO entries 
void LR1Builder::buildTable() {
    for (const auto& state : states_) {
        for (const auto& item : state.items) {
            const Production& prod = grammar_.productions[item.productionId];

            if (item.dotPos < static_cast<int>(prod.rhs.size())) {
                // Dot not at end
                const Symbol& nextSym = prod.rhs[item.dotPos];
                auto it = transitions_[state.id].find(nextSym.name);
                if (it == transitions_[state.id].end()) continue;

                if (nextSym.isTerminal) {
                    //shift
                    Action act{ActionType::SHIFT, it->second};
                    auto& cell = table_.action[state.id][nextSym.name];

                    if (cell.type != ActionType::ERROR &&
                        !(cell.type == ActionType::SHIFT && cell.value == act.value)) {
                        table_.hasConflict = true;
                        table_.conflicts.push_back(
                            "Shift-reduce conflict in state " +
                            std::to_string(state.id) + " on " + nextSym.name);
                    }
                    cell = act;
                } else {
                    //goto
                    table_.gotoTable[state.id][nextSym.name] = it->second;
                }

            } else {
                // Dot at end: reduce or accept
                if (prod.lhs == grammar_.augmentedStart &&
                    item.lookahead == END_OF_INPUT) {
                    // ACCEPT
                    table_.action[state.id]["$"] = {ActionType::ACCEPT, 0};
                } else {
                    // REDUCE
                    Action act{ActionType::REDUCE, prod.id};
                    auto& cell = table_.action[state.id][item.lookahead.name];

                    if (cell.type != ActionType::ERROR) {
                        if (cell.type == ActionType::SHIFT) {
                            table_.hasConflict = true;
                            table_.conflicts.push_back(
                                "Shift-reduce conflict in state " +
                                std::to_string(state.id) + " on " + item.lookahead.name);
                        } else if (cell.type == ActionType::REDUCE &&
                                   cell.value != act.value) {
                            table_.hasConflict = true;
                            table_.conflicts.push_back(
                                "Reduce-reduce conflict in state " +
                                std::to_string(state.id) + " on " + item.lookahead.name);
                        }
                    } else {
                        cell = act;
                    }
                }
            }
        }
    }
}

void LR1Builder::printTable(std::ostream& out) const {
    auto actionStr = [](const Action& a) -> std::string {
        switch (a.type) {
            case ActionType::SHIFT:  return "s" + std::to_string(a.value);
            case ActionType::REDUCE: return "r" + std::to_string(a.value);
            case ActionType::ACCEPT: return "acc";
            default:                 return ".";
        }
    };
 
    // Collect ordered terminal and non-terminal columns
    std::vector<std::string> terms, nts;
    for (const auto& t : grammar_.terminals) {
        if (t != END_OF_INPUT) terms.push_back(t.name);
    }
    terms.push_back("$");
    for (const auto& nt : grammar_.nonTerminals) {
        if (nt != grammar_.augmentedStart) nts.push_back(nt.name);
    }
    std::sort(terms.begin(), terms.end());
    std::sort(nts.begin(), nts.end());
 
    const int W = 7;
    out << "\n=== Parse Table ===\n";
    out << std::setw(6) << "State";
    out << "  ";
    for (const auto& t : terms) out << std::setw(W) << t;
    out << "  ";
    for (const auto& n : nts)  out << std::setw(W) << n;
    out << "\n" << std::string(6 + 3 + terms.size() * W + 3 + nts.size() * W, '-') << "\n";
 
    for (const auto& state : states_) {
        out << std::setw(6) << state.id << "  ";
        for (const auto& t : terms) {
            auto rowIt = table_.action.find(state.id);
            if (rowIt != table_.action.end()) {
                auto colIt = rowIt->second.find(t);
                if (colIt != rowIt->second.end()) {
                    out << std::setw(W) << actionStr(colIt->second);
                    continue;
                }
            }
            out << std::setw(W) << ".";
        }
        out << "  ";
        for (const auto& n : nts) {
            auto rowIt = table_.gotoTable.find(state.id);
            if (rowIt != table_.gotoTable.end()) {
                auto colIt = rowIt->second.find(n);
                if (colIt != rowIt->second.end()) {
                    out << std::setw(W) << colIt->second;
                    continue;
                }
            }
            out << std::setw(W) << ".";
        }
        out << "\n";
    }
 
    out << "\nConflicts: " << (table_.hasConflict ? "YES" : "NONE") << "\n";
    for (const auto& c : table_.conflicts) out << "  " << c << "\n";
}