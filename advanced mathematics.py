import ast
import re

try:
    import sympy as sp
    from sympy.parsing.sympy_parser import (
        convert_xor,
        factorial_notation,
        implicit_multiplication_application,
        parse_expr,
        standard_transformations,
    )
except ImportError as error:
    raise SystemExit(
        "SymPy is required. Install it with: python -m pip install sympy"
    ) from error


TIPS = """
Advanced Symbolic Mathematics Calculator
========================================
Enter an expression directly; no print statement is needed. Results are exact
when possible. Use N(expression) or N(expression, digits) for a decimal value.
Output is formatted for interactive use and may span multiple lines.

Arithmetic:       +  -  *  /  ×  ÷  //  %     (1 + 2) × 3
Powers:           ^  **  superscripts          2^10, 2**10, 2¹⁰
Roots:            √  ∛  ∜  root               √16, ∛27, root(32, 5)
Factorials:       !  !!  factorial             5!, factorial(10)
Absolute value:   |x|  Abs(x)                  |3 - 8|
Constants:        π  pi  e  τ  φ  ∞  I  EulerGamma  Catalan  GoldenRatio
Comparisons:      =  !=  <  <=  >  >=  ≤  ≥  ≠  Eq(x^2, 4)

Algebra:
    expand((x + 1)^3)       factor(x^3 - 1)       simplify(sin(x)^2 + cos(x)^2)
    solve(x^2 = 4, x)       solve(Eq(x^2, 4), x)  solveset(x^2 < 4, x, S.Reals)

Functions:
    sin cos tan cot sec csc asin acos atan atan2 sinh cosh tanh
    ln log log2 log10 exp sqrt cbrt root Abs sign floor ceiling Min Max
    gamma beta erf zeta binomial C P gcd lcm
    log and ln are natural logarithms; log2 and log10 use bases 2 and 10.
    round returns an exact rational; use N(round(...)) for a decimal.
    Trigonometric functions use radians. The ° symbol is intended for angle
    inputs to trigonometric functions and binds to the immediately preceding
    atom or parenthesized group. Put ° inside arguments: sin(30°), not sin(30)°.
    Use latex(expression) for LaTeX output.

Summation and products (both bounds are inclusive):
    ∑(i=1,10,i^2)            ∑_(i=1)^(10) i²       ∑ᵢ₌₁¹⁰ i²
    ∏(k=1,5,k)               product(k, (k, 1, 5))
    summation(1/i^2, (i, 1, oo))

Calculus:
    diff(x^3, x)             diff(sin(x), x, 2)    derivative(x^3, x)
    integrate(x^2, x)        integrate(x^2, (x, 0, 1))
    ∫(x^2,x)                 ∫_(0)^(1) x^2 dx       ∫ x^2 dx
    limit(sin(x)/x, x, 0)    lim_(x->0) sin(x)/x
    series(exp(x), x, 0, 6)

Linear algebra and sets:
    Matrix([[1, 2], [3, 4]])     det(Matrix([[1, 2], [3, 4]]))
    Matrix([[1, 2], [3, 4]]).inv()
    FiniteSet(1, 2, 3)            Interval(0, 1)
    Union(Interval(0, 2), Interval(1, 3))

Implicit multiplication and Greek variables are supported:
    2π, 2(3 + 4), 2√9, α + β, sin(θ)

Commands: help/?/帮助, examples/例子, q/quit/exit/退出.
输入 帮助 查看帮助，输入 例子 查看示例，输入 退出 结束。
"""

EXAMPLES = """
例子 / Examples
===============
    2^10                         2 的 10 次方
    √16 + ∛27                    根式
    sin(30°)                     角度制三角函数
    log(e) + log10(100)          自然对数与常用对数
    round(-2.5)                  结果为 -3（半数远离零）
    ||x|-1|                      嵌套绝对值
    solve(x^2 = 4, x)            解方程
    diff(sin(x), x)              求导
    integrate(x^2, (x, 0, 1))    定积分
    latex(integrate(x^2, x))     输出 LaTeX
"""

