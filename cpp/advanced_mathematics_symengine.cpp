// =============================================================================
// Advanced Symbolic Mathematics Calculator - SymEngine edition
// =============================================================================
// 这是 C++ 正式版的“完整功能”路线：用 SymEngine 作为符号计算内核。
// SymEngine 是 SymPy 内核的 C++ 移植，提供表达式解析 (parse)、求导 (diff)、
// 方程求解 (solve) 和 LaTeX 输出 (latex)，功能比自包含版 (advanced_mathematics.cpp)
// 更接近 Python 原型。
//
// 关于积分：SymEngine 核心库目前没有通用符号积分函数（见 SymEngine issue #1597）。
// 本文件用两种办法处理：
//   1) 多项式/幂函数：C++ 内直接实现逐项积分（integrate_poly）。
//   2) 通用积分：留出 integrate_via_sympy() 钩子——调用外部 Python/SymPy
//      计算再把结果字符串 parse 回 SymEngine（可选，需本机装 SymPy）。
//
// 构建（需先安装 SymEngine，见同目录 README.md 的“SymEngine 版构建”一节）：
//   g++ -std=c++11 -O2 advanced_mathematics_symengine.cpp \
//       -I<symengine include> -L<symengine lib> -lsymengine -lgmpxx -lgmp \
//       -o advanced_mathematics_symengine
// =============================================================================

#include <symengine/basic.h>
#include <symengine/symbol.h>
#include <symengine/integer.h>
#include <symengine/real_double.h>
#include <symengine/add.h>
#include <symengine/mul.h>
#include <symengine/pow.h>
#include <symengine/functions.h>
#include <symengine/constants.h>
#include <symengine/parser.h>
#include <symengine/printers.h>
#include <symengine/derivative.h>
#include <symengine/solve.h>
#include <symengine/sets.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace SymEngine;

// =============================================================================
// Unicode 归一化管线（与自包含版保持一致，移植自 Python 原型）
// =============================================================================
static const std::vector<std::pair<std::string, std::string> > SUPERSCRIPTS = {
    {"⁰","0"},{"¹","1"},{"²","2"},{"³","3"},{"⁴","4"},
    {"⁵","5"},{"⁶","6"},{"⁷","7"},{"⁸","8"},{"⁹","9"},
    {"⁺","+"},{"⁻","-"},{"⁽","("},{"⁾",")"},{"ⁿ","n"},{"ⁱ","i"}
};
static const std::vector<std::pair<std::string, std::string> > SUBSCRIPTS = {
    {"₀","0"},{"₁","1"},{"₂","2"},{"₃","3"},{"₄","4"},
    {"₅","5"},{"₆","6"},{"₇","7"},{"₈","8"},{"₉","9"},
    {"₊","+"},{"₋","-"},{"₌","="},{"₍","("},{"₎",")"},
    {"ₐ","a"},{"ₑ","e"},{"ₕ","h"},{"ᵢ","i"},{"ⱼ","j"},
    {"ₖ","k"},{"ₗ","l"},{"ₘ","m"},{"ₙ","n"},{"ₒ","o"},
    {"ₚ","p"},{"ᵣ","r"},{"ₛ","s"},{"ₜ","t"},{"ᵤ","u"},
    {"ᵥ","v"},{"ₓ","x"}
};
static const std::vector<std::pair<std::string, std::string> > SYMBOL_TRANSLATION = {
    {"−","-"},{"–","-"},{"—","-"},
    {"×","*"},{"✕","*"},{"✖","*"},{"⋅","*"},{"·","*"},
    {"÷","/"},{"≤","<="},{"≥",">="},{"≠","!="},
    {"【","("},{"】",")"},{"［","["},{"］","]"},
    {"，",","},{"＝","="},{"＋","+"},{"－","-"},{"∞","oo"}
};

