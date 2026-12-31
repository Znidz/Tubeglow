/*
 * The browser version's fast path for the visuals' equations (part of Tubeglow, LGPL 2.1).
 *
 * projectM-Eval runs an equation by walking its tree, one call for each operation. Code that runs for every point of the grid,
 * a wave or a shape takes most of a frame that way. Here such code is written out as JavaScript once, which the browser turns
 * into machine code. The results are the interpreter's. Whatever this can't express returns 0, and the interpreter goes on.
 */
#include "CompileContext.h"
#include "MemoryBuffer.h"
#include "TreeFunctions.h"
#include <emscripten.h>
#include <stddef.h>

static int jit_on = 1;
EMSCRIPTEN_KEEPALIVE void tg_jit(int on) { jit_on = on; }
EMSCRIPTEN_KEEPALIVE double* tg_mem(projectm_eval_mem_buffer m, int i) { return prjm_eval_memory_allocate(m, i); }
EMSCRIPTEN_KEEPALIVE void tg_memcpy(projectm_eval_mem_buffer m, double d, double s, double n) { prjm_eval_memory_copy(m, &d, &s, &n); }
EMSCRIPTEN_KEEPALIVE void tg_memset(projectm_eval_mem_buffer m, double d, double v, double n) { prjm_eval_memory_set(m, &d, &v, &n); }
EMSCRIPTEN_KEEPALIVE double tg_rand(double max) {
    prjm_eval_exptreenode_t arg = { .func = prjm_eval_func_const, .value = max }, *args[] = { &arg, 0 };
    prjm_eval_exptreenode_t node = { .func = prjm_eval_func_rand, .args = args };
    double value = 0, *result = &value;
    prjm_eval_func_rand(&node, &result);
    return *result;
}

