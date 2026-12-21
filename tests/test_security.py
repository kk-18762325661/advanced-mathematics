#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Python 原型的安全 / 资源上限回归测试。

用法：
    python tests/test_security.py

重点覆盖：
  * parse_expr 属性链逃逸（读文件 / 起进程）必须被拒绝
  * 9^9^9 幂塔必须快速拒绝而不是耗尽内存
  * 合法数学输入仍可正常求值
"""
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PY = sys.executable
SCRIPT = os.path.join(ROOT, "advanced mathematics.py")

# (输入, 期望输出片段, 是否期望报错)
CASES = [
    # 安全：属性链逃逸必须被拒绝
    ("gcd.__globals__['__builtins__']['__import__']('os').getcwd()", "Error", True),
    ("gcd.__globals__['__builtins__']['__import__']('os').system('echo pwned')", "Error", True),
    ("f.__class__", "Error", True),
    ("().__class__.__bases__", "blocked", True),
    ("lambda x: x", "lambda", True),  # 语法错误也算拒绝
    # 资源上限：幂塔必须快速拒绝
    ("9^9^9", "power tower", True),
    ("2^(3^4)", "power tower", True),
    ("2^100000", "exponent too large", True),
    # 合法输入
    ("2^10", "1024", False),
    ("√16", "4", False),
    ("solve(x^2 = 4, x)", "-2", False),
    ("diff(sin(x), x)", "cos(x)", False),
    ("integrate(x^2, x)", "3", False),  # pretty 输出 x³/3
]


def run_case(expr):
    p = subprocess.Popen([PY, SCRIPT], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                         stderr=subprocess.STDOUT)
    out, _ = p.communicate((expr + "\nquit\n").encode("utf-8"), timeout=15)
    return out.decode("utf-8", "replace")


def main():
    passed = failed = 0
    for expr, expected, should_error in CASES:
        try:
            out = run_case(expr)
        except subprocess.TimeoutExpired:
            print("FAIL  %-55s TIMEOUT (15s)" % expr[:55])
            failed += 1
            continue
        result_line = ""
        for line in out.splitlines():
            if "Enter an expression:" in line:
                result_line = line.split("Enter an expression:", 1)[1].strip()
                break
        is_error = ("Error" in result_line) or ("错误" in result_line)
        ok = (expected in result_line) and (is_error == should_error)
        if ok:
            passed += 1
            print("PASS  %-55s -> %s" % (expr[:55], result_line[:45]))
        else:
            failed += 1
            print("FAIL  %-55s expected %r(error=%s), got %r" %
                  (expr[:55], expected, should_error, result_line[:60]))
    print("\n%d passed, %d failed" % (passed, failed))
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
