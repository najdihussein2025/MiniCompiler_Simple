// 07_numbers.cs
// How C# prints numbers (10, 1E+17, 1E-05, True) and the exit code of int Main.
using System;

class Program
{
    static int Main()
    {
        double whole = 10;
        double big = 123456789012345678.0;
        double small = 0.00001;
        double third = 1.0 / 3;
        Console.WriteLine(whole + " " + big + " " + small + " " + third);
        float f = 0.1f;
        float sum = 0;
        for (int i = 0; i < 10; i++)
        {
            sum += f;
        }
        Console.WriteLine("float sum " + sum + ", as double " + (double) sum);
        Console.WriteLine(-0.0 + " " + 7.0 / 2 + " " + 7 / 2 + " " + -7 / 2.0);
        bool done = sum > 1;
        Console.WriteLine(done);
        {
            int inner = 5;
            Console.WriteLine("inner " + inner);
        }
        if (done)
        {
            return 3;
        }
        return 0;
    }
}
