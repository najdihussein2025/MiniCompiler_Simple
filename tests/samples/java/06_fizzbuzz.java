// 06_fizzbuzz.java
public class Main {
    public static void main(String[] args) {
        String line = "";
        for (int i = 1; i <= 15; i++) {
            if (i % 15 == 0) {
                line += "FizzBuzz";
            } else if (i % 3 == 0) {
                line += "Fizz";
            } else if (i % 5 == 0) {
                line += "Buzz";
            } else {
                line += i;
            }
            if (i < 15) {
                line += ",";
            }
        }
        System.out.println(line);
    }
}
