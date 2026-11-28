// 08_science.cpp
// Very large and very small numbers: C++ switches to scientific notation (1.23457e+06)
// once a value has 7 or more digits before the point or starts with 0.0000.
#include <iostream>
using namespace std;

int main() {
    // Distance light travels in one year, in kilometres.
    double speedOfLight = 299792.458;          // km per second
    double secondsPerYear = 365.25 * 24 * 60 * 60;
    double lightYear = speedOfLight * secondsPerYear;
    cout << "speed of light: " << speedOfLight << " km/s" << endl;
    cout << "seconds per year: " << secondsPerYear << endl;
    cout << "one light year: " << lightYear << " km" << endl;

    // Savings that grow by 7% per year, printed every 10 years.
    double savings = 1500;
    for (int year = 1; year <= 50; year++) {
        savings *= 1.07;
        if (year % 10 == 0)
            cout << "after " << year << " years: " << savings << endl;
    }

    // Halving a length until it is smaller than a micrometre (in metres).
    float length = 1;
    int halvings = 0;
    while (length >= 0.000001) {
        length /= 2;
        halvings++;
    }
    cout << halvings << " halvings give " << length << " m" << endl;

    double ratio = 22.0 / 7;
    double error = ratio - 3.14159265358979;
    cout << "22/7 = " << ratio << ", error = " << error << endl;
    return 0;
}
