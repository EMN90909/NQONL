$parts = "name=demo version=1.0 private=true" -split " "
if (($parts | Where-Object { $_ -notmatch "=" }).Count -ne 0) { exit 1 }
Write-Output "POWERSHELL_NQONL_OK"
