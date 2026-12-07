let () =
  let parts = String.split_on_char ' ' "name=demo version=1.0 private=true" in
  if List.for_all (fun p -> String.contains p '=') parts then print_endline "OCAML_NQONL_OK" else exit 1
