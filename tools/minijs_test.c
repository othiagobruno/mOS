/*
 * Teste de host do interpretador de JavaScript da Distribution (userland/pkg/minijs.c).
 *   cc -std=gnu11 -O1 -g -fsanitize=address,undefined -Wall -Wextra -Wno-unused-function tools/minijs_test.c -o /tmp/minijs_test -lm
 *   /tmp/minijs_test
 * Cada caso roda um script e confere o resultado de uma expressão, como o installer faz com os
 * <script>, o installation-check e os atributos das escolhas.
 */
#include "../userland/pkg/minijs.c"

static int ok, fails;
static void caso(const char *script, const char *expr, const char *want) {
    js *J = js_new();
    char got[512];
    if (script && js_run(J, script, strlen(script)) < 0) snprintf(got, sizeof got, "ERRO: %s", J->err);
    else {
        jv v;
        if (js_eval(J, expr, &v) < 0) snprintf(got, sizeof got, "ERRO: %s", J->err);
        else snprintf(got, sizeof got, "%s", jtostr(J, v));
    }
    int good = want[0] == '!' ? !strncmp(got, want + 1, strlen(want + 1)) : !strcmp(got, want);
    if (good) ok++;
    else { fails++; printf("FALHA: %s\n  script: %s\n  esperado: %s\n  obtido:   %s\n", expr, script ? script : "", want, got); }
    js_free(J);
}

