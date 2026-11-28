// 06_fizzbuzz.cpp
// The classic interview exercise, plus a check for prime numbers.
#include <iostream>
using namespace std;

int main() {
    for (int i = 1; i <= 15; i++) {
        if (i % 15 == 0)
            cout << "FizzBuzz";
        else if (i % 3 == 0)
            cout << "Fizz";
        else if (i % 5 == 0)
            cout << "Buzz";
        else
            cout << i;
        cout << " ";
    }
    cout << endl;

    // Primes below 50 by trial division.
    int found = 0;
    for (int candidate = 2; candidate < 50; candidate++) {
        bool prime = true;
        int divisor = 2;
        while (divisor * divisor <= candidate && prime) {
            if (candidate % divisor == 0)
                prime = false;
            divisor++;
        }
        if (prime) {
            cout << candidate << " ";
            found++;
        }
    }
    cout << endl << found << " primes found" << endl;
    return 0;
}
