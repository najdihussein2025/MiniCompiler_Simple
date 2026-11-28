// C# gives one name one meaning in a method: an inner x and a later outer x clash (CS0136).
using System;

class Program
{
    static void Main()
    {
        {
            int x = 1;
            Console.WriteLine(x);
        }
        int x = 2;
        Console.WriteLine(x);
    }
}