SUPERSCRIPTS = {
    "⁰": "0", "¹": "1", "²": "2", "³": "3", "⁴": "4",
    "⁵": "5", "⁶": "6", "⁷": "7", "⁸": "8", "⁹": "9",
    "⁺": "+", "⁻": "-", "⁽": "(", "⁾": ")", "ⁿ": "n", "ⁱ": "i",
}
SUBSCRIPTS = {
    "₀": "0", "₁": "1", "₂": "2", "₃": "3", "₄": "4",
    "₅": "5", "₆": "6", "₇": "7", "₈": "8", "₉": "9",
    "₊": "+", "₋": "-", "₌": "=", "₍": "(", "₎": ")",
    "ₐ": "a", "ₑ": "e", "ₕ": "h", "ᵢ": "i", "ⱼ": "j",
    "ₖ": "k", "ₗ": "l", "ₘ": "m", "ₙ": "n", "ₒ": "o",
    "ₚ": "p", "ᵣ": "r", "ₛ": "s", "ₜ": "t", "ᵤ": "u",
    "ᵥ": "v", "ₓ": "x",
}
SYMBOL_TRANSLATION = str.maketrans({
    "−": "-", "–": "-", "—": "-",
    "×": "*", "✕": "*", "✖": "*", "⋅": "*", "·": "*",
    "÷": "/", "≤": "<=", "≥": ">=", "≠": "!=",
    "【": "(", "】": ")", "［": "[", "］": "]",
    "，": ",", "＝": "=", "＋": "+", "－": "-",
    "∞": "oo",
})
COMPACT_BOUNDS = re.compile(
    r"([∑∏])([" + re.escape("".join(SUBSCRIPTS)) + r"]+)"
    r"([" + re.escape("".join(SUPERSCRIPTS)) + r"]+)"
)
TRANSFORMATIONS = standard_transformations + (
    convert_xor,
    factorial_notation,
    implicit_multiplication_application,
)


def nth_root(value, degree=2):
    if degree == 0:
        raise ValueError("The root degree cannot be 0")
    return sp.root(value, degree)


def symbolic_round(value, digits=0):
    digits = int(digits)
    factor = sp.Integer(10) ** digits
    return sp.sign(value) * sp.floor(
        sp.Abs(value) * factor + sp.Rational(1, 2)
    ) / factor


def permutation_count(n, r):
    return sp.factorial(n) / sp.factorial(n - r)


SYMPY_NAMES = """
Integer Float Rational Symbol symbols Function Wild
E I pi oo zoo nan EulerGamma Catalan GoldenRatio TribonacciConstant S
exp log sqrt root Abs sign arg conjugate re im floor ceiling Min Max
sin cos tan cot sec csc asin acos atan acot asec acsc atan2
sinh cosh tanh coth sech csch asinh acosh atanh acoth asech acsch
factorial factorial2 binomial gamma loggamma polygamma digamma trigamma
beta erf erfc erfi fresnels fresnelc zeta dirichlet_eta lerchphi polylog
gcd lcm igcd ilcm
Sum Product summation product
Limit limit Derivative diff Integral integrate
Eq Ne Lt Le Gt Ge And Or Not Xor Equivalent Implies
FiniteSet Interval Union Intersection Complement Contains Subset Superset
ImageSet ConditionSet
Matrix ImmutableMatrix MutableMatrix MatrixSymbol ones zeros eye diag
transpose det trace rank rref
expand factor simplify cancel apart together collect trigsimp expand_trig
expand_log logcombine powsimp radsimp nsimplify
solve solveset linsolve nonlinsolve dsolve rsolve series residue N latex
""".split()
LOCAL_DICT = {
    name: getattr(sp, name) for name in SYMPY_NAMES if hasattr(sp, name)
}
LOCAL_DICT.update({
    "e": sp.E,
    "π": sp.pi,
    "τ": 2 * sp.pi,
    "φ": sp.GoldenRatio,
    "tau": 2 * sp.pi,
    "phi": sp.GoldenRatio,
    "inf": sp.oo,
    "ln": sp.log,
    "log": sp.log,
    "log2": lambda value: sp.log(value, 2),
    "log10": lambda value: sp.log(value, 10),
    "root": nth_root,
    "cbrt": lambda value: nth_root(value, 3),
    "round": symbolic_round,
    "min": sp.Min,
    "max": sp.Max,
    "deg": lambda value: value * sp.pi / 180,
    "sum": sp.summation,
    "prod": sp.product,
    "derivative": sp.diff,
    "D": sp.diff,
    "integral": sp.integrate,
    "lim": sp.limit,
    "C": sp.binomial,
    "P": permutation_count,
})
GLOBAL_DICT = {"__builtins__": {}}


