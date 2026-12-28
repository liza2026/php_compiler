<?php
class Ok { public static $a; static public $b; var $c; const X = 1;
  public function __construct(private $p = 0) {} static function s() {} }
class A { public private $x; }
class B { public public $x; }
class C { static static function f() {} }
public class D {}
class E { static const X = 1; }
class F { public function f(); }
class G { public function f(private $x) {} }
function g(public $x) {}
class H { public function __construct(static $x) {} }
class I { public function __construct(private ...$x) {} }
class J {
  public
  private
  $x;
}