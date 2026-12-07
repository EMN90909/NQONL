fun validateNqonl(line: String): Boolean {
    val parts = line.trim().split(Regex(" +"))
    return parts.isNotEmpty() && parts.all { val eq = it.indexOf('='); eq > 0 && eq < it.length - 1 }
}
fun main() {
    check(validateNqonl("name=demo version=1.0 private=true"))
    println("KOTLIN_NQONL_OK")
}