def matching_parenthesis(text, start):
    depth = 0
    for index in range(start, len(text)):
        if text[index] == "(":
            depth += 1
        elif text[index] == ")":
            depth -= 1
            if depth == 0:
                return index
    raise ValueError("Unmatched parentheses")


def split_top_level(text, delimiter=","):
    parts = []
    start = 0
    depths = {"(": 0, "[": 0, "{": 0}
    pairs = {")": "(", "]": "[", "}": "{"}
    for index, char in enumerate(text):
        if char in depths:
            depths[char] += 1
        elif char in pairs:
            depths[pairs[char]] -= 1
        elif char == delimiter and not any(depths.values()):
            parts.append(text[start:index])
            start = index + 1
    parts.append(text[start:])
    return parts


def replace_compact_bounds(expression):
    def replacement(match):
        operator = match.group(1)
        lower = "".join(SUBSCRIPTS[char] for char in match.group(2))
        upper = "".join(SUPERSCRIPTS[char] for char in match.group(3))
        return f"{operator}_({lower})^({upper})"

    return COMPACT_BOUNDS.sub(replacement, expression)


def convert_superscripts(expression):
    result = []
    position = 0
    while position < len(expression):
        if expression[position] not in SUPERSCRIPTS:
            result.append(expression[position])
            position += 1
            continue
        exponent = []
        while position < len(expression) and expression[position] in SUPERSCRIPTS:
            exponent.append(SUPERSCRIPTS[expression[position]])
            position += 1
        result.append("^(" + "".join(exponent) + ")")
    return "".join(result)


def convert_subscripts(expression):
    subscript_characters = re.escape("".join(SUBSCRIPTS))
    pattern = re.compile(r"(\w)([" + subscript_characters + r"]+)")

    def replacement(match):
        suffix = "".join(SUBSCRIPTS[char] for char in match.group(2))
        return f"{match.group(1)}_{suffix}"

    return pattern.sub(replacement, expression)


def replace_roots(expression):
    while True:
        positions = [expression.rfind(symbol) for symbol in ("√", "∛", "∜")]
        position = max(positions)
        if position < 0:
            return expression
        symbol = expression[position]
        degree = {"√": 2, "∛": 3, "∜": 4}[symbol]
        start = position + 1
        while start < len(expression) and expression[start].isspace():
            start += 1
        if start >= len(expression):
            raise ValueError("A root symbol must be followed by an expression")
        if expression[start] == "(":
            end = matching_parenthesis(expression, start) + 1
        else:
            match = re.match(
                r"[+-]?(?:\d+(?:\.\d*)?|\.\d+|[^\W\d]\w*(?:\([^()]*\))?)"
                r"(?:\^\([^)]*\)|\^[A-Za-z0-9_.]+)?",
                expression[start:],
            )
            if match is None:
                raise ValueError(f"Cannot determine the operand of {symbol}")
            end = start + match.end()
        operand = expression[start:end]
        expression = (
            expression[:position]
            + f"root({operand},{degree})"
            + expression[end:]
        )


def replace_absolute_values(expression):
    pattern = re.compile(r"\|([^|]+)\|")
    while pattern.search(expression):
        expression = pattern.sub(r"Abs(\1)", expression)
    return expression


def replace_degrees(expression):
    if re.search(
        r"\b(?:sin|cos|tan|cot|sec|csc)\s*\([^()]*\)\s*°",
        expression,
    ):
        raise ValueError(
            "请把 ° 放在函数参数内：用 sin(30°)，不要写 sin(30)° / "
            "Put ° inside function arguments: use sin(30°), not sin(30)°"
        )
    pattern = re.compile(
        r"(\([^()]*\)|[^\W\d]\w*|\d+(?:\.\d*)?|\.\d+)\s*°"
    )
    while pattern.search(expression):
        expression = pattern.sub(r"deg(\1)", expression)
    if "°" in expression:
        raise ValueError(
            "角度符号必须跟在数字或表达式后 / "
            "The degree symbol must follow a number or expression"
        )
    return expression


def expression_tail_end(expression, start):
    depths = {"(": 0, "[": 0, "{": 0}
    pairs = {")": "(", "]": "[", "}": "{"}
    for index in range(start, len(expression)):
        char = expression[index]
        if char in depths:
            depths[char] += 1
        elif char in pairs:
            if depths[pairs[char]] == 0:
                return index
            depths[pairs[char]] -= 1
        elif char == "," and not any(depths.values()):
            return index
    return len(expression)


