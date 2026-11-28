// AutomatonStore.cpp
// The array of structures: insert, delete (remove) and search by ID.
#include "AutomatonStore.h"

bool AutomatonStore::insert(const Automaton& automaton, std::string* error)
{
    if (findById(automaton.id) != nullptr) {
        if (error)
            *error = "An automaton with ID " + std::to_string(automaton.id) + " already exists.";
        return false;
    }
    if (count == CAPACITY) {
        if (error)
            *error = "The store is full (" + std::to_string(CAPACITY) + " automata).";
        return false;
    }
    items[count] = automaton;
    ++count;
    return true;
}

bool AutomatonStore::remove(int id)
{
    const int index = indexOfId(id);
    if (index < 0)
        return false;

    // Shift everything after the removed slot one place to the left.
    for (int j = index; j < count - 1; ++j)
        items[j] = items[j + 1];
    items[count - 1] = Automaton();
    --count;
    return true;
}

int AutomatonStore::indexOfId(int id) const
{
    for (int i = 0; i < count; ++i) {
        if (items[i].id == id)
            return i;
    }
    return -1;
}

const Automaton* AutomatonStore::findById(int id) const
{
    const int index = indexOfId(id);
    return index < 0 ? nullptr : &items[index];
}

Automaton* AutomatonStore::findById(int id)
{
    const AutomatonStore* self = this;
    return const_cast<Automaton*>(self->findById(id));
}

int AutomatonStore::nextFreeId() const
{
    int candidate = 1;
    while (findById(candidate) != nullptr)
        ++candidate;
    return candidate;
}
