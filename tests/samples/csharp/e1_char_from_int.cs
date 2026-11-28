// C# never turns an int into a char without a cast, not even a constant.
using System;

class Program
{
    static void Main()
    {
        char letter = 65;
        Console.WriteLine(letter);
    }
}
