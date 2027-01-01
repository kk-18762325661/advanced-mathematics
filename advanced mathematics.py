import ast
import math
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


def safe_log(value, base=None):
    """实数域对数：0 与负数无定义，避免 zoo / ⅈπ 被当成答案。"""
    value = sp.sympify(value)
    base = sp.E if base is None else sp.sympify(base)
    if value.is_number:
        if not value.is_real or value <= 0 or not base.is_real or base <= 0 or base == 1:
            raise ValueError("log of non-positive or complex argument is undefined")
    return sp.log(value) if base is sp.E else sp.log(value, base)


def safe_inverse_trig(func):
    """asin / acos 实数域参数必须在 [-1, 1]。"""
    def wrapper(value):
        value = sp.sympify(value)
        if value.is_number and value.is_real and abs(value) > 1:
            raise ValueError("%s argument out of range [-1, 1]" % func.__name__)
        return func(value)
    wrapper.__name__ = func.__name__
    return wrapper


def safe_tan(value):
    """tan 在 π/2 的奇数倍无定义，不给 zoo/巨大残差。"""
    value = sp.sympify(value)
    ratio = sp.simplify(2 * value / sp.pi)
    if value.is_number and ratio.is_Integer and ratio % 2 != 0:
        raise ValueError("tan is undefined at odd multiples of pi/2")
    return sp.tan(value)


def safe_cot(value):
    """cot 在 π 的整数倍无定义。"""
    value = sp.sympify(value)
    if value.is_number and (value / sp.pi).is_integer:
        raise ValueError("cot is undefined at multiples of pi")
    return sp.cot(value)


def safe_factorial(value):
    """阶乘只对非负整数有定义。"""
    value = sp.sympify(value)
    if value.is_number and value.is_integer and value < 0:
        raise ValueError("factorial is undefined for negative integers")
    return sp.factorial(value)


def safe_gamma(value):
    """伽马函数在非正整数处有极点。"""
    value = sp.sympify(value)
    if value.is_number and value.is_integer and value <= 0:
        raise ValueError("gamma is undefined at non-positive integers")
    return sp.gamma(value)


SOLVE_IDENTITY = "all real numbers (identity)"
SOLVE_NO_SOLUTION = "no solution"


def safe_solve(equation, *args, **kwargs):
    """统一方程求解语义：先判恒等式/常量矛盾，再校验目标符号，最后求解。

    与零依赖 C++ 版保持一致：
      1. lhs - rhs 化简恒为 0 -> all real numbers (identity)
      2. 为非零常量         -> no solution
      3. 目标符号未出现      -> symbol ... does not appear in the equation
      4. 其余交给 sp.solve
    """
    items = equation if isinstance(equation, (list, tuple, set)) else [equation]
    targets = []
    for arg in args:
        if hasattr(arg, "free_symbols"):
            targets.append(arg)
        elif isinstance(arg, (list, tuple, set)):
            targets.extend(x for x in arg if hasattr(x, "free_symbols"))

    if len(items) == 1:
        # Eq(1,1)/Eq(x,x) 会被 SymPy 直接求值为 BooleanTrue/BooleanFalse
        if items[0] is sp.S.true:
            return SOLVE_IDENTITY
        if items[0] is sp.S.false:
            return SOLVE_NO_SOLUTION
    if len(items) == 1 and isinstance(items[0], sp.Equality) and len(targets) == 1:
        residual = sp.simplify(items[0].lhs - items[0].rhs)
        target = targets[0]
        if residual == 0:
            return SOLVE_IDENTITY
        if not residual.free_symbols:
            return SOLVE_NO_SOLUTION
        if target not in residual.free_symbols:
            raise ValueError("symbol %s does not appear in the equation" % target)
        return sp.solve(equation, *args, **kwargs)

    symbols_in_eq = set()
    for item in items:
        symbols_in_eq |= getattr(item, "free_symbols", set())
    for target in targets:
        if target not in symbols_in_eq:
            raise ValueError("symbol %s does not appear in the equation" % target)
    return sp.solve(equation, *args, **kwargs)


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
    "ln": safe_log,
    "log": safe_log,
    "log2": lambda value: safe_log(value, 2),
    "log10": lambda value: safe_log(value, 10),
    "asin": safe_inverse_trig(sp.asin),
    "acos": safe_inverse_trig(sp.acos),
    "tan": safe_tan,
    "cot": safe_cot,
    "factorial": safe_factorial,
    "gamma": safe_gamma,
    "abs": sp.Abs,
    "solve": safe_solve,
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


