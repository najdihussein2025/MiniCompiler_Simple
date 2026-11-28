public class Main {
    public static void main(String[] args) {
        for (int i = 1; i <= 15; i++) {
            if (i % 15 == 0) {
                System.out.print("FizzBuzz");
            } else if (i % 3 == 0) {
                System.out.print("Fizz");
            } else if (i % 5 == 0) {
                System.out.print("Buzz");
            } else {
                System.out.print("" + i);
            }
            System.out.print(" ");
        }
        System.out.println();
        int found = 0;
        for (int candidate = 2; candidate < 50; candidate++) {
            boolean prime = true;
            int divisor = 2;
            while (divisor * divisor <= candidate && prime) {
                if (candidate % divisor == 0) {
                    prime = false;
                }
                divisor++;
            }
            if (prime) {
                System.out.print(candidate + " ");
                found++;
            }
        }
        System.out.println("\n" + found + " primes found");
    }
}
