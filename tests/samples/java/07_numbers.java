// 07_numbers.java
// How Java prints numbers (10.0, 1.0E7, 1.0E-5), shadow-free scopes and an exit code.
public class Main {
    public static void main(String[] args) {
        double whole = 10;
        double big = 12345678.9;
        double small = 0.00001;
        double third = 1.0 / 3;
        System.out.println(whole + " " + big + " " + small + " " + third);
        float f = 0.1f;
        float sum = 0;
        for (int i = 0; i < 10; i++) {
            sum += f;
        }
        System.out.println("float sum " + sum + ", as double " + (double) sum);
        System.out.println(-0.0 + " " + 7.0 / 2 + " " + 7 / 2 + " " + -7 / 2.0);
        boolean done = sum > 1;
        System.out.println("done? " + done);
        {
            int inner = 5;
            System.out.println("inner " + inner);
        }
        int inner = 6;
        System.out.println("outer " + inner);
        if (done) {
            System.exit(3);
        }
        System.out.println("not reached");
    }
}
