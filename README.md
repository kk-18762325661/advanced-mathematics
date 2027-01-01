# Advanced Symbolic Mathematics Calculator

基于 SymPy 的交互式符号数学计算器原型：直接输入 Unicode 数学表达式（如 `√16`、`2¹⁰`、`∑ᵢ₌₁¹⁰ i²`、`∫_(0)^(1) x² dx`），经归一化后交给 SymPy 精确求值。

## 关于本项目的来源

本项目最初的原型由 AI 辅助生成（Trae），作者在此基础上进行了
整理、审查、测试和修改。它目前的定位是**语法设计与交互体验的参考实现**，
用于快速验证"Unicode 数学输入 → 符号表达式"这一层的设计是否合理。

C++ 移植工作已开始，实现见 [`cpp/`](cpp/README.md)（含零依赖的自包含版和基于 SymEngine 的完整版）。Python 版本作为：

- 语法规范的**可执行文档**（所有 `normalize()` 规则都有对应实现）
- 测试用例的**参照物**（C++ 版的输出应与 Python 版对齐）
- 供他人 fork 的**教学/原型材料**

⚠️ 由于代码含 AI 生成部分，作者不保证每一行都经过逐行审计。

**安全加固（已实现）**：`calculate()` 在调用 `parse_expr` 前对 `normalize()` 后的 SymPy 中间语法做
**字符级黑名单校验**（不套用 `ast` 白名单，否则 `5!`、`2x`、`Matrix([[..]])` 等官方示例会被误杀）：
禁止双下划线、危险关键字、分号、任意属性访问与下标访问（仅放行 Matrix 纯数字列表），函数名必须在白名单内；
同时限制幂指数（≤ 10000）、常量折叠估算结果位数（> 4000 位拒绝）、禁止幂塔 `a^b^c`，
并对 `log(0)`、`1/0`、`50%`、目标变量不出现在方程中、`solve` 非法输入给出明确报错。
安全回归测试见 [`tests/test_security.py`](tests/test_security.py)（68 passed，含安全 + 资源上限 + 文档示例 + 本轮评审用例）。

即便如此，**仍不建议在无隔离的环境里处理不可信输入**——SymPy 的 `parse_expr` 本身是求值器，
白名单是防护而非沙箱，遇到新攻击面需及时更新。

## About this project

The initial prototype was AI-assisted (Trae). The author has since reviewed,
refactored, and tested it. Its current role is a **reference implementation**
of the input-syntax layer — a way to validate "Unicode math → symbolic
expression" design quickly.

A C++ port is in progress under [`cpp/`](cpp/README.md) (a zero-dependency build and a SymEngine-based build). The Python version serves as:

- an **executable spec** for the normalization rules,
- a **test oracle** the C++ version should match,
- a **forkable prototype** for others.

⚠️ Parts of the code are AI-generated and have not been line-by-line audited.

**Security hardening (implemented)**: `calculate()` validates the normalized
SymPy syntax with **character-level blacklist checks** before calling `parse_expr`
(an `ast` whitelist would reject documented syntax like `5!`, `2x`, `Matrix([[..]])`):
double underscores, dangerous keywords, semicolons, arbitrary attribute/subscript
access and unknown functions are rejected, with a narrow allowlist for Matrix
numeric lists and safe attributes. Exponents are capped (≤ 10000), folded constant
exponents are checked against a 4000-digit result limit, and power towers (`a^b^c`)
are blocked. Security regression tests: [`tests/test_security.py`](tests/test_security.py)
(68 passed, covering security, resource limits, documented examples and review cases).

Even with these guards, **avoid untrusted input in an unisolated environment** —
`parse_expr` is an evaluator, and the whitelist is a guard, not a sandbox.

## 快速开始 / Quick start

```bash
python -m pip install sympy
python "advanced mathematics.py"
```

启动后直接输入表达式即可，无需 `print`。输入 `help` / `帮助` 查看完整语法，输入 `examples` / `例子` 查看示例，输入 `quit` / `退出` 结束。

**C++ 版**：见 [`cpp/README.md`](cpp/README.md) —— 自包含版（Dev C++ 可直接编译）与 SymEngine 版。

## 语法速览 / Syntax at a glance

| 类别 | 示例 |
| --- | --- |
| 四则运算 | `(1 + 2) × 3`、`1 ÷ 2` |
| 幂与根式 | `2^10`、`2¹⁰`、`√16`、`∛27`、`root(32, 5)` |
| 阶乘与绝对值 | `5!`、`\|3 - 8\|` |
| 方程 | `solve(x^2 = 4, x)`、`Eq(x^2, 4)` |
| 三角函数 | `sin(30°)`、`simplify(sin(x)^2 + cos(x)^2)` |
| 求和与求积 | `∑(i=1,10,i^2)`、`∏(k=1,5,k)` |
| 微积分 | `diff(x^3, x)`、`integrate(x^2, (x, 0, 1))`、`∫ x² dx`、`limit(sin(x)/x, x, 0)` |
| 输出 | `latex(integrate(x^2, x))`、`N(pi, 20)` |
