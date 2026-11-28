// 03_conditions.java
// if / else if chains, boolean variables and the logical operators.
public class Main {
    public static void main(String[] args) {
        int temperature = 23;
        boolean raining = false;
        boolean weekend = true;

        if (temperature > 30) {
            System.out.println("hot");
        } else if (temperature > 20) {
            System.out.println("warm");
        } else if (temperature > 10) {
            System.out.println("mild");
        } else {
            System.out.println("cold");
        }

        boolean beach = weekend && !raining && temperature >= 22;
        System.out.println("beach day: " + beach);
        System.out.println("stay in: " + (raining || temperature < 5));

        int score = 87;
        char grade;
        if (score >= 90) {
            grade = 'A';
        } else if (score >= 80) {
            grade = 'B';
        } else {
            grade = 'C';
        }
        System.out.println("grade " + grade);

        String answer = "yes";
        if (answer.equals("yes")) {
            System.out.println("the strings have the same text");
        }
        if (!(score < 50) && grade != 'C') {
            System.out.println("passed with " + score);
        }
    }
}
