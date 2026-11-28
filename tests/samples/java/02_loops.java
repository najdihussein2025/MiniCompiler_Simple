// 02_loops.java
// while and for loops, nested loops and accumulators.
public class Main {
    public static void main(String[] args) {
        int sum = 0;
        for (int i = 1; i <= 10; i++) {
            sum += i;
        }
        System.out.println("1 + ... + 10 = " + sum);

        int n = 27;
        int steps = 0;
        while (n != 1) {
            if (n % 2 == 0) {
                n = n / 2;
            } else {
                n = 3 * n + 1;
            }
            steps++;
        }
        System.out.println("Collatz steps from 27: " + steps);

        for (int row = 1; row <= 3; row++) {
            String line = "";
            for (int col = 1; col <= 4; col++) {
                line += row * col;
                if (col < 4) {
                    line += "\t";
                }
            }
            System.out.println(line);
        }

        int countdown = 5;
        while (countdown > 0) {
            System.out.print(countdown + " ");
            countdown -= 2;
        }
        System.out.println("lift-off");
    }
}
