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
    ("diff(x^(1/2),x)", "x^(1/2)*1/2*x^-1"),  # 有理指数必须带括号，无歧义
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
    # 本轮：错答案与无歧义输出
    ("solve(Eq(x^4-1,0),x)", "degree > 3"),
    ("-2^2", "-4"),
    ("(-2)^2", "4"),
    ("2^-3", "1/8"),
    ("x^(3/2)", "x^(3/2)"),          # 不能是 x^3/2
    ("1/(x^2)", "(x^2)^-1"),         # 不能是 x^2^-1
    ("20!", "2432902008176640000"),  # 精确整数，不能是浮点
    ("100!", "too large"),
    ("f(x)", "undefined function"),
    ("sin(x)%2", "symbolic operand"),
    # 本轮：静默未求值 / 错误陈述 / 假精度
    ("2+diff(x^2,x)", "only allowed at top level"),
    ("integrate(x^2,x)+1", "only allowed at top level"),
    ("solve(Eq(x,x),x)", "all real numbers"),
    ("N(1/3,20)", "(approx)"),
    # 本轮评审：大数溢出、符号常数残差、定义域、目标变量与非法字符
    ("1e308*10", "out of range"),
    ("1e308*1e308", "out of range"),
    ("1e309", "out of range"),
    ("sin(pi)", "0"),
    ("cos(pi)", "-1"),
    ("tan(pi)", "0"),
    ("log(0)", "undefined"),
    ("log(-1)", "undefined"),
    ("asin(2)", "out of range"),
    ("acos(2)", "out of range"),
    ("solve(x^2=4,y)", "does not appear"),
    ("solve(Eq(1,1),x)", "all real numbers"),
    ("solve(Eq(0,0),x)", "all real numbers"),
    ("solve(Eq(1,2),x)", "no solution"),
    ("50%", "'%' is only supported"),
    # 第六轮评审：帮助与实现一致、三角极点、下溢、精度与明确不支持
    ("sum(i=1,10,i)", "55"),
    ("tan(pi/2)", "tan is undefined"),
    ("tan(3*pi/2)", "tan is undefined"),
    ("cot(pi/2)", "0"),
    ("cot(pi)", "cot is undefined"),
    ("1e-400", "0"),
    ("1e-310", "9.99999999999997e-311"),
    ("summation(1/i^2,(i,1,oo))", "not supported: infinite summation"),
    ("Matrix([[1]])", "not supported: Matrix"),
    ("(-1)!", "factorial is undefined for negative integers"),
    # 第七轮评审：三角极点精确判定、sec/csc 保护、product 别名与 NaN 语义
    ("cot(1e-13)", "10000000000000"),
    ("tan(1e-13)", "1e-013"),
    ("tan(2e-13)", "2e-013"),
    ("cot(pi/2+1e-13)", "-1e-013"),
    ("tan(pi/2-1e-13)", "10000000000000"),
    ("sec(pi/2)", "sec is undefined"),
    ("csc(pi)", "csc is undefined"),
    ("sec(0)", "1"),
    ("csc(pi/2)", "1"),
    ("product(i=1,5,i)", "120"),
    ("sum(1,i=1,10)", "expects sum(var=lo,hi,expr)"),
    ("oo-oo", "undefined (NaN)"),
    ("oo*0", "undefined (NaN)"),
    ("0/0", "undefined (NaN)"),
    ("oo+1", "∞"),
]

# 无歧义输出：这些模式绝不能出现在结果里
FORBIDDEN = {
    "x^(3/2)": ["x^3/2"],            # 会被读成 x³/2
    "diff(x^(1/2),x)": ["x^1/2*"],   # 会被读成 x/2
    "1/(x^2)": ["x^2^-1"],
    "sin(pi)": ["1.2246"],
    "tan(pi)": ["1.2246"],
    "log(0)": ["log(0)"],            # 不得静默回显
    "log(-1)": ["log(-1)"],
    "asin(2)": ["asin(2)"],
    "acos(2)": ["acos(2)"],
    "tan(pi/2)": ["1.63312", "e+016"],
    "cot(pi/2)": ["6.12323", "e-017"],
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
        ok = expected in actual
        # 无歧义断言：禁止的歧义写法出现即判失败
        for bad in FORBIDDEN.get(expr, []):
            if bad in actual:
                ok = False
                print("  (ambiguous output contains %r)" % bad)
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
