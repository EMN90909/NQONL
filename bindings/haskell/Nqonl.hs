module Main where
main :: IO ()
main = if all ('=' `elem`) (words "name=demo version=1.0 private=true") then putStrLn "HASKELL_NQONL_OK" else fail "err"
