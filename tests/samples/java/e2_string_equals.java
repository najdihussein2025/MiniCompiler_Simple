// Java's == on two Strings compares references: Java asks for equals().
public class Main {
    public static void main(String[] args) {
        String answer = "yes";
        if (answer == "yes") {
            System.out.println("same");
        }
    }
}