def replace_sum_product_aliases(expression):
    """支持帮助文本里的 sum(var=lo,hi,expr) / product(var=lo,hi,expr)，形状错误报自己的文案。"""
    while True:
        matches = list(re.finditer(r"(?<![A-Za-z0-9_])(sum|product)\s*\(", expression))
        replaced = False
        for match in reversed(matches):
            func = match.group(1)
            start = match.end() - 1
            close = matching_parenthesis(expression, start)
            args = split_top_level(expression[start + 1:close])
            target = "summation" if func == "sum" else "product"
            if len(args) == 3 and re.fullmatch(r"[A-Za-z_]\w*\s*=.*", args[0], re.S):
                variable, lower = (part.strip() for part in args[0].split("=", 1))
                body = args[2].strip()
                if not body:
                    raise ValueError(f"{func}() requires an expression to evaluate")
                replacement = f"{target}({body},({variable},{lower.strip()},{args[1].strip()}))"
                expression = expression[:match.start()] + replacement + expression[close + 1:]
                replaced = True
                break
            # 标准形式 func(body,(var,lo,hi)) 放行
            if len(args) == 2 and re.fullmatch(
                r"\(\s*[A-Za-z_]\w*\s*,[^,()]+,[^()]+\)\s*", args[1], re.S
            ):
                continue
            raise ValueError(
                f"{func}() expects {func}(var=lo,hi,expr) or "
                f"{func}(body,(var,lo,hi))"
            )
        if not replaced:
            return expression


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
    expression = replace_sum_product_aliases(expression)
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
# 顺着属性链逃逸到任意代码执行。
#
# 校验必须在「字符层」做，而不是 ast 层：normalize() 之后的串是 SymPy 的
# 输入语法（含 5!、2x、2π、Matrix([[..]]) 等），不是合法 Python，
# ast.parse 会先炸掉这些官方示例。所有已知的逃逸链都必须经过 `.` 或 `__`，
# 因此用字符级黑名单 + 少量安全属性白名单即可，且完全不影响数学输入语法。
#
# 安全属性白名单：只放行 TIPS/EXAMPLES 里出现的 SymPy 属性。
_SAFE_ATTRIBUTES = ("Reals", "Integers", "Rationals", "Complexes", "inv", "T", "det")

# 危险关键字：数学表达式用不到，且是代码执行的载体
_DANGEROUS_KEYWORDS = ("lambda", "import", "exec", "eval", "compile", "open",
                       "getattr", "setattr", "delattr", "vars", "breakpoint", "raise")

# 资源上限：防止 9^9^9 这类表达式耗尽内存/CPU
MAX_EXPONENT = 10_000          # 幂指数绝对值上限
MAX_INPUT_LENGTH = 2_000       # 输入长度上限


def _fold_constant(expr):
    """只折叠纯数字/四则运算/括号的常量表达式；不安全或非常量返回 None。"""
    if not re.fullmatch(r"[0-9\s+\-*/().]+", expr):
        return None
    try:
        return eval(expr, {"__builtins__": {}}, {})
    except (ValueError, ZeroDivisionError, SyntaxError, TypeError):
        return None