static bool startsWith(const std::string &s, size_t pos, const std::string &p) {
    return pos + p.size() <= s.size() && s.compare(pos, p.size(), p) == 0;
}
static std::string trim(const std::string &s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace((unsigned char)s[a])) ++a;
    while (b > a && std::isspace((unsigned char)s[b - 1])) --b;
    return s.substr(a, b - a);
}
static std::string replaceAll(const std::string &s, const std::string &from, const std::string &to) {
    if (from.empty()) return s;
    std::string out; size_t pos = 0;
    while (true) {
        size_t p = s.find(from, pos);
        if (p == std::string::npos) { out += s.substr(pos); break; }
        out += s.substr(pos, p - pos) + to; pos = p + from.size();
    }
    return out;
}
static size_t matchingParenthesis(const std::string &s, size_t start) {
    int d = 0;
    for (size_t i = start; i < s.size(); ++i) {
        if (s[i] == '(') ++d;
        else if (s[i] == ')') { --d; if (d == 0) return i; }
    }
    throw std::runtime_error("Unmatched parentheses");
}
static std::vector<std::string> splitTopLevel(const std::string &s, char delim = ',') {
    std::vector<std::string> parts; int p=0,b=0,c=0; size_t start=0;
    for (size_t i=0;i<s.size();++i) {
        char ch=s[i];
        if(ch=='(')++p; else if(ch==')')--p;
        else if(ch=='[')++b; else if(ch==']')--b;
        else if(ch=='{')++c; else if(ch=='}')--c;
        else if(ch==delim && p==0 && b==0 && c==0) { parts.push_back(s.substr(start,i-start)); start=i+1; }
    }
    parts.push_back(s.substr(start)); return parts;
}
static std::string lookup(const std::vector<std::pair<std::string,std::string> > &t, const std::string &k) {
    for (size_t i=0;i<t.size();++i) if (t[i].first==k) return t[i].second; return "";
}
static std::string replaceCompactBounds(const std::string &expr) {
    std::string out; size_t i=0;
    while (i<expr.size()) {
        bool sum=startsWith(expr,i,u8"∑"), prod=startsWith(expr,i,u8"∏");
        if(!sum&&!prod){out+=expr[i];++i;continue;}
        out += sum?u8"∑":u8"∏"; i+=strlen(u8"∑");
        std::string lo,hi;
        for(;;){bool f=false;std::string ch;
            for(size_t k=0;k<SUBSCRIPTS.size();++k) if(startsWith(expr,i,SUBSCRIPTS[k].first)){ch=SUBSCRIPTS[k].first;f=true;break;}
            if(!f)break; lo+=lookup(SUBSCRIPTS,ch); i+=ch.size();}
        for(;;){bool f=false;std::string ch;
            for(size_t k=0;k<SUPERSCRIPTS.size();++k) if(startsWith(expr,i,SUPERSCRIPTS[k].first)){ch=SUPERSCRIPTS[k].first;f=true;break;}
            if(!f)break; hi+=lookup(SUPERSCRIPTS,ch); i+=ch.size();}
        if(!lo.empty()&&!hi.empty()) out+="_("+lo+")^("+hi+")"; else out+=lo+hi;
    }
    return out;
}
static std::string convertSuperscripts(const std::string &expr) {
    std::string out; size_t i=0;
    while(i<expr.size()){
        bool f=false;std::string ch;
        for(size_t k=0;k<SUPERSCRIPTS.size();++k) if(startsWith(expr,i,SUPERSCRIPTS[k].first)){ch=SUPERSCRIPTS[k].first;f=true;break;}
        if(!f){out+=expr[i];++i;continue;}
        std::string ex;
        for(;;){f=false;ch="";
            for(size_t k=0;k<SUPERSCRIPTS.size();++k) if(startsWith(expr,i,SUPERSCRIPTS[k].first)){ch=SUPERSCRIPTS[k].first;f=true;break;}
            if(!f)break; ex+=lookup(SUPERSCRIPTS,ch); i+=ch.size();}
        out+="^("+ex+")";
    }
    return out;
}
static bool isWordChar(unsigned char c){return std::isalnum(c)||c=='_'||c>=0x80;}
static std::string convertSubscripts(const std::string &expr) {
    std::string out; size_t i=0;
    while(i<expr.size()){
        if(i>0&&isWordChar((unsigned char)expr[i-1])){
            std::string suf;size_t j=i;
            for(;;){bool f=false;std::string ch;
                for(size_t k=0;k<SUBSCRIPTS.size();++k) if(startsWith(expr,j,SUBSCRIPTS[k].first)){ch=SUBSCRIPTS[k].first;f=true;break;}
                if(!f)break; suf+=lookup(SUBSCRIPTS,ch); j+=ch.size();}
            if(!suf.empty()){out+="_"+suf;i=j;continue;}
        }
        out+=expr[i];++i;
    }
    return out;
}
static size_t expressionTailEnd(const std::string &e,size_t start){
    int p=0,b=0,c=0;
    for(size_t i=start;i<e.size();++i){char ch=e[i];
        if(ch=='(')++p; else if(ch==')'){if(p==0)return i;--p;}
        else if(ch=='[')++b; else if(ch==']'){if(b==0)return i;--b;}
        else if(ch=='{')++c; else if(ch=='}'){if(c==0)return i;--c;}
        else if(ch==','&&p==0&&b==0&&c==0)return i;}
    return e.size();
}
static std::string replaceRoots(const std::string &input){
    std::string expr=input;
    while(true){
        size_t pos=std::string::npos;std::string sym;
        const char* roots[]={u8"√",u8"∛",u8"∜"};
        for(int r=0;r<3;++r){size_t p=expr.rfind(roots[r]);
            if(p!=std::string::npos&&(pos==std::string::npos||p>pos)){pos=p;sym=roots[r];}}
        if(pos==std::string::npos)return expr;
        int deg=(sym==u8"√")?2:(sym==u8"∛")?3:4;
        size_t st=pos+sym.size(); while(st<expr.size()&&std::isspace((unsigned char)expr[st]))++st;
        if(st>=expr.size())throw std::runtime_error("root symbol must be followed by an expression");
        size_t end;
        if(expr[st]=='(')end=matchingParenthesis(expr,st)+1;
        else{
            size_t i=st;
            if(i<expr.size()&&(expr[i]=='+'||expr[i]=='-'))++i;
            if(std::isdigit((unsigned char)expr[i])||expr[i]=='.'){while(i<expr.size()&&(std::isdigit((unsigned char)expr[i])||expr[i]=='.'))++i;}
            else{while(i<expr.size()&&isWordChar((unsigned char)expr[i]))++i;
                 if(i<expr.size()&&expr[i]=='(')i=matchingParenthesis(expr,i)+1;}
            if(startsWith(expr,i,"^("))i=matchingParenthesis(expr,i+1)+1;
            else if(i<expr.size()&&expr[i]=='^'){++i;while(i<expr.size()&&isWordChar((unsigned char)expr[i]))++i;}
            end=i;
        }
        std::ostringstream rep;rep<<"root("<<expr.substr(st,end-st)<<","<<deg<<")";
        expr=expr.substr(0,pos)+rep.str()+expr.substr(end);
    }
}
static std::string replaceAbsoluteValues(const std::string &input){
    std::string e=input;
    while(true){size_t l=e.find('|');if(l==std::string::npos)return e;size_t r=e.find('|',l+1);
        if(r==std::string::npos)return e;
        e=e.substr(0,l)+"Abs("+e.substr(l+1,r-l-1)+")"+e.substr(r+1);}
}
static std::string replaceDegrees(const std::string &input){
    std::string e=input;const char* deg=u8"°";
    while(true){size_t d=e.find(deg);if(d==std::string::npos)break;
        size_t st=d;
        if(d>0&&e[d-1]==')'){
            int dep=0;size_t i=d-1;
            for(;;--i){if(e[i]==')')++dep;else if(e[i]=='('){--dep;if(dep==0)break;}if(i==0)break;}
            st=i;
        }else{
            size_t i=d;while(i>0&&isWordChar((unsigned char)e[i-1]))--i;st=i;
        }
        e=e.substr(0,st)+"deg("+e.substr(st,d-st)+")"+e.substr(d+strlen(deg));}
    return e;
}
static std::string replaceSumsProducts(const std::string &input){
    std::string e=input;
    while(true){
        size_t sp=e.find(u8"∑"),pp=e.find(u8"∏");size_t pos=std::string::npos;
        if(sp!=std::string::npos)pos=sp;if(pp!=std::string::npos&&(pos==std::string::npos||pp<pos))pos=pp;
        if(pos==std::string::npos)return e;
        bool sum=startsWith(e,pos,u8"∑");std::string fn=sum?"summation":"product";
        size_t st=pos+strlen(u8"∑");while(st<e.size()&&std::isspace((unsigned char)e[st]))++st;
        std::vector<std::string> args;size_t end;std::string body;
        if(st<e.size()&&e[st]=='('){size_t cl=matchingParenthesis(e,st);
            args=splitTopLevel(e.substr(st+1,cl-st-1));if(args.size()!=3)throw std::runtime_error("sum(i=a,b,expr)");
            end=cl+1;body=args[2];
        }else{
            if(st>=e.size()||e[st]!='_')throw std::runtime_error("sum_(a)^(b) expr");
            size_t ls=st+1;while(ls<e.size()&&std::isspace((unsigned char)e[ls]))++ls;
            size_t le=matchingParenthesis(e,ls);size_t ca=le+1;
            while(ca<e.size()&&std::isspace((unsigned char)e[ca]))++ca;
            size_t us=ca+1;while(us<e.size()&&std::isspace((unsigned char)e[us]))++us;
            size_t ue=matchingParenthesis(e,us);
            args.push_back(e.substr(ls+1,le-ls-1));args.push_back(e.substr(us+1,ue-us-1));
            size_t bs=ue+1;end=expressionTailEnd(e,bs);body=e.substr(bs,end-bs);
        }
        std::vector<std::string> b=splitTopLevel(args[0],'=');
        if(b.size()!=2)throw std::runtime_error("bound must be variable=lower");
        std::ostringstream rep;rep<<fn<<"("<<trim(body)<<",("<<trim(b[0])<<","<<trim(b[1])<<","<<trim(args[1])<<"))";
        e=e.substr(0,pos)+rep.str()+e.substr(end);
    }
}
static std::string replaceIntegrals(const std::string &input){
    std::string e=input;const char* sym=u8"∫";
    while(true){size_t pos=e.find(sym);if(pos==std::string::npos)return e;
        size_t st=pos+strlen(sym);while(st<e.size()&&std::isspace((unsigned char)e[st]))++st;
        if(st<e.size()&&e[st]=='('){e=e.substr(0,pos)+"integrate"+e.substr(st);continue;}
        std::string lo,hi;bool bounded=false;
        if(st<e.size()&&e[st]=='_'){
            size_t ls=st+1;size_t le=matchingParenthesis(e,ls);size_t ca=le+1;
            while(ca<e.size()&&std::isspace((unsigned char)e[ca]))++ca;
            size_t us=ca+1;size_t ue=matchingParenthesis(e,us);
            lo=e.substr(ls+1,le-ls-1);hi=e.substr(us+1,ue-us-1);st=ue+1;bounded=true;
        }
        size_t end=expressionTailEnd(e,st);std::string tail=e.substr(st,end-st);
        size_t dp=std::string::npos;
        for(size_t i=tail.size();i>=1;--i)if(tail[i-1]=='d'&&i<tail.size()&&isWordChar((unsigned char)tail[i])){dp=i-1;break;}
        if(dp==std::string::npos)throw std::runtime_error("integral needs differential like dx");
        std::string body=trim(tail.substr(0,dp));std::string var=tail.substr(dp+1);
        size_t vl=1;if(var.size()>1&&((unsigned char)var[1]&0xC0)==0x80){vl=2;if((unsigned char)var[1]&0x20)vl=3;}
        var=var.substr(0,vl);std::string suffix=trim(tail.substr(dp+1+vl));
        std::ostringstream rep;rep<<"integrate("<<body<<",("<<var;
        if(bounded)rep<<","<<lo<<","<<hi;rep<<"))";
        e=e.substr(0,pos)+rep.str()+suffix+e.substr(end);
    }
}
static int topLevelEq(const std::string &e){
    int p=0,b=0,c=0;
    for(size_t i=0;i<e.size();++i){char ch=e[i];
        if(ch=='(')++p;else if(ch==')')--p;else if(ch=='[')++b;else if(ch==']')--b;
        else if(ch=='{')++c;else if(ch=='}')--c;
        else if(ch=='='&&p==0&&b==0&&c==0){char pr=i?e[i-1]:0,nx=i+1<e.size()?e[i+1]:0;
            if(pr!='='&&pr!='!'&&pr!='<'&&pr!='>'&&nx!='=')return (int)i;}}
    return -1;
}
static std::string replaceEqualities(const std::string &e){
    std::vector<std::string> parts=splitTopLevel(e);
    if(parts.size()>1){std::string o;for(size_t i=0;i<parts.size();++i){if(i)o+=",";o+=replaceEqualities(parts[i]);}return o;}
    int eq=topLevelEq(e);
    if(eq>=0)return "Eq("+replaceEqualities(e.substr(0,eq))+","+replaceEqualities(e.substr(eq+1))+")";
    std::string o;size_t i=0;
    while(i<e.size()){if(e[i]!='('){o+=e[i];++i;continue;}
        size_t x=matchingParenthesis(e,i);o+="("+replaceEqualities(e.substr(i+1,x-i-1))+")";i=x+1;}
    return o;
}

