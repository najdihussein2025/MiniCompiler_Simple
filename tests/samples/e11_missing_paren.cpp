// e11_missing_paren.cpp
// The while condition is missing its closing parenthesis.
#include <iostream>
using namespace std;

int main() {
    int n = 3;
    while (n > 0 {
        n--;
    }
    return 0;
}
