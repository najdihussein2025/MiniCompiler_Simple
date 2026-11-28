// e8_modulo_double.cpp
// The remainder operator % only works on integers.
#include <iostream>
using namespace std;

int main() {
    double money = 17.5;
    int coins = money % 2;
    cout << coins << endl;
    return 0;
}