static std::string normalize(std::string e){
    for(size_t i=0;i<e.size();){
        bool f=false;
        for(size_t k=0;k<SYMBOL_TRANSLATION.size();++k)
            if(startsWith(e,i,SYMBOL_TRANSLATION[k].first)){
                e.replace(i,SYMBOL_TRANSLATION[k].first.size(),SYMBOL_TRANSLATION[k].second);
                i+=SYMBOL_TRANSLATION[k].second.size();f=true;break;}
        if(!f)++i;
    }
    e=replaceAll(e,u8"∂(","diff(");
    e=replaceCompactBounds(e);
    e=convertSuperscripts(e);
    e=convertSubscripts(e);
    e=replaceSumsProducts(e);
    e=replaceIntegrals(e);
    e=replaceDegrees(e);
    e=replaceRoots(e);
    e=replaceAbsoluteValues(e);
    e=replaceEqualities(e);
    return e;
}

// =============================================================================
// SymEngine 符号计算
// =============================================================================

// SymEngine 不认识的函数名 -> SymEngine 可解析形式
static std::string adaptForSymEngine(std::string s) {
    s = replaceAll(s, "Abs(", "abs(");
    s = replaceAll(s, "ln(", "log(");
    s = replaceAll(s, "cbrt(", "root(");  // 需特殊处理，见下
    return s;
}

