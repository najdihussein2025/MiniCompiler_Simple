// e13_number_too_large.cpp
// A phone number does not fit in an int (the largest int is 2147483647).
#include <iostream>
using namespace std;

int main() {
    string owner = "Hussein";
    int phone = 96170123456;
    cout << owner << ": " << phone << endl;
    return 0;
}
