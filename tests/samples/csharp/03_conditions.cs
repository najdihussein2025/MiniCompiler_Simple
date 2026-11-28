// 03_conditions.cs
// if / else if chains, bool variables, logical operators and string comparison.
using System;

class Program
{
    static void Main()
    {
        int temperature = 23;
        bool raining = false;
        bool weekend = true;

        if (temperature > 30)
            Console.WriteLine("hot");
        else if (temperature > 20)
            Console.WriteLine("warm");
        else
            Console.WriteLine("not warm");

        bool beach = weekend && !raining && temperature >= 22;
        Console.WriteLine("beach day: " + beach);
        Console.WriteLine(raining || temperature < 5);

        string answer = "yes";
        if (answer == "yes" && answer.Equals("yes"))
        {
            Console.WriteLine("C# compares strings by their text");
        }
    }
}
