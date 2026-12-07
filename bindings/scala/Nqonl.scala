package nqonl
object Nqonl {
  def main(args: Array[String]): Unit = {
    val parts = "name=demo version=1.0 private=true".split(" ")
    require(parts.forall(_.contains("=")))
    println("SCALA_NQONL_OK")
  }
}
