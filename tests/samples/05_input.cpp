// 05_input.cpp
// Reading every type with cin: a small student record.
#include <iostream>
using namespace std;

int main() {
    string name;
    int age;
    double height;
    float gpa;
    char section;
    bool scholarship;

    cout << "Enter name, age, height, gpa, section and scholarship (0/1): ";
    cin >> name >> age;
    cin >> height >> gpa;
    cin >> section >> scholarship;
    cout << endl;

    cout << "Name: " << name << endl;
    cout << "Age next year: " << age + 1 << endl;
    cout << "Height: " << height << " m" << endl;
    cout << "GPA: " << gpa << endl;
    cout << "Section: " << section << endl;
    if (scholarship) {
        cout << "Has a scholarship" << endl;
    } else {
        cout << "No scholarship" << endl;
    }

    int sum = 0;
    int count = 0;
    int number;
    cin >> number;
    while (number != 0) {
        sum += number;
        count++;
        cin >> number;
    }
    cout << "read " << count << " numbers, sum = " << sum << endl;
    return 0;
}
