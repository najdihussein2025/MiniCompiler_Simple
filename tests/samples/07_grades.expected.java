import java.util.Locale;
import java.util.Scanner;
import java.math.BigDecimal;
import java.math.MathContext;
import java.math.RoundingMode;

public class Main {
    public static void main(String[] args) {
        Scanner input = new Scanner(System.in).useLocale(Locale.US);
        int count = 0;
        count = input.nextInt();
        if (count <= 0) {
            System.out.println("nothing to grade");
            System.exit(1);
        }
        double total = 0;
        double best = 0;
        for (int i = 0; i < count; i++) {
            double score = 0;
            score = input.nextDouble();
            total += score;
            if (score > best) {
                best = score;
            }
        }
        double average = total / count;
        char grade = 'F';
        if (average >= 90) {
            grade = 'A';
        } else if (average >= 80) {
            grade = 'B';
        } else if (average >= 70) {
            grade = 'C';
        } else if (average >= 60) {
            grade = 'D';
        }
        System.out.println("scores: " + count);
        System.out.println("average: " + formatNumber(average));
        System.out.println("best: " + formatNumber(best));
        System.out.println("grade: " + grade);
        boolean passed = grade != 'F';
        System.out.println("passed: " + (passed ? 1 : 0));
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
