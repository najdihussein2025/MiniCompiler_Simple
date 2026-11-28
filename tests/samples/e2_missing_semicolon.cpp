// e2_missing_semicolon.cpp
// The most common syntax error: a statement without its ';'.
#include <iostream>
using namespace std;

int main() {
    int width = 4;
    int height = 5
    int area = width * height;
    cout << "area = " << area << endl;
    return 0;
}
