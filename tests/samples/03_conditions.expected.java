public class Main {
    public static void main(String[] args) {
        int temperature = 23;
        if (temperature < 0) {
            System.out.println("freezing");
        } else if (temperature < 15) {
            System.out.println("cold");
        } else if (temperature < 25) {
            System.out.println("pleasant");
        } else {
            System.out.println("hot");
        }
        for (int year = 1900; year <= 2024; year += 31) {
            boolean leap = year % 4 == 0 && year % 100 != 0 || year % 400 == 0;
            if (leap) {
                System.out.println(year + " is a leap year");
            } else {
                System.out.println(year + " is not a leap year");
            }
        }
        int a = 5;
        int b = -2;
        if (a > 0) {
            if (b > 0) {
                System.out.println("both positive");
            } else {
                System.out.println("only a is positive");
            }
        }
        int remaining = 3;
        if (remaining != 0) {
            System.out.println("still " + remaining + " left");
        }
        if (remaining == 0) {
            System.out.println("nothing left");
        }
        boolean raining = false;
        boolean haveUmbrella = true;
        if (!raining || haveUmbrella) {
            System.out.println("go outside");
        }
        if (a == 5 && !(b >= 0)) {
            System.out.println("a is five and b is negative");
        }
    }
}
