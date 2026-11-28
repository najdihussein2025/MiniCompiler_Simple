import java.math.BigDecimal;
import java.math.MathContext;
import java.math.RoundingMode;

public class Main {
    public static void main(String[] args) {
        int apples = 17;
        int people = 5;
        System.out.println("each gets " + (apples / people) + ", left over " + (apples % people));
        System.out.println("-17 / 5 = " + (-17 / 5) + ", -17 % 5 = " + (-17 % 5));
        double third = 1.0 / 3;
        float price = 2.5f;
        double total = price * 4;
        System.out.println("third = " + formatNumber(third) + ", total = " + formatNumber(total));
        System.out.println("pi is about " + formatNumber(3.14159265));
        int truncated = (int) (9.99);
        int rounded = (int) (total + 0.5);
        System.out.println("truncated = " + truncated + ", rounded = " + rounded);
        char letter = 'a';
        char next = (char) (letter + 1);
        int code = letter;
        System.out.println("letter " + letter + " has code " + code + ", next is " + next);
        letter += 2;
        System.out.println("two letters later: " + letter);
        boolean ready = true;
        boolean empty = 0 != 0;
        int readyAsInt = ready ? 1 : 0;
        System.out.println("ready = " + (ready ? 1 : 0) + ", empty = " + (empty ? 1 : 0) + ", as int " + readyAsInt);
        boolean positive = apples > 0;
        System.out.println("apples > 0 is " + (positive ? 1 : 0));
        System.out.println("" + apples + people);
        String first = "Hussein";
        String last = "Najdi";
        String full = first + " " + last;
        System.out.println(full);
        if (first.equals("Hussein") && !last.equals(first)) {
            System.out.println("names compared by value");
        }
        full += "!";
        System.out.println(full);
    }

    // C++ prints float and double like printf("%g"): 6 significant digits, no trailing
    // zeros, and scientific notation when the exponent is below -4 or at least 6.
    private static String formatNumber(double value) {
        if (Double.isNaN(value)) {
            return "nan";
        }
        if (Double.isInfinite(value)) {
            return value > 0 ? "inf" : "-inf";
        }
        if (value == 0) {
            return 1 / value < 0 ? "-0" : "0";   // 1 / -0.0 is -Infinity
        }
        BigDecimal rounded = new BigDecimal(value).round(new MathContext(6, RoundingMode.HALF_EVEN));
        rounded = rounded.stripTrailingZeros();
        int exponent = rounded.precision() - rounded.scale() - 1;
        if (exponent >= -4 && exponent < 6) {
            return rounded.toPlainString();
        }
        String digits = rounded.unscaledValue().abs().toString();
        String mantissa = digits.length() == 1 ? digits : digits.charAt(0) + "." + digits.substring(1);
        String sign = value < 0 ? "-" : "";
        int size = Math.abs(exponent);
        return sign + mantissa + (exponent < 0 ? "e-" : "e+") + (size < 10 ? "0" : "") + size;
    }
}
