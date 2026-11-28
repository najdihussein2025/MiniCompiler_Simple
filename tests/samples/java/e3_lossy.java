// Java does not narrow a double into an int without a cast.
public class Main {
    public static void main(String[] args) {
        double price = 9.99;
        int euros = price;
        System.out.println(euros);
    }
}
