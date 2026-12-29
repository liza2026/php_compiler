<?php
class A {
  public function __construct() {}
  public function hello() {}
  protected $x;
  private function secret() {}
  public static $count;
  public const KEY = 1;
}
class B extends A {
  private function __construct() {}
  public $x;
  static function secret() {}
}
class C extends B {
  protected function HELLO() {}
  public $count;
  private const KEY = 2;
}
class D extends C {
  public static function hello() {}
  protected $x;
}