// 04_types.cpp
// The details where C++ and Java differ: integer division, % with negatives, char
// arithmetic, printing float/double/bool, implicit conversions and string comparison.
#include <iostream>
using namespace std;

int main() {
    // Integer division truncates toward zero, in C++ and in Java.
    int apples = 17;
    int people = 5;
    cout << "each gets " << apples / people << ", left over " << apples % people << endl;
    cout << "-17 / 5 = " << -17 / 5 << ", -17 % 5 = " << -17 % 5 << endl;

    // Floating point numbers print with 6 significant digits and no trailing zeros.
    double third = 1.0 / 3;
    float price = 2.5;
    double total = price * 4;
    cout << "third = " << third << ", total = " << total << endl;
    cout << "pi is about " << 3.14159265 << endl;

    // A double stored into an int is truncated (narrowing).
    int truncated = 9.99;
    int rounded = total + 0.5;
    cout << "truncated = " << truncated << ", rounded = " << rounded << endl;

    // char is a small integer: arithmetic gives the next letters.
    char letter = 'a';
    char next = letter + 1;
    int code = letter;
    cout << "letter " << letter << " has code " << code << ", next is " << next << endl;
    letter += 2;
    cout << "two letters later: " << letter << endl;

    // bool prints as 1 or 0, and converts to and from int.
    bool ready = true;
    bool empty = 0;
    int readyAsInt = ready;
    cout << "ready = " << ready << ", empty = " << empty << ", as int " << readyAsInt << endl;
    bool positive = apples > 0;
    cout << "apples > 0 is " << positive << endl;

    // Two numbers printed side by side are written one after the other, not added.
    cout << apples << people << endl;

    // Strings: concatenation and comparison by content.
    string first = "Hussein";
    string last = "Najdi";
    string full = first + " " + last;
    cout << full << endl;
    if (first == "Hussein" && last != first)
        cout << "names compared by value" << endl;
    full += "!";
    cout << full << endl;
    return 0;
}
