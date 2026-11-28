// 07_grades.cpp
// A grade calculator: reads a number of scores, prints the average, the best score and a
// letter grade. Exits early with code 1 when the count is not positive.
#include <iostream>
using namespace std;

int main() {
    int count;
    cin >> count;
    if (count <= 0) {
        cout << "nothing to grade" << endl;
        return 1;
    }

    double total = 0;
    double best = 0;
    for (int i = 0; i < count; i++) {
        double score;
        cin >> score;
        total += score;
        if (score > best)
            best = score;
    }

    double average = total / count;
    char grade = 'F';
    if (average >= 90)
        grade = 'A';
    else if (average >= 80)
        grade = 'B';
    else if (average >= 70)
        grade = 'C';
    else if (average >= 60)
        grade = 'D';

    cout << "scores: " << count << endl;
    cout << "average: " << average << endl;
    cout << "best: " << best << endl;
    cout << "grade: " << grade << endl;

    bool passed = grade != 'F';
    cout << "passed: " << passed << endl;
    return 0;
}
