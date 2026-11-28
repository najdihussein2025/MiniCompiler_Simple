// e9_else_without_if.cpp
// Missing braces: only the first line after the if belongs to it, so the second cout
// ends the if statement and the else that follows has no if to attach to.
#include <iostream>
using namespace std;

int main() {
    int n = 4;
    if (n % 2 == 0)
        cout << "even" << endl;
        cout << "checked" << endl;
    else
        cout << "odd" << endl;
    return 0;
}
