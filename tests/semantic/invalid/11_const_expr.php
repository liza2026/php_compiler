<?php
class Foo {}
function f($a = 1 + 2, $b = [1, 'k' => 2], $c = new Foo(3)) {}
function g($d = $a) {}
function h($e = strlen("abc")) {}
class A {
  const X = 10;
  const Y = self::X * 2 ?: A::X;
  public $ok = [self::X, PHP_INT_MAX, -1, null ?? true];
  public $bad = 1 + foo();
  public $obj = new Foo;
  const Z = [1, $x];
  public $s = A::$ok;
  public function m($p = static::X) {}
}