int main(void) {
    caso(0, "1 + 2 * 3", "7");
    caso(0, "(1 + 2) * 3", "9");
    caso(0, "'a' + 1 + 2", "a12");
    caso(0, "1 + 2 + 'a'", "3a");
    caso(0, "10 / 4", "2.5");
    caso(0, "7 % 3", "1");
    caso(0, "-'5' + 2", "-3");
    caso(0, "'10' == 10", "true");
    caso(0, "'10' === 10", "false");
    caso(0, "null == undefined", "true");
    caso(0, "null === undefined", "false");
    caso(0, "'abc' < 'abd'", "true");
    caso(0, "'2' < '10'", "false");
    caso(0, "2 < '10'", "true");
    caso(0, "!0 && !''", "true");
    caso(0, "0 || 'x'", "x");
    caso(0, "1 && 'y'", "y");
    caso(0, "true ? 'a' : 'b'", "a");
    caso(0, "false ? 'a' : 'b'", "b");
    caso(0, "typeof x", "undefined");
    caso(0, "typeof 'a'", "string");
    caso(0, "typeof {}", "object");
    caso(0, "typeof null", "object");
    caso(0, "typeof function(){}", "function");
    caso(0, "x", "!ERRO: ReferenceError");
    caso(0, "undefined.x", "!ERRO: TypeError");
    caso(0, "0.1 + 0.2", "0.30000000000000004");
    caso(0, "1/0", "Infinity");
    caso(0, "parseInt('42px')", "42");
    caso(0, "parseInt('0x1A')", "26");
    caso(0, "parseInt('z')", "NaN");
    caso(0, "parseFloat('3.5e1')", "35");
    caso(0, "'14.7.6'.split('.')[1]", "7");
    caso(0, "'14.7.6'.split('.').length", "3");
    caso(0, "'Hello'.toLowerCase() + 'x'.toUpperCase()", "helloX");
    caso(0, "'abcdef'.substring(4, 1)", "bcd");
    caso(0, "'abcdef'.substr(-2)", "ef");
    caso(0, "'abcdef'.slice(1, -1)", "bcde");
    caso(0, "'abc'.indexOf('c')", "2");
    caso(0, "'abc'.indexOf('z')", "-1");
    caso(0, "'  pad '.trim()", "pad");
    caso(0, "'x86_64,arm64'.indexOf('arm64') != -1", "true");
    caso(0, "[1, 2, 3].join('-')", "1-2-3");
    caso(0, "[1, 2, 3].indexOf(2)", "1");
    caso(0, "[1, [2, 3]] + ''", "1,2,3");
    caso(0, "({a: 1, 'b c': 2})['b c']", "2");
    caso(0, "Math.max(1, 5, 3) + Math.floor(2.7)", "7");
    caso(0, "(255).toString(16)", "ff");
    caso(0, "(3.14159).toFixed(2)", "3.14");
    caso(0, "Object.keys({a: 1, b: 2}).join()", "a,b");
    /* funções, escopo, closures, hoisting */
    caso("function f(a, b) { return a * b; }", "f(6, 7)", "42");
    caso("var r = g(); function g() { return 'hoist'; }", "r", "hoist");
    caso("function mk(n) { return function(x) { return x + n; }; } var add5 = mk(5);", "add5(10)", "15");
    caso("function fat(n) { return n <= 1 ? 1 : n * fat(n - 1); }", "fat(10)", "3628800");
    caso("var c = 0; function inc() { c++; } inc(); inc();", "c", "2");
    caso("function f() { return arguments.length; }", "f(1, 2, 3)", "3");
    caso("function f() { if (true) { return 1; } return 2; }", "f()", "1");
    caso("function f() { return\n 5; }", "typeof f()", "undefined");
    caso("function f(x) { if (x) return 'sim'; else return 'não'; }", "f(0) + f(1)", "nãosim");
    caso("function loop() { while (true) {} }", "loop()", "!ERRO: RangeError");
    caso("function rec() { return rec(); }", "rec()", "!ERRO: RangeError");
    /* laços */
    caso("var s = 0; for (var i = 0; i < 10; i++) { if (i == 5) continue; if (i == 8) break; s += i; }", "s", "23");
    caso("var s = ''; var o = {x: 1, y: 2}; for (var k in o) s += k + o[k];", "s", "x1y2");
    caso("var s = 0; var a = [3, 4]; for (var i in a) s += a[i];", "s", "7");
    caso("var n = 0; do { n++; } while (n < 3);", "n", "3");
    caso("var n = 0; while (n < 100) n += 7;", "n", "105");
    /* switch */
    caso("function f(x) { switch (x) { case 1: return 'um'; case 'dois': return 2; default: return 'outro'; } }", "f(1) + f('dois') + f(9)", "um2outro");
    caso("var s = ''; switch (2) { case 1: s += 'a'; case 2: s += 'b'; case 3: s += 'c'; break; case 4: s += 'd'; }", "s", "bc");
    caso("var s = ''; switch (9) { default: s += 'd'; case 1: s += 'a'; }", "s", "da");
    /* exceções */
    caso("var r; try { throw 'oops'; } catch (e) { r = 'pegou ' + e; }", "r", "pegou oops");
    caso("var r = ''; try { r += 'a'; } finally { r += 'f'; }", "r", "af");
    caso("var r; try { undefined.x; } catch (e) { r = String(e).indexOf('TypeError') == 0 && e instanceof TypeError; }", "r", "true");
    caso("function f() { try { return 'try'; } finally { x = 1; } } var x = 0; var r = f();", "r + x", "try1");
    caso("throw 'fora';", "1", "!ERRO: exceção: fora");
    caso("var x = ;", "1", "!ERRO: SyntaxError");
    caso("var r = 'ok'; try { eval(1) } catch (e) { r = 'pegou'; }", "r", "pegou");
    caso("var s = 'sem fim", "1", "!ERRO: SyntaxError: string sem fim");
    /* atribuição em membros, objetos aninhados e arrays */
    caso("var my = {result: {}}; my.result.message = 'm'; my.result.type = 'Fatal';", "my.result.type + my.result.message", "Fatalm");
    caso("var a = []; a[2] = 'x'; a.push('y');", "a.length + a.join('|')", "4||x|y");
    caso("var o = {n: 1}; o.n += 2; o['n'] *= 3;", "o.n", "9");
    caso("var a = [1,2,3]; a.length = 1;", "a.join()", "1");
    caso("var o = {a: 1}; delete o.a;", "typeof o.a", "undefined");
    caso("var o = {f: function() { return this.v; }, v: 7};", "o.f()", "7");
    caso("var x = 5; var y = x++ + ++x;", "x + ',' + y", "7,12");
    caso("var s = 'a'; s += 1;", "s", "a1");
    caso("// comentário\n/* bloco */ var v = 1 /* meio */ + 1;", "v", "2");
    caso("var v = '\\u00e9\\x41\\n'.length;", "v", "4");
    caso("var a = 1, b = 2, c;", "a + b + typeof c", "3undefined");
    caso(0, "'a' in {a: 1}", "true");
    caso(0, "1 << 4 | 1", "17");
    /* regex, new, arrow functions e template strings; os esperados vieram do jsc do macOS (JavaScriptCore) */
    caso(0, "/^1[0-4]\\./.test('14.7.6')", "true");
    caso(0, "/^1[0-4]\\./.test('15.0')", "false");
    caso(0, "/(\\d+)\\.(\\d+)/.exec('macOS 14.7.6')[2]", "7");
    caso(0, "/(\\d+)\\.(\\d+)/.exec('macOS 14.7.6').index", "6");
    caso(0, "'14.7.6'.match(/\\d+/g).join('|')", "14|7|6");
    caso(0, "'abc'.match(/x/)", "null");
    caso(0, "'Hello World'.replace(/o/g, '0')", "Hell0 W0rld");
    caso(0, "'Hello World'.replace(/(\\w+) (\\w+)/, '$2 $1')", "World Hello");
    caso(0, "'a-b_c'.replace(/[-_]/g, function(m) { return m == '-' ? '+' : '='; })", "a+b=c");
    caso(0, "'aaa'.replace(/a*?/g, 'x')", "xaxaxax");
    caso(0, "'abc'.replace(/(?:)/g, '-')", "-a-b-c-");
    caso(0, "'x'.replace('x', '[$&]')", "[x]");
    caso(0, "'a1b2c3'.split(/\\d/).join(',')", "a,b,c,");
    caso(0, "'a1b2c3'.split(/(\\d)/).join(',')", "a,1,b,2,c,3,");
    caso(0, "'abc'.split(/(?:)/).length", "3");
    caso(0, "''.split(/,/).length", "1");
    caso(0, "'a,b,,c'.split(',', 2).join('|')", "a|b");
    caso(0, "'one two'.search(/two/)", "4");
    caso(0, "/HELLO/i.test('hello')", "true");
    caso(0, "/^b/m.test('a\\nb')", "true");
    caso(0, "/^b/.test('a\\nb')", "false");
    caso(0, "/a.c/s.test('a\\nc') + ',' + /a.c/.test('a\\nc')", "true,false");
    caso(0, "/(a)|(b)/.exec('b')[1] === undefined", "true");
    caso(0, "/(?<maj>\\d+)\\.(?<min>\\d+)/.exec('v10.15').groups.min", "15");
    caso(0, "'10.15'.replace(/(?<a>\\d+)\\.(?<b>\\d+)/, '$<b>.$<a>')", "15.10");
    caso(0, "/(a+)b\\1/.test('aabaa')", "true");
    caso(0, "/\\bfoo\\b/.test('a foo b') + ',' + /\\bfoo\\b/.test('afoob')", "true,false");
    caso(0, "/x(?=y)/.exec('xyz')[0] + /x(?!y)/.test('xy')", "xfalse");
    caso(0, "/^\\d{2,3}$/.test('123') + ',' + /^\\d{2,3}$/.test('1234')", "true,false");
    caso(0, "/[^a-c]+/.exec('abcdef')[0]", "def");
    caso(0, "/[\\d.]+/.exec('v1.2.3-beta')[0]", "1.2.3");
    caso(0, "/a{2}/.test('aa') && !/a{3}/.test('aa')", "true");
    caso(0, "String(/a\\/b/g)", "/a\\/b/g");
    caso(0, "new RegExp('^com\\\\.apple\\\\.', 'i').test('COM.apple.pkg')", "true");
    caso(0, "RegExp('b+').exec('abbbc')[0]", "bbb");
    caso(0, "new RegExp(/x/g).global", "true");
    caso("var re = /o/g; var n = 0; while (re.exec('foo boo')) n++;", "n + ',' + re.lastIndex", "4,0");
    caso(0, "/(\\d+)-(\\d+)/.exec('10-20').length", "3");
    caso(0, "/(a|ab)(c|bcd)(d*)/.exec('abcd').join('|')", "abcd|a|bcd|");
    caso(0, "/^(?:[a-z0-9-]+\\.)+[a-z]{2,}$/.test('www.example.com')", "true");
    caso(0, "'aBc'.replace(/b/i, '$`$\\'')", "aacc");
    caso(0, "'$5'.replace(/\\$(\\d)/, '$$$1!')", "$5!");
    caso(0, "'x-y-z'.replaceAll('-', '+')", "x+y+z");
    caso(0, "'x-y-z'.replaceAll(/-/g, '')", "xyz");
    caso("var r; try { 'x'.replaceAll(/-/, ''); } catch (e) { r = e instanceof TypeError; }", "r", "true");
    caso("var r; try { new RegExp('('); } catch (e) { r = e instanceof SyntaxError; }", "r", "true");
    caso(0, "/\\u0041\\x42/.test('AB')", "true");
    caso(0, "/[]/.test('a') + ',' + /[^]/.test('a')", "false,true");
    caso(0, "typeof /a/", "object");
    caso(0, "/a/ instanceof RegExp", "true");
    caso("function P(n) { this.n = n; } P.prototype.dobro = function() { return this.n * 2; }; var p = new P(21);", "p.dobro()", "42");
    caso("function P(n) { this.n = n; } var p = new P(1);", "(p instanceof P) + ',' + (p instanceof Array) + ',' + (p.constructor === P)", "true,false,true");
    caso("function F() { return {x: 9}; } var f = new F();", "f.x", "9");
    caso("function V(s) { this.s = s; } V.prototype.toString = function() { return 'V(' + this.s + ')'; };", "'' + new V('a')", "V(a)");
    caso(0, "new Array(3).length", "3");
    caso(0, "new Array(1, 2, 3).join('')", "123");
    caso(0, "Array(2).join('x')", "x");
    caso(0, "new Object() instanceof Object", "true");
    caso("var e = new Error('falhou');", "e.message + '|' + e.name + '|' + String(e)", "falhou|Error|Error: falhou");
    caso("var r; try { throw new TypeError('t'); } catch (e) { r = (e instanceof TypeError) + ',' + (e instanceof Error) + ',' + e.message; }", "r", "true,true,t");
    caso(0, "new Date(0).getTime()", "0");
    caso(0, "new Date(86400000 * 365).getUTCFullYear()", "1971");
    caso(0, "new Date('2024-03-05').toISOString()", "2024-03-05T00:00:00.000Z");
    caso(0, "typeof Date.now()", "number");
    caso(0, "new Date(2020, 0, 15).getMonth() + ',' + new Date(2020, 0, 15).getDate()", "0,15");
    caso(0, "new Date(1000) - new Date(0)", "1000");
    caso("function Base() {} Base.prototype.hi = function() { return 'oi'; }; function D() {} D.prototype = new Base(); var d = new D();", "d.hi() + (d instanceof Base)", "oitrue");
    caso("function S() { return Array.prototype === undefined; }", "typeof S", "function");
    caso(0, "(function(a, b) { return this.k + a + b; }).call({k: 1}, 2, 3)", "6");
    caso(0, "(function(a, b) { return this.k + a + b; }).apply({k: 1}, [2, 3])", "6");
    caso("var dobro = x => x * 2;", "dobro(21)", "42");
    caso("var soma = (a, b) => a + b;", "soma(2, 3)", "5");
    caso("var f = () => { var t = 0; for (var i = 1; i <= 4; i++) t += i; return t; };", "f()", "10");
    caso("var o = {v: 5, f: function() { var g = () => this.v; return g(); }};", "o.f()", "5");
    caso("var o = {v: 5, f: function() { return [1, 2].map(x => x * this.v).join(); }};", "o.f()", "5,10");
    caso(0, "[3, 1, 2].sort((a, b) => a - b).join()", "1,2,3");
    caso(0, "[1, 2, 3, 4].filter(x => x % 2 == 0).join()", "2,4");
    caso(0, "[1, 2, 3].reduce((a, b) => a + b, 10)", "16");
    caso(0, "[1, 2, 3].some(x => x > 2) + ',' + [1, 2, 3].every(x => x > 2)", "true,false");
    caso(0, "['b', 'a', 'c'].sort().join('')", "abc");
    caso(0, "[10, 9, 1].sort().join()", "1,10,9");
    caso(0, "[1, 2, 3].find(x => x > 1) + ',' + [1, 2, 3].findIndex(x => x > 5)", "2,-1");
    caso("var s = ''; [1, 2].forEach(function(x, i) { s += i + ':' + x + ';'; });", "s", "0:1;1:2;");
    caso("var a = [1, 2, 3, 4]; var r = a.splice(1, 2, 'x');", "a.join() + '|' + r.join()", "1,x,4|2,3");
    caso("var a = [2]; a.unshift(0, 1);", "a.join() + a.length", "0,1,23");
    caso(0, "[1, 2, 3].reverse().join()", "3,2,1");
    caso(0, "(x => y => x + y)(1)(2)", "3");
    caso("var mk = () => ({a: 1});", "mk().a", "1");
    caso("var v = '14.7'; var n = 3;", "`macOS ${v} (${n * 2} itens)`", "macOS 14.7 (6 itens)");
    caso(0, "`sem nada`", "sem nada");
    caso(0, "`${1}${2}`", "12");
    caso(0, "`a${`b${'c'}`}d`", "abcd");
    caso(0, "`obj ${ {a: 1}.a } fim`", "obj 1 fim");
    caso(0, "`linha1\\nlinha2`.split('\\n').length", "2");
    caso(0, "`${[1, 2]}`", "1,2");
    caso(0, "'ab'.repeat(3)", "ababab");
    caso(0, "'7'.padStart(3, '0') + '|' + 'x'.padEnd(3, '-')", "007|x--");
    caso(0, "'5' / 2", "2.5");
    caso(0, "10 / 2 / 5", "1");
    caso("var a = 8, b = 2, g = 2; var x = a / b / g;", "x", "2");
    printf("minijs: %d verificações, %d falha(s)\n", ok + fails, fails);
    return fails ? 1 : 0;
}
