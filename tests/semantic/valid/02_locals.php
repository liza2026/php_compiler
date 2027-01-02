<?php
$a = 1;
function sum($x, $y) { $r = $x + $y; return $r; }
class A {
    public static $count = 0;
    public $v;
    public function set($v) { $this->v = $v; A::$count = 1; }
    public static function make($n) { return $n; }
}
try { $a = sum($a, 2); } catch (Exception $e) { echo $e; }
foreach ($a as $k => $item) {}