def validate_expression(normalized):
    """字符级安全校验 + 资源上限，失败抛 ValueError。"""
    if len(normalized) > MAX_INPUT_LENGTH:
        raise ValueError("expression too long (limit %d characters)" % MAX_INPUT_LENGTH)

    # 1) 双下划线：所有已知逃逸链都含 __（__globals__/__class__/__subclasses__ ...）
    if "__" in normalized:
        raise ValueError("double underscore is not allowed for security")

    # 2) 危险关键字（用单词边界，避免误伤变量名里的字母）
    for keyword in _DANGEROUS_KEYWORDS:
        if re.search(r"\b" + re.escape(keyword) + r"\b", normalized):
            raise ValueError("keyword %r is not allowed for security" % keyword)

    # 3) 分号（多语句注入）
    if ";" in normalized:
        raise ValueError("semicolon is not allowed")

    # 4) 属性访问：先把安全属性抹掉，再去掉数字字面量里的小数点
    #    （round(-2.5) 的点是小数，不是属性访问）
    cleaned = normalized
    for attr in _SAFE_ATTRIBUTES:
        cleaned = cleaned.replace("." + attr, "")
    cleaned = re.sub(r"\d+\.\d+", "NUM", cleaned)  # 数字小数点 -> 占位
    if "." in cleaned:
        raise ValueError("attribute access is not allowed for security")

    # 5) 下标访问：只允许 Matrix 用的纯数字 list（可嵌套 [[1,2],[3,4]]）
    #    用 normalized（未被 NUM 替换的版本）做检查
    no_lists = normalized
    for attr in _SAFE_ATTRIBUTES:
        no_lists = no_lists.replace("." + attr, "")
    while True:
        # 只剥离由数字/逗号组成的 list（含剥空后的 []），不要吞掉括号外的逗号
        replaced = re.sub(
            r"\[\s*(?:[\d\s]+(?:\s*,\s*[\d\s]+)*|[,\s]*)?\s*\]", "", no_lists
        )
        if replaced == no_lists:
            break
        no_lists = replaced
    if "[" in no_lists or "]" in no_lists:
        raise ValueError("subscript access is not allowed for security")

    # 5b) 函数白名单 + 字符串字面量：未知函数/字符串不能进入 parse_expr
    for match in re.finditer(r"\b([A-Za-z_][A-Za-z0-9_]*)\s*\(", normalized):
        name = match.group(1)
        safe_attr = (
            match.start() > 0
            and normalized[match.start() - 1] == "."
            and name in _SAFE_ATTRIBUTES
        )
        if name not in LOCAL_DICT and not safe_attr:
            raise ValueError("unsupported function: %s" % name)
    for literal in re.findall(r"'([^']*)'|\"([^\"]*)\"", normalized):
        text = literal[0] or literal[1]
        if text not in ("+", "-"):  # 单侧极限方向 limit(..., x, 0, '+')
            raise ValueError("string literals are not allowed")

    # 5c) '%' 只支持二元取模（如 5 % 2），单独的 50% 给出明确错误
    if "%" in normalized and re.search(
        r"^\s*%|[(,+\-*/^]\s*%|%\s*(?:$|[),+\-*/^])", normalized
    ):
        raise ValueError("'%' is only supported as binary modulo, e.g. 5 % 2")

    # 6) 幂塔：9^9^9 或 2^(3^4) —— 指数本身还是幂，结果会爆炸
    if re.search(r"\d\s*\^\s*\(?\s*\d+\s*\^", normalized) or \
       re.search(r"\^\s*\(\s*\d+\s*\^", normalized):
        raise ValueError("power tower (a^b^c) is not allowed: it exhausts memory")

    # 7) 指数上限：常量折叠后再比较（挡住 2^(1000*1000) 这类绕过）
    for match in re.finditer(r"\^\s*(\([^()]*\)|\d+)", normalized):
        exponent = match.group(1).strip()
        value = _fold_constant(exponent)
        if value is None:
            continue
        if isinstance(value, (int, float)) and abs(value) > MAX_EXPONENT:
            raise ValueError(
                "exponent too large (limit %d); use N(...) for huge powers" % MAX_EXPONENT
            )
        # 指数未超限但结果位数过大时也要给自家文案，而非 CPython 4300 位异常
        base_match = re.search(r"(\d+(?:\.\d+)?)\s*\^\s*" + re.escape(exponent) + r"(?![0-9])", normalized)
        if base_match and isinstance(value, (int, float)) and value > 0:
            base = float(base_match.group(1))
            if base > 1 and value * math.log10(base) > 4000:
                raise ValueError("result too large (over 4000 digits); use N(...) instead")


def calculate(expression):
    normalized = normalize(expression)
    validate_expression(normalized)
    result = parse_expr(
        normalized,
        local_dict=LOCAL_DICT.copy(),
        global_dict=GLOBAL_DICT.copy(),
        transformations=TRANSFORMATIONS,
        evaluate=True,
    )
    if result is sp.nan or (hasattr(result, "has") and result.has(sp.nan)):
        raise ValueError("undefined (NaN)")
    if result is sp.zoo or (hasattr(result, "has") and result.has(sp.zoo)):
        raise ValueError("division by zero")
    return result


def format_result(value):
    if isinstance(value, str):
        return value  # solve 的恒等式 / 无解哨兵，与 C++ 版输出一致
    # 与 C++ 版一致：有限浮点结果不得超过 double 上限，避免 1e308*10 之类静默给出假大数
    if isinstance(value, sp.Float) and value.is_finite and abs(value) > sp.Float("1.7976931348623157e308"):
        raise ValueError("number out of range (exceeds double precision)")
    # 超大/超小浮点数按科学计数法输出有限有效位，避免上百位小数的假精度
    if isinstance(value, sp.Float) and value.is_finite and (
        abs(value) >= sp.Float("1e15") or (value != 0 and abs(value) < sp.Float("1e-12"))
    ):
        number = float(value)
        if number == 0:
            return "0"  # 不输出 -0
        return "%.15g" % number if abs(value) < sp.Float("1e308") else sp.N(value, 15).__str__()
    try:
        return sp.pretty(value, use_unicode=True)
    except ValueError as error:
        if "4300 digits" in str(error):
            raise ValueError("result too large; use N(...) instead") from error
        raise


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
