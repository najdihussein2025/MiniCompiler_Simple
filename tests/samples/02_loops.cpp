// 02_loops.cpp
// for and while loops: a running sum, a factorial, a countdown and a small
// multiplication table built with nested loops.
#include <iostream>
using namespace std;

int main() {
    // Sum of the numbers 1..10
    int sum = 0;
    for (int i = 1; i <= 10; i++) {
        sum += i;
    }
    cout << "sum(1..10) = " << sum << endl;

    // 7! computed with a while loop
    int n = 7;
    int factorial = 1;
    int k = n;
    while (k > 1) {
        factorial *= k;
        k--;
    }
    cout << n << "! = " << factorial << endl;

    // Countdown with a step of 3
    cout << "countdown:";
    for (int t = 10; t >= 0; t -= 3)
        cout << " " << t;
    cout << endl;

    // Multiplication table 1..4
    for (int row = 1; row <= 4; row++) {
        for (int col = 1; col <= 4; col++) {
            cout << row * col << "\t";
        }
        cout << endl;
    }

    // Powers of two below 100, doubling with *=
    int power = 1;
    int steps = 0;
    while (power < 100) {
        power *= 2;
        steps++;
    }
    cout << "first power of two >= 100 is " << power << " after " << steps << " steps" << endl;

    // Halving a number with /= until it reaches 0
    int value = 1000;
    while (value) {
        cout << value << " ";
        value /= 7;
    }
    cout << endl;
    return 0;
}
