// 01_hello.cpp
// The smallest useful program: print a greeting and a little arithmetic.
#include <iostream>
using namespace std;

int main() {
    string course = "Theory of Computation";
    int year = 2026;

    cout << "Hello, C++!" << endl;
    cout << "Course: " << course << endl;
    cout << "Year: " << year << ", next year: " << year + 1 << endl;
    return 0;
}
