// Places where C++ and Java do not behave the same way. Each one is translated so that the
// Java program still prints exactly what the C++ program prints.
#include <iostream>
#include <string>
using namespace std;

int main() {
    // cin >> c reads one character; the rest of the word is left for the next read.
    char first;
    string rest;
    double price;
    cin >> first >> rest >> price;
    cout << first << " " << rest << " " << price * 2 << endl;

    // Escape sequences that Java does not have: \? and \x41.
    cout << "question\?\tletter \x41" << endl;

    // C++ prints a negative zero as -0.
    double zero = 0;
    cout << -zero << " " << 0 * -1.5 << endl;

    // Booleans compared with < and >= are turned into 1 and 0 first.
    bool yes = true;
    bool no = false;
    cout << (no < yes) << (yes >= no) << (yes == no) << endl;

    float f = -(-5.25);
    int n = 17;
    n %= 5;
    int eight = 010;
    cout << f << " " << n << " " << eight << " " << (n < eight) << endl;

    string greeting = "Hello";
    greeting = greeting + ", " + "world";
    cout << greeting << endl;
    return 0;
}
