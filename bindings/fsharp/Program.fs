let ok = "name=demo version=1.0 private=true".Split(' ') |> Array.forall (fun p -> p.Contains("="))
if not ok then exit 1
printfn "FSHARP_NQONL_OK"
