#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Python 原型的安全 / 资源上限 / 文档示例回归测试。

用法：
    python tests/test_security.py

覆盖三类：
  1. 安全：parse_expr 属性链逃逸必须被拒绝；
  2. 资源：9^9^9 幂塔、指数上限（含常量折叠绕过）必须快速拒绝；
  3. 文档示例：TIPS / EXAMPLES 里宣称支持的语法必须能跑通
     —— 这一类是第五轮评审发现的回归（白名单层放错导致 12 条官方示例失效）。
"""
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PY = sys.executable
SCRIPT = os.path.join(ROOT, "advanced mathematics.py")

# (输入, 期望输出片段, 是否期望报错)
CASES = [
    # --- 安全：属性链 / 危险语法必须被拒绝 ---
    ("gcd.__globals__['__builtins__']['__import__']('os').getcwd()", "Error", True),
    ("gcd.__globals__['__builtins__']['__import__']('os').system('echo pwned')", "Error", True),
    ("f.__class__", "Error", True),
    ("().__class__.__bases__", "Error", True),
    ("lambda x: x", "Error", True),
    ("__import__('os')", "Error", True),
    # --- 资源上限 ---
    ("9^9^9", "power tower", True),
    ("2^(3^4)", "power tower", True),
    ("2^100000", "exponent too large", True),
    ("2^(1000*1000)", "exponent too large", True),  # 常量折叠绕过
    # --- 合法：基础运算 ---
    ("2^10", "1024", False),
    ("√16", "4", False),
    ("solve(x^2 = 4, x)", "-2", False),
    ("diff(sin(x), x)", "cos(x)", False),
    ("integrate(x^2, x)", "3", False),
    # --- 文档示例（TIPS / EXAMPLES）：第五轮回归 ---
    ("5!", "120", False),                    # 后缀阶乘
    ("5!!", "15", False),                    # 双阶乘
    ("factorial(10)", "3628800", False),
    ("2π", "π", False),                     # 隐式乘法（pretty 输出 2⋅π）
    ("2(3+4)", "14", False),                  # 隐式乘法
    ("2√9", "6", False),                      # 隐式乘法 + 根号
    ("x²+2x+1", "x", False),                 # 上标+隐式乘法（pretty 输出含 x）
    ("Matrix([[1,2],[3,4]])", "⎡", False),     # pretty 输出矩阵括号
    ("det(Matrix([[1,2],[3,4]]))", "-2", False),
    ("Matrix([[1,2],[3,4]]).inv()", "⎡", False),
    ("solveset(x^2 < 4, x, S.Reals)", "(-2, 2)", False),
    ("α + β", "α", False),                   # 希腊变量
    ("sin(θ)", "sin", False),
    ("∑(i=1,10,i^2)", "385", False),
    ("∏(k=1,5,k)", "120", False),
    ("∫_(0)^(1) x^2 dx", "1/3", False),
    ("lim_(x->0) sin(x)/x", "1", False),
    ("FiniteSet(1, 2, 3)", "{1, 2, 3}", False),
    ("Union(Interval(0, 2), Interval(1, 3))", "[0, 3]", False),
    ("||x|-1|", "│", False),                 # 嵌套绝对值（pretty 用 │）
    ("round(-2.5)", "-3", False),             # 半数远离零（EXAMPLES）
    ("log(e) + log10(100)", "3", False),      # EXAMPLES
    # --- 本轮评审：符号常数残差 / 定义域 / 两版一致性 / 误杀与非法字符 ---
    ("sin(pi)", "0", False),
    ("cos(pi)", "-1", False),
    ("tan(pi)", "0", False),
    ("log(0)", "undefined", True),
    ("log(-1)", "undefined", True),
    ("1/0", "division by zero", True),
    ("1e308*10", "number out of range", True),  # 与 C++ 版一致：超出 double 上限直接报错
    ("1e308*1e308", "number out of range", True),
    ("1e309", "number out of range", True),
    ("solve(x^2 = 4, y)", "does not appear", True),
    ("Matrix([[1]])", "1", False),
    ("Matrix([[1,2],[3,4]]) + Matrix([[1]])", "Matrix size mismatch", True),
    ("10^10000", "result too large", True),
    ("50%", "'%' is only supported", True),
    ("globals()", "unsupported function", True),
    ("len('abc')", "unsupported function", True),
    # --- 第三轮核对：solve 恒等式 / 常量矛盾语义两版一致 ---
    ("solve(Eq(1,1),x)", "all real numbers (identity)", False),
    ("solve(Eq(x,x),x)", "all real numbers (identity)", False),
    ("solve(Eq(0,0),x)", "all real numbers (identity)", False),
    ("solve(Eq(1,2),x)", "no solution", False),
    # --- 第六轮评审：abs 别名、三角极点定义域、NaN 文案、下溢与专属错误 ---
    ("abs(-5)", "5", False),
    ("abs(-1e309)", "number out of range", True),
    ("tan(pi/2)", "tan is undefined", True),
    ("tan(3*pi/2)", "tan is undefined", True),
    ("cot(pi/2)", "0", False),
    ("cot(pi)", "cot is undefined", True),
    ("1e-400", "0", False),
    ("oo-oo", "undefined (NaN)", True),
    ("(-1)!", "factorial is undefined for negative integers", True),
    ("gamma(-1)", "gamma is undefined at non-positive integers", True),
    ("gamma(0)", "gamma is undefined at non-positive integers", True),
    # 第七轮评审：sum/product 别名、无 -0、oo 语义
    ("sum(i=1,10,i)", "55", False),
    ("sum(i=1,10,i^2)", "385", False),
    ("product(i=1,5,i)", "120", False),
    ("sum(1,i=1,10)", "sum() expects", True),
    ("-1e-400", "0", False),
    ("oo+1", "∞", False),
    ("oo*0", "undefined (NaN)", True),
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
            print("FAIL  %-52s TIMEOUT (15s)" % expr[:52])
            failed += 1
            continue
        # SymPy 的 pretty 输出可能跨多行（如 x²+2x+1 的分数形式），
        # 取第一条提示行之后、第二条提示行之前的全部内容作为结果。
        lines = out.splitlines()
        first = next((i for i, ln in enumerate(lines) if "Enter an expression:" in ln), None)
        if first is None:
            result_line = ""
        else:
            result_line = lines[first].split("Enter an expression:", 1)[1].strip()
            for ln in lines[first + 1:]:
                if "Enter an expression:" in ln:
                    break
                result_line += " " + ln.strip()
        is_error = ("Error" in result_line) or ("错误" in result_line)
        ok = (expected in result_line) and (is_error == should_error)
        if ok:
            passed += 1
            print("PASS  %-52s -> %s" % (expr[:52], result_line[:40]))
        else:
            failed += 1
            print("FAIL  %-52s expected %r(error=%s), got %r" %
                  (expr[:52], expected, should_error, result_line[:55]))
    print("\n%d passed, %d failed" % (passed, failed))
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
