#include <cassert>
#include <iostream>
#include "../src/NoteStore.h"
int main() {
    NoteStore s;
    auto a = s.create("Shopping", "milk and eggs", {"home"});
    auto b = s.create("Study plan", "revise graphs", {"exam"});
    assert(a && b && a->id != b->id);
    assert(!s.create("", "no title", {}));
    assert(s.list("MILK", "").size() == 1);          // case-insensitive search
    assert(s.list("", "exam").size() == 1);          // tag filter
    assert(s.update(a->id, "Shopping", "milk, eggs, bread", {"home"}));
    assert(s.get(a->id)->body.find("bread") != std::string::npos);
    assert(s.erase(b->id) && !s.get(b->id) && !s.erase(b->id));
    std::cout << "store_test passed\n";
    return 0;
}
