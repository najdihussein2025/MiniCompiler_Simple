// 04_types.cs
// Every C# type, the conversions C# requires and the ones it makes by itself.
using System;

class Program
{
    static void Main()
    {
        int apples = 17;
        int people = 5;
        Console.WriteLine("each " + apples / people + ", left " + apples % people);
        Console.WriteLine("-17 / 5 = " + -17 / 5 + ", -17 % 5 = " + -17 % 5);

        double average = (double) apples / people;
        int truncated = (int) 9.99;
        Console.WriteLine("average " + average + ", truncated " + truncated);

        float price = 2.5f;
        float total = price * 3;
        double tenth = 0.1;
        Console.WriteLine("total " + total + ", tenth * 3 = " + tenth * 3);

        char letter = 'a';
        char next = (char) (letter + 1);
        int code = letter;
        Console.WriteLine(letter + " " + next + " " + code + " " + (letter + 1));
        letter++;
        Console.WriteLine("now " + letter);

        int parsed = int.Parse("42") * 2;
        double ratio = double.Parse("1.5") * 3;
        int converted = Convert.ToInt32(" 7 ");
        string text = parsed.ToString() + "!";
        Console.WriteLine(parsed + " " + ratio + " " + converted + " " + text);
        bool even = parsed % 2 == 0;
        Console.WriteLine("even: " + even);
    }
}
