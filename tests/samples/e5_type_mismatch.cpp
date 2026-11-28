// e5_type_mismatch.cpp
// A number cannot be stored in a string variable.
#include <iostream>
using namespace std;

int main() {
    string name = "Hussein";
    int age = 21;
    name = age;
    cout << name << endl;
    return 0;
}
