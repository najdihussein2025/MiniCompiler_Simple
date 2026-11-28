import java.math.BigDecimal;
import java.math.MathContext;
import java.math.RoundingMode;

public class Main {
    public static void main(String[] args) {
        double big = 123456789.0;
        double huge = 100000000000000000000.0;
        double tiny = 0.000012345;
        double third = 1.0 / 3.0;
        System.out.println(formatNumber(big) + " " + formatNumber(huge) + " " + formatNumber(tiny) + " " + formatNumber(third));
        float step = 0.1f;
        float sum = 0.0f;
        for (int i = 0; i < 10; i++) {
            sum += step;
        }
        System.out.println("ten steps of 0.1: " + formatNumber(sum) + ", exact? " + ((sum == 1.0) ? 1 : 0));
        double negativeZero = -0.0;
        System.out.println("negative zero: " + formatNumber(negativeZero));
        int a = -7;
        int b = 2;
        System.out.println((a / b) + " " + (a % b) + " " + (-a / b) + " " + (a / -b));
        boolean small = a < b;
        int asNumber = small ? 1 : 0;
        System.out.println("true as a number: " + asNumber + ", small && b = " + ((small && b != 0) ? 1 : 0));
        int countdown = 3;
        while (countdown != 0) {
            System.out.print(countdown + " ");
            countdown--;
        }
        System.out.println("go");
        {
            int a_2 = 100;
            System.out.println("inner a = " + a_2);
        }
        System.out.println("outer a = " + a);
        if (big > 1000000.0) {
            System.exit(3);
        }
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
