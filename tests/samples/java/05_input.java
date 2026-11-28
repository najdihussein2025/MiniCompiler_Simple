// 05_input.java
// Reading with a Scanner: words, numbers and a whole line.
import java.util.Scanner;

public class Main {
    public static void main(String[] args) {
        Scanner in = new Scanner(System.in);
        System.out.print("name and age: ");
        String name = in.next();
        int age = in.nextInt();
        double height = in.nextDouble();
        String rest = in.nextLine();
        String motto = in.nextLine();
        System.out.println();
        System.out.println(name + " will be " + (age + 1) + " next year");
        System.out.println("height " + height + " m, rest of line [" + rest + "]");
        System.out.println("motto: " + motto);

        int sum = 0;
        int count = 0;
        int number = in.nextInt();
        while (number != 0) {
            sum += number;
            count++;
            number = in.nextInt();
        }
        System.out.println("read " + count + " numbers, sum = " + sum);
    }
}
