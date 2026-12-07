local s = "name=demo version=1.0 private=true"
for tok in s:gmatch("%S+") do
  if not tok:find("=") then os.exit(1) end
end
print("LUA_NQONL_OK")
