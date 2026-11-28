// e1_lexical.cpp
// A typo while writing an e-mail address: '@' is not a C++ character.
#include <iostream>
using namespace std;

int main() {
    int price = 10;
    int quantity = 3;
    int total = price @ quantity;
    cout << total << endl;
    return 0;
}
