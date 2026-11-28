public class Main {
    public static void main(String[] args) {
        int sum = 0;
        for (int i = 1; i <= 10; i++) {
            sum += i;
        }
        System.out.println("sum(1..10) = " + sum);
        int n = 7;
        int factorial = 1;
        int k = n;
        while (k > 1) {
            factorial *= k;
            k--;
        }
        System.out.println(n + "! = " + factorial);
        System.out.print("countdown:");
        for (int t = 10; t >= 0; t -= 3) {
            System.out.print(" " + t);
        }
        System.out.println();
        for (int row = 1; row <= 4; row++) {
            for (int col = 1; col <= 4; col++) {
                System.out.print((row * col) + "\t");
            }
            System.out.println();
        }
        int power = 1;
        int steps = 0;
        while (power < 100) {
            power *= 2;
            steps++;
        }
        System.out.println("first power of two >= 100 is " + power + " after " + steps + " steps");
        int value = 1000;
        while (value != 0) {
            System.out.print(value + " ");
            value /= 7;
        }
        System.out.println();
    }
}
