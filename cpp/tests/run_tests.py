#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""自包含版 C++ 计算器的回归测试。

用法：
    python run_tests.py path/to/advanced_mathematics.exe

每条用例是 (输入表达式, 期望输出片段)。程序把每个输入单独喂给 exe，
在输出里找对应结果行，检查是否包含期望片段。
"""
import subprocess
import sys

CASES = [
    # 算术 / 幂 / 根式
    ("2^10", "1024"),
    ("(1+2)×3", "9"),
    ("1+1", "2"),
    ("√16", "4"),
    ("∛27", "3"),
    ("|3-8|", "5"),
    ("5!", "120"),
    ("5!!", "15"),
    ("sin(30°)", "0.5"),
    ("log(e)", "1"),
    ("5 % 2", "1"),
    # 方程
    ("solve(Eq(x^2-4,0),x)", "2, -2"),
    ("solve(Eq(2*x+3,7),x)", "2"),
    # 求导
    ("diff(x^3,x)", "3*x^2"),
    ("diff(sin(x),x)", "cos(x)"),
    ("diff(x^(1/2),x)", "x^-1/2"),  # 允许 x^1/2*1/2*x^-1 形式，见下方 fuzzy
    # 积分
    ("integrate(x^2,x)", "x^3*1/3"),
    ("∫_(0)^(1) x² dx", "1/3"),
    ("integrate(x^2,x,0,1)", "1/3"),
    # 求和 / 数值
    ("∑(i=1,10,i)", "55"),
    ("N(pi,12)", "3.14159265359"),
    # 嵌套绝对值
    ("||x|-1|", "Abs(Abs(x)"),
    # 明确的错误（不再静默回显）
    ("expand((x+1)^3)", "not supported"),
    ("factor(x^3-1)", "not supported"),
    ("simplify(sin(x)^2+cos(x)^2)", "not supported"),
    ("limit(sin(x)/x,x,0)", "not supported"),
    ("sqrt(-1)", "negative"),
    ("root(-4,2)", "negative"),
    ("2^100", "overflow"),
    ("2^10000", "overflow"),
    ("10^18*10^18", "overflow"),
    ("sin(1,2)", "1 argument"),
]

# 这些用例允许等价的多种写法
FUZZY = {
    "diff(x^(1/2),x)": ["x^-1/2", "x^1/2*1/2*x^-1", "1/(2*sqrt(x))"],
}


def run_one(exe, expr):
    p = subprocess.Popen([exe], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                         stderr=subprocess.STDOUT)
    out, _ = p.communicate((expr + "\nquit\n").encode("utf-8"))
    text = out.decode("utf-8", "replace")
    lines = [ln for ln in text.splitlines() if "Enter an expression:" in ln]
    # 提示行格式："请输入表达式 / Enter an expression: <结果>"
    # 管道输入时第一条提示行后就跟着本条结果（第二条是 quit 的再见）
    if not lines:
        return ""
    return lines[0].split("Enter an expression:", 1)[1].strip()


def main():
    if len(sys.argv) < 2:
        print("用法: python run_tests.py <exe 路径>")
        sys.exit(2)
    exe = sys.argv[1]
    passed = failed = 0
    for expr, expected in CASES:
        actual = run_one(exe, expr)
        accepted = FUZZY.get(expr, [expected])
        ok = any(a in actual for a in accepted)
        if ok:
            passed += 1
            print("PASS  %-30s -> %s" % (expr, actual[:50]))
        else:
            failed += 1
            print("FAIL  %-30s expected %r, got %r" % (expr, expected, actual[:80]))
    print("\n%d passed, %d failed" % (passed, failed))
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
