// 01_hello.cs
// The smallest C# program: a class with a static Main, a few variables and some output.
using System;

class Program
{
    static void Main()
    {
        string name = "C#";
        int year = 2026;
        Console.WriteLine("Hello from " + name + "!");
        Console.WriteLine("Year: " + year + ", next year: " + (year + 1));
        Console.WriteLine(1 + 2 + " is three, but " + "1 + 2 is " + 1 + 2);
    }
}
