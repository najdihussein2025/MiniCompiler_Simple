// 03_conditions.cpp
// Decisions: if / else chains, nested ifs, the dangling else, && || ! and an int used
// directly as a condition (non-zero means true).
#include <iostream>
using namespace std;

int main() {
    int temperature = 23;

    if (temperature < 0) {
        cout << "freezing" << endl;
    } else if (temperature < 15) {
        cout << "cold" << endl;
    } else if (temperature < 25) {
        cout << "pleasant" << endl;
    } else {
        cout << "hot" << endl;
    }

    // Leap years: divisible by 4, but centuries only when divisible by 400.
    for (int year = 1900; year <= 2024; year += 31) {
        bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
        if (leap)
            cout << year << " is a leap year" << endl;
        else
            cout << year << " is not a leap year" << endl;
    }

    // The else belongs to the nearest if.
    int a = 5;
    int b = -2;
    if (a > 0)
        if (b > 0)
            cout << "both positive" << endl;
        else
            cout << "only a is positive" << endl;

    // An int as a condition, and ! on an int.
    int remaining = 3;
    if (remaining)
        cout << "still " << remaining << " left" << endl;
    if (!remaining)
        cout << "nothing left" << endl;

    bool raining = false;
    bool haveUmbrella = true;
    if (!raining || haveUmbrella) {
        cout << "go outside" << endl;
    }
    if (a == 5 && !(b >= 0)) {
        cout << "a is five and b is negative" << endl;
    }
    return 0;
}
