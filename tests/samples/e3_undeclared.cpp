// e3_undeclared.cpp
// 'average' is used but was never declared (the student forgot the declaration).
#include <iostream>
using namespace std;

int main() {
    int sum = 0;
    for (int i = 1; i <= 4; i++) {
        sum += i;
    }
    average = sum / 4;
    cout << "average = " << average << endl;
    return 0;
}
