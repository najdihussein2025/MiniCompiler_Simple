import java.util.Locale;
import java.util.Scanner;
import java.math.BigDecimal;
import java.math.MathContext;
import java.math.RoundingMode;

public class Main {
    public static void main(String[] args) {
        Scanner input = new Scanner(System.in).useLocale(Locale.US);
        String name = "";
        int age = 0;
        double height = 0;
        float gpa = 0;
        char section = '\0';
        boolean scholarship = false;
        System.out.print("Enter name, age, height, gpa, section and scholarship (0/1): ");
        name = input.next();
        age = input.nextInt();
        height = input.nextDouble();
        gpa = input.nextFloat();
        section = input.findWithinHorizon("\\S", 0).charAt(0);
        scholarship = input.nextInt() != 0;
        System.out.println();
        System.out.println("Name: " + name);
        System.out.println("Age next year: " + (age + 1));
        System.out.println("Height: " + formatNumber(height) + " m");
        System.out.println("GPA: " + formatNumber(gpa));
        System.out.println("Section: " + section);
        if (scholarship) {
            System.out.println("Has a scholarship");
        } else {
            System.out.println("No scholarship");
        }
        int sum = 0;
        int count = 0;
        int number = 0;
        number = input.nextInt();
        while (number != 0) {
            sum += number;
            count++;
            number = input.nextInt();
        }
        System.out.println("read " + count + " numbers, sum = " + sum);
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
