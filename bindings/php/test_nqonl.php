<?php
$parts = preg_split('/ +/', trim("name=demo version=1.0 private=true"));
foreach ($parts as $p) { if (strpos($p, '=') === false) exit(1); }
echo "PHP_NQONL_OK\n";
