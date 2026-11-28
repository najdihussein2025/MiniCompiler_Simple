import java.util.Locale;
import java.util.Scanner;
import java.math.BigDecimal;
import java.math.MathContext;
import java.math.RoundingMode;

public class Main {
    public static void main(String[] args) {
        Scanner input = new Scanner(System.in).useLocale(Locale.US);
        char first = '\0';
        String rest = "";
        double price = 0;
        first = input.findWithinHorizon("\\S", 0).charAt(0);
        rest = input.next();
        price = input.nextDouble();
        System.out.println(first + " " + rest + " " + formatNumber(price * 2));
        System.out.println("question?\tletter A");
        double zero = 0;
        System.out.println(formatNumber(-zero) + " " + formatNumber(0 * -1.5));
        boolean yes = true;
        boolean no = false;
        System.out.println("" + (((no ? 1 : 0) < (yes ? 1 : 0)) ? 1 : 0) + (((yes ? 1 : 0) >= (no ? 1 : 0)) ? 1 : 0) + ((yes == no) ? 1 : 0));
        float f = (float) (-(-5.25));
        int n = 17;
        n %= 5;
        int eight = 010;
        System.out.println(formatNumber(f) + " " + n + " " + eight + " " + ((n < eight) ? 1 : 0));
        String greeting = "Hello";
        greeting = greeting + ", " + "world";
        System.out.println(greeting);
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
