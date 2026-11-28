import java.math.BigDecimal;
import java.math.MathContext;
import java.math.RoundingMode;

public class Main {
    public static void main(String[] args) {
        double speedOfLight = 299792.458;
        double secondsPerYear = 365.25 * 24 * 60 * 60;
        double lightYear = speedOfLight * secondsPerYear;
        System.out.println("speed of light: " + formatNumber(speedOfLight) + " km/s");
        System.out.println("seconds per year: " + formatNumber(secondsPerYear));
        System.out.println("one light year: " + formatNumber(lightYear) + " km");
        double savings = 1500;
        for (int year = 1; year <= 50; year++) {
            savings *= 1.07;
            if (year % 10 == 0) {
                System.out.println("after " + year + " years: " + formatNumber(savings));
            }
        }
        float length = 1;
        int halvings = 0;
        while (length >= 0.000001) {
            length /= 2;
            halvings++;
        }
        System.out.println(halvings + " halvings give " + formatNumber(length) + " m");
        double ratio = 22.0 / 7;
        double error = ratio - 3.14159265358979;
        System.out.println("22/7 = " + formatNumber(ratio) + ", error = " + formatNumber(error));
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
