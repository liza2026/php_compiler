<?php
while (true) { break; }
for (;;) { continue; }
foreach ($a as $v) { if ($v) break; }
do { switch ($a) { case 1: break 2; } } while (true);
break;
if (true) { continue; }
while (true) { break 2; }
while (true) { break 0; }
while (true) { break $n; }
function f() { break; }