public class Nqonl {
    public static boolean validateLine(String line) {
        String[] parts = line.trim().split(" +");
        for (String p : parts) {
            int eq = p.indexOf('=');
            if (eq <= 0 || eq == p.length() - 1) return false;
        }
        return parts.length > 0;
    }
    public static void main(String[] args) {
        if (!validateLine("name=demo version=1.0 private=true")) System.exit(1);
        System.out.println("JAVA_NQONL_OK");
    }
}