// 构造用于 parse 的常量表（SymEngine 内置 pi/E/I 等，这里补充别名）
static std::map<std::string, RCP<const Basic> > symConstants() {
    std::map<std::string, RCP<const Basic> > m;
    m["tau"] = mul(integer(2), pi);
    m["phi"] = goldenRatio;
    return m;
}

static RCP<const Basic> parseSym(const std::string &normalized) {
    std::string s = adaptForSymEngine(normalized);
    // cbrt(x) -> (x)^(1/3)
    size_t p;
    while ((p = s.find("cbrt(")) != std::string::npos) {
        size_t cl = matchingParenthesis(s, p + 5);
        s = s.substr(0, p) + "((" + s.substr(p + 5, cl - p - 5) + ")^(1/3))" + s.substr(cl + 1);
    }
    // SymEngine 的 root(x,n) 没有内建，转成 x^(1/n)
    while ((p = s.find("root(")) != std::string::npos) {
        size_t cl = matchingParenthesis(s, p + 5);
        std::vector<std::string> a = splitTopLevel(s.substr(p + 5, cl - p - 5));
        if (a.size() >= 2)
            s = s.substr(0, p) + "((" + a[0] + ")^(1/(" + a[1] + ")))" + s.substr(cl + 1);
        else break;
    }
    // deg(x) -> x*pi/180
    while ((p = s.find("deg(")) != std::string::npos) {
        size_t cl = matchingParenthesis(s, p + 4);
        s = s.substr(0, p) + "((" + s.substr(p + 4, cl - p - 4) + ")*pi/180)" + s.substr(cl + 1);
    }
    return parse(s, true, symConstants());
}

