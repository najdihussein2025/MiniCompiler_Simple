// 05_input.cs
// C# reads whole lines with Console.ReadLine() and converts them with int.Parse.
using System;

class Program
{
    static void Main()
    {
        Console.Write("name: ");
        string name = Console.ReadLine();
        Console.Write("age: ");
        int age = int.Parse(Console.ReadLine());
        Console.Write("height: ");
        double height = double.Parse(Console.ReadLine());
        Console.WriteLine();
        Console.WriteLine(name + " will be " + (age + 1) + " next year, height " + height);

        int sum = 0;
        int count = 0;
        string line = Console.ReadLine();
        while (line != "end")
        {
            sum += int.Parse(line);
            count++;
            line = Console.ReadLine();
        }
        Console.WriteLine("read " + count + " numbers, sum = " + sum);
    }
}
