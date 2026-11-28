// 02_loops.cs
// while and for loops, nested loops and accumulators.
using System;

class Program
{
    static void Main(string[] args)
    {
        int sum = 0;
        for (int i = 1; i <= 10; i++)
        {
            sum += i;
        }
        Console.WriteLine("1 + ... + 10 = " + sum);

        int n = 27;
        int steps = 0;
        while (n != 1)
        {
            if (n % 2 == 0)
            {
                n = n / 2;
            }
            else
            {
                n = 3 * n + 1;
            }
            steps++;
        }
        Console.WriteLine("Collatz steps from 27: " + steps);

        for (int row = 1; row <= 3; row++)
        {
            string line = "";
            for (int col = 1; col <= 4; col++)
            {
                line += row * col;
                if (col < 4)
                {
                    line += " ";
                }
            }
            Console.WriteLine(line);
        }
    }
}