def replace_sums_and_products(expression):
    while True:
        positions = [index for index in (expression.find("∑"), expression.find("∏")) if index >= 0]
        if not positions:
            return expression
        position = min(positions)
        operator = expression[position]
        function = "summation" if operator == "∑" else "product"
        start = position + 1
        while start < len(expression) and expression[start].isspace():
            start += 1

        if start < len(expression) and expression[start] == "(":
            close = matching_parenthesis(expression, start)
            arguments = split_top_level(expression[start + 1:close])
            if len(arguments) != 3:
                raise ValueError(f"Use {operator}(i=lower,upper,expression)")
            end = close + 1
            body = arguments[2]
        else:
            if start >= len(expression) or expression[start] != "_":
                raise ValueError(f"Use {operator}(i=lower,upper,expression)")
            lower_start = start + 1
            while lower_start < len(expression) and expression[lower_start].isspace():
                lower_start += 1
            if lower_start >= len(expression) or expression[lower_start] != "(":
                raise ValueError(f"Expected ( after {operator}_")
            lower_end = matching_parenthesis(expression, lower_start)
            caret = lower_end + 1
            while caret < len(expression) and expression[caret].isspace():
                caret += 1
            if caret >= len(expression) or expression[caret] != "^":
                raise ValueError(f"Expected ^ after the lower bound of {operator}")
            upper_start = caret + 1
            while upper_start < len(expression) and expression[upper_start].isspace():
                upper_start += 1
            if upper_start >= len(expression) or expression[upper_start] != "(":
                raise ValueError(f"Expected ( after {operator}_...^")
            upper_end = matching_parenthesis(expression, upper_start)
            arguments = [
                expression[lower_start + 1:lower_end],
                expression[upper_start + 1:upper_end],
            ]
            body_start = upper_end + 1
            end = expression_tail_end(expression, body_start)
            body = expression[body_start:end]

        bound = arguments[0].split("=", 1)
        if len(bound) != 2 or not bound[0].strip().isidentifier():
            raise ValueError("A bound must have the form variable=lower")
        variable, lower = (part.strip() for part in bound)
        upper = arguments[1].strip()
        body = body.strip()
        if not body:
            raise ValueError(f"{operator} requires an expression to evaluate")
        replacement = f"{function}({body},({variable},{lower},{upper}))"
        expression = expression[:position] + replacement + expression[end:]


def replace_integrals(expression):
    while "∫" in expression:
        position = expression.find("∫")
        start = position + 1
        while start < len(expression) and expression[start].isspace():
            start += 1
        if start < len(expression) and expression[start] == "(":
            expression = expression[:position] + "integrate" + expression[start:]
            continue

        lower = upper = None
        if start < len(expression) and expression[start] == "_":
            lower_start = start + 1
            while lower_start < len(expression) and expression[lower_start].isspace():
                lower_start += 1
            if lower_start >= len(expression) or expression[lower_start] != "(":
                raise ValueError("Expected ( after ∫_")
            lower_end = matching_parenthesis(expression, lower_start)
            caret = lower_end + 1
            while caret < len(expression) and expression[caret].isspace():
                caret += 1
            if caret >= len(expression) or expression[caret] != "^":
                raise ValueError("Expected ^ after the integral lower bound")
            upper_start = caret + 1
            while upper_start < len(expression) and expression[upper_start].isspace():
                upper_start += 1
            if upper_start >= len(expression) or expression[upper_start] != "(":
                raise ValueError("Expected ( after the integral ^")
            upper_end = matching_parenthesis(expression, upper_start)
            lower = expression[lower_start + 1:lower_end]
            upper = expression[upper_start + 1:upper_end]
            start = upper_end + 1

        end = expression_tail_end(expression, start)
        tail = expression[start:end]
        match = re.match(r"\s*(.+)\s*d([^\W\d]\w*)(.*?)\s*$", tail)
        if match is None or not match.group(1).strip():
            raise ValueError("An integral without parentheses must contain a differential such as dx")
        body, variable, suffix = match.groups()
        body = body.strip()
        if body.endswith("*"):
            body = body[:-1].rstrip()
        bounds = f"({variable},{lower},{upper})" if lower is not None else variable
        replacement = f"integrate({body},{bounds})"
        expression = expression[:position] + replacement + suffix + expression[end:]
    return expression


