<?php
class A {
  public $x; const x = 1; public function x() {}
  private $X;
  public static $x;
  const x = 2;
  public function X() {}
}
class B {
  private $name;
  public function __construct(public $age, private $name) {}
}