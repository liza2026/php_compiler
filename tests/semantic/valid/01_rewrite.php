<?php // OK: преобразование присваиваний
$a[0] = 1;
$a[] = 2;
$m[1][2] = 3;
$o->name = "x";
A::$count = 4;
$b = $a[0];
$x->list[0] = $y[] = 5;
class A { public static $count = 0; }