def replace_limits(expression):
    pattern = re.compile(
        r"\blim\s*_\s*\(\s*([^\W\d]\w*)\s*(?:->|→|⟶)\s*([^)]+)\)\s*"
    )
    while True:
        match = pattern.search(expression)
        if match is None:
            return expression
        variable, point = match.groups()
        direction = ""
        point = point.strip()
        if point.endswith("+") and point != "+":
            point = point[:-1]
            direction = ",'+'"
        elif point.endswith("-") and point != "-":
            point = point[:-1]
            direction = ",'-'"
        end = expression_tail_end(expression, match.end())
        body = expression[match.end():end].strip()
        if not body:
            raise ValueError("A limit requires an expression")
        replacement = f"limit({body},{variable},{point}{direction})"
        expression = expression[:match.start()] + replacement + expression[end:]


def top_level_equality(expression):
    depths = {"(": 0, "[": 0, "{": 0}
    pairs = {")": "(", "]": "[", "}": "{"}
    for index, char in enumerate(expression):
        if char in depths:
            depths[char] += 1
        elif char in pairs:
            depths[pairs[char]] -= 1
        elif char == "=" and not any(depths.values()):
            previous = expression[index - 1] if index else ""
            following = expression[index + 1] if index + 1 < len(expression) else ""
            if previous not in "=!<>" and following != "=":
                return index
    return -1


def replace_equalities(expression):
    arguments = split_top_level(expression)
    if len(arguments) > 1:
        return ",".join(replace_equalities(argument) for argument in arguments)

    equality = top_level_equality(expression)
    if equality >= 0:
        left = replace_equalities(expression[:equality])
        right = replace_equalities(expression[equality + 1:])
        return f"Eq({left},{right})"

    result = []
    position = 0
    while position < len(expression):
        if expression[position] != "(":
            result.append(expression[position])
            position += 1
            continue
        end = matching_parenthesis(expression, position)
        result.append("(")
        result.append(replace_equalities(expression[position + 1:end]))
        result.append(")")
        position = end + 1
    return "".join(result)


def normalize(expression):
    expression = expression.translate(SYMBOL_TRANSLATION)
    expression = re.sub(r"∂\s*\(", "diff(", expression)
    expression = replace_compact_bounds(expression)
    expression = convert_superscripts(expression)
    expression = convert_subscripts(expression)
    expression = replace_sums_and_products(expression)
    expression = replace_integrals(expression)
    expression = replace_limits(expression)
    expression = replace_roots(expression)
    expression = replace_absolute_values(expression)
    expression = replace_degrees(expression)
    return replace_equalities(expression)


# ---------------------------------------------------------------------------
# 求值前的安全校验（Sandboxed evaluation）
# ---------------------------------------------------------------------------
# 背景：parse_expr 的 global_dict 只清了 __builtins__，但 local_dict 里放着
# SymPy 函数对象，例如 gcd.__globals__['__builtins__']['__import__'] 可以
# 顺着属性链逃逸到任意代码执行。这里在 parse_expr 之前用 ast 做白名单校验：
# 只放行算术表达式所需的语法节点，禁止属性访问 / 下标 / lambda / 推导式等。
#
# 允许的节点：常量、名字、二元/一元运算、函数调用、元组（求和界）、比较。
# 函数名必须是 LOCAL_DICT 中登记过的，或少数明确安全的内建（如 Abs/Eq）。
_ALLOWED_NODES = (
    ast.Expression, ast.BinOp, ast.UnaryOp, ast.Call, ast.Name, ast.Load,
    ast.Constant, ast.Tuple, ast.Compare,
    ast.Add, ast.Sub, ast.Mult, ast.Div, ast.FloorDiv, ast.Mod, ast.Pow,
    ast.USub, ast.UAdd, ast.Eq, ast.NotEq, ast.Lt, ast.LtE, ast.Gt, ast.GtE,
    ast.keyword,
)
# 函数调用白名单：只有这些名字能作为函数调用（防止 gcd.__globals__ 之类逃逸）
_ALLOWED_CALLS = set(LOCAL_DICT) | {
    "Abs", "Eq", "Ne", "Lt", "Le", "Gt", "Ge", "And", "Or", "Not", "Xor",
    "Integer", "Float", "Rational", "Symbol", "symbols", "Function",
    "Sum", "Product", "Limit", "Derivative", "Integral", "Matrix",
    "FiniteSet", "Interval", "Union", "Intersection", "Complement",
    "EmptySet", "ConditionSet", "ImageSet",
}
# 危险名字模式：双下划线开头/结尾的属性逃逸名，绝不允许出现
_DANGEROUS_NAMES = {"__builtins__", "__import__", "__globals__", "__class__",
                    "__dict__", "__subclasses__", "__mro__", "__getattribute__",
                    "eval", "exec", "compile", "open", "input", "getattr",
                    "setattr", "delattr", "vars", "dir", "help", "breakpoint"}