// 多项式积分：把表达式当 x 的多项式，用 SymEngine 的 diff 反推系数再积分
// 仅支持形如 sum(c_k * x^k)，用有限差分求系数
static RCP<const Basic> integratePoly(const RCP<const Basic> &expr, const RCP<const Symbol> &x) {
    RCP<const Basic> result = integer(0);
    // 通过反复 diff 在 x=0 处取值得到泰勒系数（对多项式精确）
    RCP<const Basic> d = expr;
    for (int k = 0; k <= 12; ++k) {
        RCP<const Basic> at0 = d->subs({{x, integer(0)}});
        // 取 at0 的数值
        double coeff = 0;
        if (is_a_Number(*at0)) coeff = at0->as_realDouble()->as_double();
        else {
            // 尝试 eval_double
            auto nd = dynamic_cast<const Number *>(at0.get());
            if (nd) coeff = nd->as_double();
        }
        double fact = 1; for (int i = 2; i <= k; ++i) fact *= i;
        double a = coeff / fact;
        if (std::fabs(a) > 1e-12)
            result = add(result, mul(real_double(a / (k + 1)), pow(x, integer(k + 1))));
        d = diff(d, x);
        if (is_a_Number(*d) && d->as_realDouble()->as_double() == 0.0) break;
    }
    return result;
}

// 通用积分钩子：调用外部 SymPy（可选）。返回空字符串表示不可用。
// 用法：system("python -c \"...\" > /tmp/out.txt")，再把结果读回 parse。
static std::string integrateViaSymPy(const std::string &exprStr, const std::string &var) {
    // 说明：这是可选扩展点。若本机装了 SymPy，可在此实现子进程调用；
    // 默认返回空串，由调用方回退到 integratePoly。
    (void)exprStr; (void)var;
    return "";
}

