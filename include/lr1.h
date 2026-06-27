#pragma once
#include "grammar.h"
#include <vector>
#include <map>
#include <set>
#include <string>
#include <iostream>

struct LR1Item {
    int productionId;
    int dotPos;
    Symbol lookahead;

    bool operator<(const LR1Item& o) const {
        if (productionId != o.productionId) return productionId < o.productionId;
        if (dotPos != o.dotPos) return dotPos < o.dotPos;
        return lookahead < o.lookahead;
    }
    bool operator==(const LR1Item& o) const {
        return productionId == o.productionId &&
               dotPos       == o.dotPos       &&
               lookahead    == o.lookahead;
    }

     std::string toString(const Grammar& g) const;
};

using ItemSet = std::set<LR1Item>;

// One state in the LR(1) automaton
struct State {
    int id;
    ItemSet items;
    bool operator==(const State& o) const { return items == o.items; }
};

// Action types stored in the parse table
enum class ActionType { ERROR, SHIFT, REDUCE, ACCEPT };

struct Action {
    ActionType type  = ActionType::ERROR;
    int        value = 0; // state id for SHIFT, production id for REDUCE
};

//LR(1) parse table
struct ParseTable {
    std::map<int, std::map<std::string, Action>> action;
    std::map<int, std::map<std::string, int>>    gotoTable;
    bool hasConflict = false;
    std::vector<std::string> conflicts;
};

// Constructs the canonical LR(1) collection and fills the parse table
class LR1Builder {
public:
    explicit LR1Builder(Grammar& g);

    // Run
    void build();

    ParseTable&         getTable()  { return table_; }
    std::vector<State>& getStates() { return states_; }
    const ParseTable&   getTable()const { return table_; }

    // Transition map: transitions_[fromState][symbolName] = toState
    std::map<int, std::map<std::string, int>> transitions_;

    void printStates(std::ostream& out = std::cout) const;
    void printTable(std::ostream& out = std::cout) const;

private:
    Grammar&            grammar_;
    std::vector<State>  states_;
    ParseTable          table_;

    //LR(1) closure
    ItemSet closure(const ItemSet& items);

    //GOTO function: advance dot over sym in each item, then close
    ItemSet gotoSet(const ItemSet& items, const Symbol& sym);

    // Return id of matching state, adding it if new
    int findOrAddState(const ItemSet& items);

    //Fill ACTION and GOTO table
    void buildTable();
};