# 资源上限：防止 9^9^9 这类表达式耗尽内存/CPU
MAX_EXPONENT = 10_000          # 幂指数绝对值上限
MAX_AST_NODES = 2_000          # 表达式节点数上限
MAX_INPUT_LENGTH = 2_000       # 输入长度上限


def validate_expression(normalized):
    """对归一化后的字符串做白名单 + 资源校验，失败抛 ValueError。"""
    if len(normalized) > MAX_INPUT_LENGTH:
        raise ValueError("expression too long (limit %d characters)" % MAX_INPUT_LENGTH)

    # SymPy 的 convert_xor 把 ^ 当乘方；Python ast 里 ^ 是 BitXor，
    # 校验前先按同样规则改写，避免合法的 2^10 被误判。
    check_source = normalized.replace("^", "**")

    try:
        tree = ast.parse(check_source, mode="eval")
    except SyntaxError as error:
        raise ValueError("invalid expression: %s" % error) from error

    node_count = 0
    for node in ast.walk(tree):
        node_count += 1
        if node_count > MAX_AST_NODES:
            raise ValueError("expression too complex (limit %d nodes)" % MAX_AST_NODES)
        if not isinstance(node, _ALLOWED_NODES):
            raise ValueError(
                "disallowed syntax: %s (attribute access, subscript, lambda, "
                "comprehension and similar constructs are blocked for security)"
                % type(node).__name__
            )
        if isinstance(node, ast.Name):
            if node.id.startswith("__") or node.id in _DANGEROUS_NAMES:
                raise ValueError("blocked name: %s" % node.id)
        if isinstance(node, ast.Call):
            if not isinstance(node.func, ast.Name):
                raise ValueError("only direct function calls are allowed")
            if node.func.id not in _ALLOWED_CALLS:
                raise ValueError("unknown function: %s" % node.func.id)
        # 幂运算资源上限
        if isinstance(node, ast.BinOp) and isinstance(node.op, ast.Pow):
            exp = node.right
            if isinstance(exp, ast.UnaryOp) and isinstance(exp.op, (ast.USub, ast.UAdd)):
                exp = exp.operand
            # 幂塔（如 9^9^9 -> 9**(9**9)）：指数本身还是幂，结果会爆炸
            if isinstance(exp, ast.BinOp) and isinstance(exp.op, ast.Pow):
                raise ValueError("power tower (a^b^c) is not allowed: it exhausts memory")
            if isinstance(exp, ast.Constant) and isinstance(exp.value, (int, float)):
                if abs(exp.value) > MAX_EXPONENT:
                    raise ValueError(
                        "exponent too large (limit %d); use N(...) for huge powers"
                        % MAX_EXPONENT
                    )


def calculate(expression):
    normalized = normalize(expression)
    validate_expression(normalized)
    return parse_expr(
        normalized,
        local_dict=LOCAL_DICT.copy(),
        global_dict=GLOBAL_DICT.copy(),
        transformations=TRANSFORMATIONS,
        evaluate=True,
    )


def format_result(value):
    return sp.pretty(value, use_unicode=True)


def main():
    print(TIPS)
    while True:
        try:
            expression = input("请输入表达式 / Enter an expression: ").strip()
        except (EOFError, KeyboardInterrupt):
            print("\n再见 / Goodbye!")
            break
        command = expression.lower()
        if command in ("q", "quit", "exit", "退出"):
            print("再见 / Goodbye!")
            break
        if command in ("help", "?", "帮助"):
            print(TIPS)
            continue
        if command in ("example", "examples", "例子", "示例"):
            print(EXAMPLES)
            continue
        if not expression:
            continue
        try:
            print(format_result(calculate(expression)))
        except Exception as error:
            print("错误 / Error:", error)


if __name__ == "__main__":
    main()
