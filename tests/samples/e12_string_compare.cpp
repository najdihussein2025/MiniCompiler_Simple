// e12_string_compare.cpp
// Comparing a string with a number is a type error.
#include <iostream>
using namespace std;

int main() {
    string answer = "42";
    if (answer == 42) {
        cout << "correct" << endl;
    }
    return 0;
}
