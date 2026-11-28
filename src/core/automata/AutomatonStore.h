// AutomatonStore.h
// Keeps every automaton of the application in a fixed-size ARRAY OF STRUCTURES,
// as required by the project brief (section 4.1): insert, delete and search by unique ID.
#pragma once

#include "Automaton.h"

#include <string>

class AutomatonStore {
public:
    static constexpr int CAPACITY = 32;

    // Adds a copy of `automaton`. Fails (returns false + reason) if the ID is already used
    // or the array is full.
    bool insert(const Automaton& automaton, std::string* error = nullptr);

    // Removes the automaton with this ID; later elements shift left to keep the array compact.
    bool remove(int id);

    // Linear search by ID: the slot index of that automaton, or -1 when not found.
    // (The search looks at slots 0, 1, ..., index: index + 1 slots in all.)
    int indexOfId(int id) const;

    // The same search, returning the automaton itself, or nullptr when not found.
    const Automaton* findById(int id) const;
    Automaton* findById(int id);

    int size() const { return count; }
    int capacity() const { return CAPACITY; }
    const Automaton& at(int index) const { return items[index]; }   // 0 <= index < size()

    int nextFreeId() const;   // smallest positive ID not in use (handy for the GUI)

private:
    Automaton items[CAPACITY];   // the array of structures
    int count = 0;               // number of used slots, always items[0 .. count-1]
};
