// 10_numbers.cpp
// The places where languages disagree: how numbers are printed, how negative numbers are
// divided, booleans used as numbers, a variable hidden by an inner one, and the exit code.
// Every translation must print exactly what this C++ program prints and exit with code 3.
#include <iostream>
using namespace std;

int main() {
    double big = 123456789.0;
    double huge = 100000000000000000000.0;
    double tiny = 0.000012345;
    double third = 1.0 / 3.0;
    cout << big << " " << huge << " " << tiny << " " << third << endl;

    float step = 0.1;
    float sum = 0.0;
    for (int i = 0; i < 10; i++) {
        sum += step;
    }
    cout << "ten steps of 0.1: " << sum << ", exact? " << (sum == 1.0) << endl;
    double negativeZero = -0.0;
    cout << "negative zero: " << negativeZero << endl;

    int a = -7;
    int b = 2;
    cout << a / b << " " << a % b << " " << -a / b << " " << a / -b << endl;
    bool small = a < b;
    int asNumber = small;
    cout << "true as a number: " << asNumber << ", small && b = " << (small && b) << endl;

    int countdown = 3;
    while (countdown) {
        cout << countdown << " ";
        countdown--;
    }
    cout << "go" << endl;
    {
        int a = 100;
        cout << "inner a = " << a << endl;
    }
    cout << "outer a = " << a << endl;
    if (big > 1000000.0) {
        return 3;
    }
    return 0;
}
