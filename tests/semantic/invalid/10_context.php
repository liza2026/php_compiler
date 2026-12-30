<?php
function f() { echo $this->x; }
echo self::X;
class A {
  public $x;
  public function g() { echo $this->x, self::g(), static::g(); }
  public static function h() { echo $this->x; }
  public function p() { parent::g(); }
}
class B extends A {
  public function g() { parent::g(); }
}
$o = new static;