parts = String.split("name=demo version=1.0 private=true")
unless Enum.all?(parts, &String.contains?(&1, "=")), do: System.halt(1)
IO.puts("ELIXIR_NQONL_OK")