EM_JS(void, jit_start, (int count), { Module.jit = { f: [null], free: [], op: {}, bails: {}, made: 0, count }; });
EM_JS(void, jit_name, (void* func, const char* name), { const n = UTF8ToString(name); Module.jit.op[func] = Module.jit.op[func] || n.replace(/^_/, ''); });
EM_JS(void, jit_free, (int i), { Module.jit.f[i] = null; Module.jit.free.push(i); });
EM_JS(double, jit_call, (int i), {
    const E = Module.jit.env; if (E.H !== HEAPF64) { E.H = HEAPF64; E.U = HEAPU32; }
    return Module.jit.f[i]();
});
EM_JS(int, jit_make, (void* root, int oValue, int oUnion, int oArgs, int oList), {
    const J = Module.jit;
    if (!J.env) {
        const E = J.env = { H: HEAPF64, U: HEAPU32 }, eps = 1e-5, bits = new Uint32Array(2), dbl = new Float64Array(bits.buffer), MIN = -9223372036854775808;
        const again = () => { E.H = HEAPF64; E.U = HEAPU32; };
        const int = x => x > MIN && x < -MIN ? Math.trunc(x) : MIN;  // a cast to int64
        const small = x => x > -2147483649 && x < 2147483648;
        E.mem = (m, x) => {
            x += .0001;
            if (!(x > -1 && x < 8388608) || !m) return 0;
            const i = x | 0, b = E.U[(m >> 2) + (i >>> 16)];
            if (b) return b + ((i & 65535) << 3);
            const p = _tg_mem(m, i); again(); return p;
        };
        E.get = p => p ? E.H[p >> 3] : 0;
        E.put = (p, v) => { if (p) E.H[p >> 3] = v; return v; };
        E.memcpy = (m, d, s, n) => { _tg_memcpy(m, d, s, n); again(); return d; };
        E.memset = (m, d, v, n) => { _tg_memset(m, d, v, n); again(); return d; };
        E.int = int; E.rand = _tg_rand;
        E.div = (a, b) => Math.abs(b) < eps ? 0 : a / b;
        E.mod = (a, b) => { b = int(b); return b === 0 ? 0 : int(a) % b + 0; };
        E.or = (a, b) => small(a) && small(b) ? a | b : Number(BigInt(int(a)) | BigInt(int(b)));
        E.and = (a, b) => small(a) && small(b) ? a & b : Number(BigInt(int(a)) & BigInt(int(b)));
        E.pow = (a, b) => { if (Math.abs(a) < eps && b < 0) return 0; const r = Math.pow(a, b); return r === r ? r : 0; };
        E.sqr = a => a * a; E.sqrt = a => Math.sqrt(Math.abs(a));
        E.min = (a, b) => a < b ? a : b; E.max = (a, b) => a > b ? a : b;
        E.asin = a => a < -1 || a > 1 ? 0 : Math.asin(a); E.acos = a => a < -1 || a > 1 ? 0 : Math.acos(a);
        E.log = a => a <= 0 ? 0 : Math.log(a); E.log10 = a => a <= 0 ? 0 : Math.log10(a);
        E.sign = a => a === 0 ? 0 : a < 0 ? -1 : 1;
        E.sigmoid = (a, b) => { const t = 1 + Math.exp(-a * b); return Math.abs(t) > eps ? 1 / t : 0; };
        E.invsqrt = a => {
            dbl[0] = a;
            const lo = (bits[0] >>> 1 | bits[1] << 31) >>> 0, hi = bits[1] >>> 1;
            bits[0] = 0xc7b537a9 - lo; bits[1] = 0x5fe6eb50 - hi - (lo > 0xc7b537a9 ? 1 : 0);
            const y = dbl[0], r = y * (1.5 - a * .5 * y * y);
            return r === r ? r : 0;
        };
    }
    const bail = why => { throw new Error('jit: ' + why); };
    const node = p => {
        const u = HEAPU32, n = { op: J.op[u[p >> 2]] || bail('unknown'), at: p, u: u[p + oUnion >> 2], a: [] };
        n.value = HEAPF64[p + oValue >> 3];
        for (let q = u[p + oArgs >> 2]; q && u[q >> 2]; q += 4) n.a.push(node(u[q >> 2]));
        for (let q = u[p + oList >> 2]; q; q = u[q + 4 >> 2]) n.a.push(node(u[q >> 2]));
        return n;
    };
    const STORE = { set: 1, assign: 1, addop: 1, subop: 1, mulop: 1, divop: 1, modop: 1, orop: 1, andop: 1, powop: 1 };
    const VAR = '/*var*/', CONST = '/*const*/', LIST = '/*list*/';
    const has = (n, test) => test(n) || n.a.some(x => has(x, test));
    const grows = n => has(n, x => /^(g?mem|g?megabuf|memcpy|memset)$/.test(x.op));
    const changes = n => has(n, x => STORE[x.op] || /^mem(cpy|set)$/.test(x.op));
    // Does it give the interpreter a variable itself, read later, and not a value?
    const live = n => n.op === VAR || STORE[n.op] || /^(g?mem|g?megabuf|loop|while)$/.test(n.op) ||
        (n.op === 'if' && (live(n.a[1]) || live(n.a[2]))) || (/list|exec/.test(n.op) && live(n.a[n.a.length - 1]));
    let temps = 0; const names = []; const temp = () => { const t = 't' + temps++; names.push(t); return t; };
    const tree = node(root), H = grows(tree) ? 'E.H' : 'H';
    const load = addr => H + '[' + addr / 8 + ']';
    const store = (addr, n, v) => { if (!grows(n)) return '(' + load(addr) + '=' + v + ')'; const t = temp(); return '(' + t + '=' + v + ',' + load(addr) + '=' + t + ')'; };
    const FN = { div: 'E.div', mod: 'E.mod', pow: 'E.pow', '/*or*/': 'E.or', '/*and*/': 'E.and', min: 'E.min', max: 'E.max', atan2: 'Math.atan2', sigmoid: 'E.sigmoid',
        sin: 'Math.sin', cos: 'Math.cos', tan: 'Math.tan', atan: 'Math.atan', exp: 'Math.exp', abs: 'Math.abs', floor: 'Math.floor', ceil: 'Math.ceil',
        asin: 'E.asin', acos: 'E.acos', sqr: 'E.sqr', sqrt: 'E.sqrt', log: 'E.log', log10: 'E.log10', sign: 'E.sign', invsqrt: 'E.invsqrt', rand: 'E.rand' };
    const BIN = { add: '+', sub: '-', mul: '*' }, CMP = { below: '<', above: '>', beleq: '<=', aboeq: '>=' };
    const OPS = { addop: (a, b) => a + '+' + b, subop: (a, b) => a + '-' + b, mulop: (a, b) => a + '*' + b, divop: (a, b) => 'E.div(' + a + ',' + b + ')', modop: (a, b) => 'E.mod(' + a + ',' + b + ')',
        orop: (a, b) => 'E.or(' + a + ',' + b + ')', andop: (a, b) => 'E.and(' + a + ',' + b + ')', powop: (a, b) => 'E.pow(' + a + ',' + b + ')' };
    const isMem = n => /^(g?mem|g?megabuf)$/.test(n.op);
    const addr = n => 'E.mem(' + n.u + ',' + val(n.a[0]) + ')';
    const val = n => {
        const a = n.a, op = n.op;
        if (op === CONST) { const v = n.value; return v !== v ? 'NaN' : Object.is(v, -0) ? '(-0)' : v === Infinity ? 'Infinity' : v < 0 ? '(' + (v === -Infinity ? '-Infinity' : v) + ')' : '' + v; }
        if (op === VAR) return load(n.u);
        if (op === LIST || op === 'exec2' || op === 'exec3') return '(' + a.map(val).join() + ')';
        if (op === 'if') return '(' + val(a[0]) + '!==0?' + val(a[1]) + ':' + val(a[2]) + ')';
        if (isMem(n)) return 'E.get(' + addr(n) + ')';
        if (STORE[op]) {
            const plain = op === 'set' || op === 'assign', to = a[0];
            if (to.op === VAR) {
                if (plain) return store(to.u, a[1], val(a[1]));
                if (!changes(a[1]) && !grows(a[1])) return '(' + load(to.u) + '=' + OPS[op](load(to.u), val(a[1])) + ')';
                const t = temp(); return '(' + t + '=' + val(a[1]) + ',' + load(to.u) + '=' + OPS[op](load(to.u), t) + ')';
            }
            if (!isMem(to)) bail('assignment to ' + to.op);
            const p = temp(), t = temp(), begin = '(' + p + '=' + addr(to) + ',' + t + '=' + val(a[1]) + ',E.put(' + p + ',';
            return begin + (plain ? t : OPS[op]('E.get(' + p + ')', t)) + '))';
        }
        if (op === 'and' || op === 'or') {
            const yes = x => 'Math.abs(' + val(x) + ')';
            return op === 'and' ? '(' + yes(a[0]) + '>1e-5&&' + yes(a[1]) + '>1e-5?1:0)' : '(!(' + yes(a[0]) + '<1e-5)||' + yes(a[1]) + '>1e-5?1:0)';
        }
        if (a.length > 1 && live(a[0]) && a.slice(1).some(changes) || a.length > 2 && live(a[1]) && changes(a[2])) bail('order in ' + op);
        const v = a.map(val);
        if (BIN[op]) return '(' + v[0] + BIN[op] + v[1] + ')';
        if (CMP[op]) return '(' + v[0] + CMP[op] + v[1] + '?1:0)';
        if (FN[op]) return FN[op] + '(' + v + ')';
        if (op === 'equal') return '(Math.abs(' + v[0] + '-' + v[1] + ')<1e-5?1:0)';
        if (op === 'noteq') return '(Math.abs(' + v[0] + '-' + v[1] + ')>1e-5?1:0)';
        if (op === 'not' || op === 'bnot') return '(Math.abs(' + v[0] + ')<1e-5?1:0)';
        if (op === 'neg') return '(-' + v[0] + ')';
        if (op === 'band' || op === 'bor') { const s = temp(), t = temp(); return '(' + s + '=' + v[0] + ',' + t + '=' + v[1] + ',Math.abs(' + s + ')>1e-5' + (op === 'band' ? '&&' : '||') + 'Math.abs(' + t + ')>1e-5?1:0)'; }
        if (op === 'memcpy' || op === 'memset') return 'E.' + op + '(' + n.u + ',' + v + ')';
        return bail(op);
    };
    const run = n => {  // as a statement, whose value nobody uses
        const a = n.a;
        if (n.op === VAR || n.op === CONST) return '';
        if (n.op === LIST || n.op === 'exec2' || n.op === 'exec3') return a.map(run).join('');
        if (n.op === 'if') return 'if(' + val(a[0]) + '!==0){' + run(a[1]) + '}else{' + run(a[2]) + '}\n';
        if (n.op === 'loop') { const i = temp(); return 'for(' + i + '=Math.min(1048576,E.int(' + val(a[0]) + '));' + i + '>0;' + i + '--){' + run(a[1]) + '}\n'; }
        if (n.op === 'while') {
            if (has(a[0], x => x.op === 'if')) bail('if in while');
            const i = temp(), last = a[0].op === LIST || a[0].op === 'exec2' || a[0].op === 'exec3' ? a[0].a : [a[0]];
            return i + '=1048576;do{' + last.slice(0, -1).map(run).join('') + '}while(Math.abs(' + val(last[last.length - 1]) + ')>1e-5&&--' + i + ');\n';
        }
        return val(n) + ';\n';
    };
    try {
        const body = run(tree);
        const f = new Function('E', 'return function(){' + (H === 'H' ? 'const H=E.H;' : '') + (names.length ? 'let ' + names.map(n => n + '=0').join() + ';' : '') + '\n' + body + 'return 0}')(J.env);
        const i = J.free.pop() || J.f.length; J.f[i] = f; J.made++;
        return i;
    } catch (e) { J.bails[e.message] = (J.bails[e.message] || 0) + 1; return 0; }
});

int prjm_jit_make(prjm_eval_exptreenode_t* root)
{
    static int started;
    if (!jit_on || !root) return 0;
    if (!started) {
        prjm_eval_intrinsic_function_list list; uint32_t count;
        prjm_eval_intrinsic_functions(&list, &count);
        jit_start(count); started = 1;
        for (uint32_t i = 0; i < count; ++i) jit_name(list[i].func, list[i].name);
    }
    return jit_make(root, offsetof(prjm_eval_exptreenode_t, value), offsetof(prjm_eval_exptreenode_t, var),
                    offsetof(prjm_eval_exptreenode_t, args), offsetof(prjm_eval_exptreenode_t, list));
}
void prjm_jit_run(int i) { jit_call(i); }
void prjm_jit_free(int i) { jit_free(i); }