// 求值一条命令
static std::string evaluate(const std::string &normalized) {
    try {
        // 命令：diff(expr, var[, n])
        size_t dp = normalized.find("diff(");
        if (dp == 0 && normalized.size() > dp + 5) {
            size_t cl = matchingParenthesis(normalized, dp + 4);
            std::vector<std::string> a = splitTopLevel(normalized.substr(dp + 5, cl - dp - 5));
            if (a.size() >= 2) {
                RCP<const Basic> e = parseSym(a[0]);
                RCP<const Symbol> x = symbol(trim(a[1]));
                int n = (a.size() >= 3) ? std::atoi(trim(a[2]).c_str()) : 1;
                RCP<const Basic> r = e;
                for (int i = 0; i < n; ++i) r = diff(r, x);
                return str(*r);
            }
        }
        // 命令：integrate(expr, var[, lo, hi])
        size_t ip = normalized.find("integrate(");
        if (ip == 0 && normalized.size() > ip + 10) {
            size_t cl = matchingParenthesis(normalized, ip + 9);
            std::vector<std::string> a = splitTopLevel(normalized.substr(ip + 10, cl - ip - 10));
            if (a.size() >= 2) {
                RCP<const Basic> e = parseSym(a[0]);
                RCP<const Symbol> x = symbol(trim(a[1]));
                RCP<const Basic> r = integratePoly(e, x);
                if (a.size() >= 4) {
                    RCP<const Basic> lo = parseSym(a[2]), hi = parseSym(a[3]);
                    r = sub(r->subs({{x, hi}}), r->subs({{x, lo}}));
                }
                return str(*r);
            }
        }
        // 命令：solve(Eq(lhs,rhs), var)
        size_t sp = normalized.find("solve(");
        if (sp == 0 && normalized.size() > sp + 6) {
            size_t cl = matchingParenthesis(normalized, sp + 5);
            std::vector<std::string> a = splitTopLevel(normalized.substr(sp + 6, cl - sp - 6));
            if (a.size() >= 2 && startsWith(a[0], "Eq(")) {
                size_t eqcl = matchingParenthesis(a[0], 2);
                std::vector<std::string> eqa = splitTopLevel(a[0].substr(3, eqcl - 3));
                if (eqa.size() == 2) {
                    RCP<const Basic> f = sub(parseSym(eqa[0]), parseSym(eqa[1]));
                    RCP<const Symbol> x = symbol(trim(a[1]));
                    RCP<const Basic> sol = solve(f, x);
                    return str(*sol);
                }
            }
        }
        // 命令：latex(expr)
        size_t lp = normalized.find("latex(");
        if (lp == 0 && normalized.size() > lp + 6) {
            size_t cl = matchingParenthesis(normalized, lp + 5);
            RCP<const Basic> e = parseSym(normalized.substr(lp + 6, cl - lp - 6));
            return latex(*e);
        }
        // 普通表达式
        RCP<const Basic> e = parseSym(normalized);
        return str(*e);
    } catch (const std::exception &ex) {
        return std::string("Error: ") + ex.what();
    }
}

static const char *TIPS =
    "Advanced Symbolic Mathematics Calculator (SymEngine edition)\n"
    "============================================================\n"
    "Unicode math input -> symbolic expression, powered by SymEngine.\n"
    "  Arithmetic:  + - * / ^ **      Roots: sqrt, root, √ ∛ ∜\n"
    "  Calculus:    diff(f,x) integrate(f,x) solve(Eq(..),x)\n"
    "  Output:      latex(expr)\n"
    "  Commands:    help / examples / quit\n";

int main() {
    std::cout << TIPS << std::endl;
    while (true) {
        std::cout << "Enter an expression: ";
        std::string line;
        if (!std::getline(std::cin, line)) { std::cout << "\nGoodbye!" << std::endl; break; }
        std::string expr = trim(line);
        if (expr.empty()) continue;
        if (expr == "quit" || expr == "exit" || expr == "q" || expr == u8"退出") { std::cout << "Goodbye!" << std::endl; break; }
        if (expr == "help" || expr == "?" || expr == u8"帮助") { std::cout << TIPS << std::endl; continue; }
        try {
            std::cout << evaluate(normalize(expr)) << std::endl;
        } catch (const std::exception &ex) {
            std::cout << "Error: " << ex.what() << std::endl;
        }
    }
    return 0;
}
