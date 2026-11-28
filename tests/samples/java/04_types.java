// 04_types.java
// Every Java type, the arithmetic between them and the explicit casts Java requires.
public class Main {
    public static void main(String[] args) {
        int apples = 17;
        int people = 5;
        System.out.println("each " + apples / people + ", left " + apples % people);
        System.out.println("-17 / 5 = " + -17 / 5 + ", -17 % 5 = " + -17 % 5);

        double average = (double) apples / people;
        System.out.println("average " + average);
        int truncated = (int) 9.99;
        int rounded = (int) (average + 0.5);
        System.out.println("truncated " + truncated + ", rounded " + rounded);

        float price = 2.5f;
        float total = price * 3;
        double tenth = 0.1;
        System.out.println("total " + total + ", tenth * 3 = " + tenth * 3);

        char letter = 'a';
        char next = (char) (letter + 1);
        int code = letter;
        System.out.println(letter + " " + next + " " + code + " " + (letter + 1));
        letter += 2;
        System.out.println("now " + letter);

        String digits = "42";
        int parsed = Integer.parseInt(digits) * 2;
        double ratio = Double.parseDouble("1.5") * 3;
        String text = String.valueOf(parsed) + "!";
        System.out.println(parsed + " " + ratio + " " + text);

        boolean even = parsed % 2 == 0;
        System.out.println("even: " + even);
    }
}
