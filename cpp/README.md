# C++ 版说明

本目录是 Python 原型 `advanced mathematics.py` 的 C++ 移植，提供两个版本。

## 一、自包含版 `advanced_mathematics.cpp`（推荐，开箱即用）

零第三方依赖，**用你现有的 Dev C++ 就能直接编译运行**。

### 编译

在 Dev C++ 里新建项目，加入 `advanced_mathematics.cpp`，直接编译即可；或命令行：

```bash
g++ -std=c++11 -O2 advanced_mathematics.cpp -o advanced_mathematics.exe
```

### 已实现功能

| 类别 | 示例 | 输出 |
| --- | --- | --- |
| 算术 / 幂 | `2^10`、`(1+2)×3` | `1024`、`9` |
| 根式 | `√16`、`∛27`、`root(32,5)` | `4`、`3` |
| 绝对值 / 阶乘 | `\|3-8\|`、`5!` | `5`、`120` |
| 角度 / 对数 | `sin(30°)`、`log(e)` | `0.5`、`1` |
| 方程 | `solve(Eq(x^2-4,0),x)` | `2, -2` |
| 求导 | `diff(x^3,x)`、`diff(sin(x),x)` | `3*x^2`、`cos(x)` |
| 积分（多项式） | `integrate(x^2,x)`、`integrate(x^2,x,0,1)` | `x^3*1/3`、`1/3` |
| 求和 / 求积 | `∑(i=1,10,i)` | `55` |
| 数值 | `N(pi,12)` | `3.14186265386` |

Unicode 归一化管线（`√ ∛ ∜ ⁿ ₙ ∑ ∏ ∫ ° ≤ ≠ ∞`、上标下标、紧凑求和界）完整移植自 Python 版，输入方式一致。

### 已知限制 / Known Issues

**明确不支持的函数（会报 `not supported` 错误，不再静默回显输入）：**
`expand()`、`factor()`、`simplify()`、`limit()`、`series()`、`latex()`、`apart()`、`cancel()`、`collect()`、`trigsimp()`。

**其它限制：**

- 不定积分只支持多项式/幂函数；三角函数等通用积分见 SymEngine 版。
- `solve()` 只支持一次/二次（三次及以上报 `not supported`，不会静默给错答案）。
- 幂运算遵循数学约定：`-2^2` = -4（与 Python/SymPy 一致），需要 `(-2)^2` 才得 4。
- 符号化简很有限（常数折叠、合并 `*1`/`+0`），`x + x`、`2*x + 3*x`、`sin²+cos²` 这类合并/恒等式**未实现**。
- 矩阵、集合、不等式求解集、复数运算未实现。
- 有理数用 `long long` 分子分母，超出 64 位会明确报 `integer overflow`（不再静默输出错误值）；阶乘仅支持整数 0–20（`20!` 可精确，超过 20 报 `too large`）。本版**不提供 `gamma()`**，因此 `0.5!`、`(-0.5)!`、`gamma(...)` 均不支持；Python 版的 gamma 扩展属于 SymPy 任意精度定位差异，不是功能对等。
- 数字字面量先做范围检查（|x| > 1e308 报 `number out of range`），乘/幂运算溢出也明确报错而不卡死（如 `1e308*10`）；浮点结果最多 15 位有效数字。
- 定义域与符号常数：`sin(pi)`/`tan(pi)` → `0`，`cos(pi)` → `-1`（消除浮点残差）；`log(0)`、`log(-1)`、`asin(2)`、`acos(2)` 明确报错，不再回显原式。
- `solve` 的目标变量必须出现在方程中（如 `solve(x^2=4,y)` 报 `symbol y does not appear in the equation`）；`%` 仅支持二元取模，`50%` 给出明确错误。
- **输出无歧义**：有理指数一定加括号（`x^(3/2)` 而非 `x^3/2`）；`1/(x^2)` 打印为 `(x^2)^-1`。这是硬性要求，测试里有断言。

### 回归测试

固化了 86 条「输入 → 期望输出」用例（含所有已修 bug），并禁止歧义输出模式：

```bash
g++ -std=c++11 -O2 advanced_mathematics.cpp -o advanced_mathematics
python tests/run_tests.py ./advanced_mathematics
# 86 passed, 0 failed
```

命令（`diff`/`integrate`/`solve` 等）只能出现在顶层；嵌在算式里会报明确错误，
不会静默回显。`solve(Eq(x,x),x)` 返回 `all real numbers (identity)`。
`N(...)` 超过 15 位有效数字会标注 `(approx)`。

## 二、SymEngine 版 `advanced_mathematics_symengine.cpp`（完整功能路线）

用 [SymEngine](https://github.com/symengine/symengine)（SymPy 内核的 C++ 移植）做符号计算内核，功能更接近 Python 原型：通用表达式解析、求导、方程求解、LaTeX 输出。

### 前置条件

SymEngine 在 Windows 上没有一键安装包，需要先装工具链。两种方式：

**方式 A：MSYS2（推荐）**

1. 安装 MSYS2：https://www.msys2.org/
2. 打开 MSYS2 UCRT64 终端，执行：
   ```bash
   pacman -Syu
   pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-gmp mingw-w64-ucrt-x86_64-ninja
   ```
3. 编译安装 SymEngine（最小依赖，去掉 GMP 之外的大依赖）：
   ```bash
   git clone https://github.com/symengine/symengine.git
   cd symengine && mkdir build && cd build
   cmake -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/ucrt64 ..
   ninja && ninja install
   ```

**方式 B：vcpkg**

```powershell
git clone https://github.com/microsoft/vcpkg
.\vcpkg\bootstrap-vcpkg.bat
.\vcpkg\vcpkg install symengine:x64-windows
```

### 编译

用 CMake（推荐，见 `CMakeLists.txt`）：

```bash
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=<vcpkg>/scripts/buildsystems/vcpkg.cmake
cmake --build build --config Release
```

或手工编译（按你的实际安装路径调整）：

```bash
g++ -std=c++17 -O2 advanced_mathematics_symengine.cpp \
    -I<include> -L<lib> -lsymengine -lgmpxx -lgmp \
    -o advanced_mathematics_symengine.exe
```

### 关于积分

SymEngine 核心库目前**没有通用符号积分函数**（[issue #1867](https://github.com/symengine/symengine/issues/1867)，至今未实现）。本版本提供：

- `integratePoly()`：多项式/幂函数的符号积分（C++ 内实现）。
- `integrateViaSymPy()`：通用积分的扩展钩子。如你需要完整积分，可在此处接入外部 SymPy（源码中有注释说明）。

你说"积分不是问题"，因此这里默认用多项式积分；如需接入通用积分器，按上面的钩子扩展即可。

## 三、与 Python 原型的关系

- 两个 C++ 版本都完整移植了 Python 版的 **Unicode 输入归一化**（这是原文件最有价值的语法设计）。
- C++ 版可作为 Python 版的"正式版"起点：Python 版继续当语法规范的可执行文档和测试参照物。
- README 中的 AI 生成声明同样适用于这两个 C++ 文件——它们是基于 Python 原型移植的，建议在生产/敏感场景使用前自行审查。
