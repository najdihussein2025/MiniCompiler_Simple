// e6_string_arith.cpp
// In C++, "Total: " + 5 is not concatenation, so C++ rejects string + int.
#include <iostream>
using namespace std;

int main() {
    int score = 95;
    string message = "Total: " + score;
    cout << message << endl;
    return 0;
}
