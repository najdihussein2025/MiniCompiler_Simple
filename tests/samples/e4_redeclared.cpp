// e4_redeclared.cpp
// The same name declared twice in one scope. (Declaring it again in an inner block
// would be allowed: that is shadowing.)
#include <iostream>
using namespace std;

int main() {
    int counter = 0;
    counter++;
    double counter = 2.5;
    cout << counter << endl;
    return 0;
}
