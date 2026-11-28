// Java refuses to read a variable before it has a value (definite assignment).
public class Main {
    public static void main(String[] args) {
        int sum;
        sum += 5;
        System.out.println(sum);
    }
}
