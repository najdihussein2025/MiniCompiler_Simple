// 06_fizzbuzz.cs
using System;

class Program
{
    static void Main()
    {
        for (int i = 1; i <= 15; i++)
        {
            if (i % 15 == 0)
                Console.Write("FizzBuzz");
            else if (i % 3 == 0)
                Console.Write("Fizz");
            else if (i % 5 == 0)
                Console.Write("Buzz");
            else
                Console.Write(i);
            if (i < 15)
                Console.Write(",");
        }
        Console.WriteLine();
    }
}
