parts <- strsplit("name=demo version=1.0 private=true", " ")[[1]]
stopifnot(all(grepl("=", parts)))
cat("R_NQONL_OK\n")
