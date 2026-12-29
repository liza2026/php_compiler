<?php
class B extends A {}
class A {}
class C extends Nope {}
class D extends E {}
class E extends D {}
class F extends F {}
class G extends D {}
class H extends exception {}
class Exception {}