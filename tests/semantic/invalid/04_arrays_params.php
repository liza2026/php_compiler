<?php
$a = [1, 2,];
[, $x] = $a;
foreach ($a as [, $y]) {}
function ok($a, $b = 1, ...$c) {}
$a = [1, , 2];
function f(...$a, $b) {}
function g($a = 1, $b) {}
function h($a, $a) {}
function k($this) {}