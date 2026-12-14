/* mOS — CSSOM do motor web (implementação própria a partir da especificação CSS Object Model): document.styleSheets,
 * HTMLStyleElement/HTMLLinkElement.sheet, CSSStyleSheet (cssRules, insertRule, deleteRule, addRule, removeRule,
 * replace/replaceSync, disabled), CSSRuleList, StyleSheetList, MediaList e as regras CSSStyleRule, CSSMediaRule,
 * CSSSupportsRule, CSSContainerRule, CSSLayerBlockRule, CSSLayerStatementRule, CSSFontFaceRule, CSSKeyframesRule,
 * CSSKeyframeRule, CSSImportRule, CSSNamespaceRule, CSSPageRule e CSSStyleDeclaration (com acesso em camelCase).
 * O texto da folha é o modelo de verdade do layout: cada mudança reescreve o CSS da folha pelo nativo N.setText
 * (kernel/web/web_cssom.c), e o motor reestiliza. Embutido em web_cssom_js.h por tools/gen_stream_js.py;
 * avaliado na primeira vez que a página usa um destes nomes. */
(function (G, N) {
  'use strict';
  function domErr(msg, name) {
    if (typeof G.DOMException === 'function') { try { return new G.DOMException(msg, name); } catch (e) {} }
    var x = new Error(msg); x.name = name; return x;
  }
  function illegal() { throw new TypeError('Construtor ilegal'); }

  /* ---------------------------------------------------------------- análise do texto */
  /* pula comentário ou string em s[i]; devolve o índice depois dele (ou i) */
  function skipAtom(s, i) {
    var c = s.charCodeAt(i);
    if (c === 47 && s.charCodeAt(i + 1) === 42) { var e = s.indexOf('*/', i + 2); return e < 0 ? s.length : e + 2; }
    if (c === 34 || c === 39) {
      for (var j = i + 1; j < s.length; j++) {
        var d = s.charCodeAt(j);
        if (d === 92) { j++; continue; }
        if (d === c || d === 10) return j + 1;
      }
      return s.length;
    }
    return i;
  }
  function stripComments(s) {
    var o = '', i = 0;
    while (i < s.length) {
      var c = s.charCodeAt(i);
      if (c === 47 && s.charCodeAt(i + 1) === 42) { var e = s.indexOf('*/', i + 2); i = e < 0 ? s.length : e + 2; o += ' '; continue; }
      if (c === 34 || c === 39) { var j = skipAtom(s, i); o += s.slice(i, j); i = j; continue; }
      o += s[i++];
    }
    return o;
  }
  /* divide em regras de nível de cima: [{prelude, body|null}] (body null: regra de instrução terminada em ;) */
  function splitRules(s) {
    if (N.split) return N.split(s).map(function (p) { return { prelude: p[0], body: p[1] }; });
    s = stripComments(s);
    var out = [], i = 0, n = s.length;
    while (i < n) {
      while (i < n && /\s/.test(s[i])) i++;
      if (i >= n) break;
      if (s.slice(i, i + 4) === '<!--' ) { i += 4; continue; }
      if (s.slice(i, i + 3) === '-->') { i += 3; continue; }
      var st = i, depth = 0, pr = null, bs = -1;
      while (i < n) {
        var j = skipAtom(s, i);
        if (j !== i) { i = j; continue; }
        var ch = s[i];
        if (ch === '(' || ch === '[') depth++;
        else if (ch === ')' || ch === ']') depth--;
        else if (depth <= 0 && ch === ';' && s[st] === '@') { pr = s.slice(st, i); i++; break; }
        else if (depth <= 0 && ch === '{') { pr = s.slice(st, i); bs = ++i; break; }
        else if (depth <= 0 && ch === '}') { i++; st = i; continue; }   /* } solto: descarta */
        i++;
      }
      if (pr === null) break;   /* fim sem { nem ; */
      if (bs < 0) { out.push({ prelude: pr.trim(), body: null }); continue; }
      var lvl = 1;
      while (i < n && lvl) {
        var k = skipAtom(s, i);
        if (k !== i) { i = k; continue; }
        if (s[i] === '{') lvl++; else if (s[i] === '}') lvl--;
        i++;
      }
      out.push({ prelude: pr.trim(), body: s.slice(bs, lvl ? i : i - 1) });
    }
    return out;
  }
  var LEN_PROP = /^(margin|padding|inset|top|right|bottom|left|width|height|min-width|min-height|max-width|max-height|gap|row-gap|column-gap|text-indent|letter-spacing|word-spacing|outline-width|outline-offset|border(-top|-right|-bottom|-left)?-width|border(-top-left|-top-right|-bottom-left|-bottom-right)?-radius|flex-basis)$|^(margin|padding|inset)-/;
  function splitDecls(s) {
    var out = [], i = 0, st = 0, depth = 0;
    s = stripComments(s);
    function take(t) {
      var c = t.indexOf(':');
      if (c <= 0) return;
      var name = t.slice(0, c).trim(), v = t.slice(c + 1).trim(), imp = '';
      var m = /!\s*important\s*$/i.exec(v);
      if (m) { imp = 'important'; v = v.slice(0, m.index).trim(); }
      if (!/^(--)?[-A-Za-z_][-A-Za-z0-9_]*$/.test(name) && name.slice(0, 2) !== '--') return;
      if (name.slice(0, 2) !== '--') {
        name = name.toLowerCase();
        v = v.replace(/\s+/g, ' ');
        if (LEN_PROP.test(name)) v = v.replace(/(^|[\s,(])0(?=$|[\s,)])/g, '$10px');   /* comprimento 0 sem unidade: 0px, como o valor especificado do CSSOM */
        if (N.calcSpec && /calc\(/i.test(v)) v = N.calcSpec(v);   /* calc() simplificado (CSS Values 4, 10.12) */
      }
      out.push([name, v, imp]);
    }
    while (i < s.length) {
      var j = skipAtom(s, i);
      if (j !== i) { i = j; continue; }
      var ch = s[i];
      if (ch === '(' || ch === '[' || ch === '{') depth++;
      else if (ch === ')' || ch === ']' || ch === '}') depth--;
      else if (ch === ';' && depth <= 0) { take(s.slice(st, i)); st = i + 1; }
      i++;
    }
    take(s.slice(st));
    return out;
  }
  function normSel(s) { return s.replace(/\s+/g, ' ').replace(/\s*([>+~,])\s*/g, function (m, c) { return c === ',' ? ', ' : ' ' + c + ' '; }).trim(); }

  /* ---------------------------------------------------------------- CSSStyleDeclaration */
  function camelToKebab(k) {
    if (k === 'cssFloat') return 'float';
    if (/^webkit[A-Z]/.test(k)) k = '-' + k;
    return k.replace(/[A-Z]/g, function (c) { return '-' + c.toLowerCase(); });
  }
  function Decl(text, owner) {
    this._raw = text || '';
    this._dd = null;
    this._owner = owner || null;
  }
  /* abreviações que o CSSOM guarda como nomes longos (CSSOM 6.7): de 1 a 4 valores nos 4 lados, ou pares */
  function sides(p, suf) { return ['top', 'right', 'bottom', 'left'].map(function (x) { return p + '-' + x + (suf || ''); }); }
  var SHORT = {
    margin: sides('margin'), padding: sides('padding'),
    inset: ['top', 'right', 'bottom', 'left'], 'scroll-margin': sides('scroll-margin'), 'scroll-padding': sides('scroll-padding'),
    'border-width': sides('border', '-width'), 'border-style': sides('border', '-style'), 'border-color': sides('border', '-color'),
    'border-radius': ['border-top-left-radius', 'border-top-right-radius', 'border-bottom-right-radius', 'border-bottom-left-radius'],
    gap: ['row-gap', 'column-gap'], 'grid-gap': ['row-gap', 'column-gap'], overflow: ['overflow-x', 'overflow-y'],
    'overscroll-behavior': ['overscroll-behavior-x', 'overscroll-behavior-y'], 'place-items': ['align-items', 'justify-items'],
    'place-content': ['align-content', 'justify-content'], 'place-self': ['align-self', 'justify-self']
  };
  var LONG_OF = {};
  Object.keys(SHORT).forEach(function (k) { if (k !== 'grid-gap') SHORT[k].forEach(function (l) { (LONG_OF[l] = LONG_OF[l] || []).push(k); }); });
  /* termos de um valor (espaços fora de parênteses); null com var(), vírgula ou barra: não dá para separar */
  function terms(v) {
    if (/var\(|env\(|attr\(|[,\/]/i.test(v)) return null;
    var out = [], d = 0, cur = '';
    for (var i = 0; i < v.length; i++) {
      var c = v[i];
      if (c === '(') d++; else if (c === ')') d--;
      if (c === ' ' && d <= 0) { if (cur) out.push(cur); cur = ''; } else cur += c;
    }
    if (cur) out.push(cur);
    return out;
  }
  /* valor da abreviação -> valores dos nomes longos (null se não cabe) */
  function expand(sh, v) {
    var L = SHORT[sh];
    /* var() numa abreviação: os nomes longos ficam "à espera da substituição" (CSS Variables 1, 3.2): sem valor
       próprio, e a abreviação se serializa como veio */
    if (/var\(|env\(/i.test(v)) return L.map(function () { return { pend: v }; });
    var t = /^(inherit|initial|unset|revert|revert-layer)$/i.test(v) ? null : terms(v);
    if (/^(inherit|initial|unset|revert|revert-layer)$/i.test(v)) return L.map(function () { return v.toLowerCase(); });
    if (!t || !t.length) return null;
    if (L.length === 4) {
      if (t.length > 4) return null;
      var a = t[0], b = t[1] || a, c = t[2] || a, d = t[3] || b;
      return [a, b, c, d];
    }
    if (t.length > 2) return null;
    return [t[0], t[1] || t[0]];
  }
  /* nomes longos -> menor forma da abreviação */
  function compose(sh, vals) {
    if (vals.length === 4) {
      var t = vals[0], r = vals[1], b = vals[2], l = vals[3];
      if (l === r) { if (b === t) return r === t ? t : t + ' ' + r; return t + ' ' + r + ' ' + b; }
      return vals.join(' ');
    }
    if (sh === 'place-items' || sh === 'place-content' || sh === 'place-self') return vals[0] === vals[1] ? vals[0] : vals.join(' ');
    return vals[0] === vals[1] ? vals[0] : vals.join(' ');
  }
  function css_kw(v) { return /^(inherit|initial|unset|revert|revert-layer)$/.test(v); }
  /* declarações com as abreviações conhecidas desdobradas (a última vence, no lugar da primeira) */
  function normalize(list) {
    var out = [];
    function put(n, v, p) {
      var pend;
      if (v && typeof v === 'object') { pend = v.pend; v = ''; }
      for (var i = 0; i < out.length; i++) if (out[i][0] === n) {
        if (out[i][2] && !p) return;   /* !important antes não perde para uma normal depois */
        out.splice(i, 1); break;
      }
      out.push(pend === undefined ? [n, v, p] : [n, v, p, pend]);
    }
    list.forEach(function (d) {
      var sh = d[0];
      if (SHORT[sh]) {
        var ex = expand(sh, d[1]);
        if (ex) { SHORT[sh].forEach(function (l, k) { put(l, ex[k], d[2]); }); return; }
      }
      put(d[0], d[1], d[2]);
    });
    /* como o Blink: as declarações !important depois das normais, cada grupo na ordem do texto */
    return out.filter(function (d) { return !d[2]; }).concat(out.filter(function (d) { return d[2]; }));
  }
  Decl.prototype = {
    get _d() { if (!this._dd) { this._dd = normalize(splitDecls(this._raw)); this._raw = ''; } return this._dd; },
    set _d(v) { this._dd = v; },
    _find: function (n) { for (var i = 0; i < this._d.length; i++) if (this._d[i][0] === n) return i; return -1; },
    _changed: function () { if (this._owner) this._owner._commit(); },
    get length() { return this._d.length; },
    item: function (i) { i = i >>> 0; return i < this._d.length ? this._d[i][0] : ''; },
    /* abreviação: só se todos os nomes longos estão lá, com a mesma prioridade */
    _short: function (sh) {
      var self = this, vals = [], pends = [], pri = null, ok = true;
      SHORT[sh].forEach(function (l) {
        var i = self._find(l);
        if (i < 0) { ok = false; return; }
        var d = self._d[i];
        if (pri === null) pri = d[2]; else if (pri !== d[2]) ok = false;
        vals.push(d[1]);
        pends.push(d[3]);
      });
      if (!ok) return null;
      if (pends.some(function (x) { return x !== undefined; }))
        return pends.every(function (x) { return x === pends[0]; }) ? { v: pends[0], p: pri } : null;
      var kw = vals.filter(css_kw);
      if (kw.length) { if (kw.length !== vals.length || vals.some(function (x) { return x !== vals[0]; })) return null; return { v: vals[0], p: pri }; }
      return { v: compose(sh, vals), p: pri };
    },
    getPropertyValue: function (n) {
      n = String(n); if (n.slice(0, 2) !== '--') n = n.toLowerCase();
      var i = this._find(n);
      if (i >= 0) return this._d[i][1];
      if (SHORT[n]) { var r = this._short(n); return r ? r.v : ''; }
      return '';
    },
    getPropertyPriority: function (n) {
      n = String(n).toLowerCase();
      var i = this._find(n);
      if (i >= 0) return this._d[i][2];
      if (SHORT[n]) { var r = this._short(n); return r ? r.p : ''; }
      return '';
    },
    setProperty: function (n, v, pri) {
      n = String(n); if (n.slice(0, 2) !== '--') n = n.toLowerCase();
      v = v == null ? '' : String(v).trim();
      if (v === '') return this.removeProperty(n);
      pri = pri ? String(pri).toLowerCase() : '';
      if (pri && pri !== 'important') return;
      var self = this;
      function set1(name, val) {
        var e = val && typeof val === 'object' ? [name, '', pri, val.pend] : [name, val, pri];
        var i = self._find(name);
        if (i < 0) self._d.push(e); else self._d[i] = e;
      }
      if (SHORT[n]) {
        var ex = expand(n, v);
        if (!ex) return;   /* valor que não se desdobra: o navegador recusa a declaração */
        SHORT[n].forEach(function (l, k) { set1(l, ex[k]); });
      } else set1(n, v);
      this._changed();
    },
    removeProperty: function (n) {
      n = String(n); if (n.slice(0, 2) !== '--') n = n.toLowerCase();
      var old = this.getPropertyValue(n), self = this, hit = false;
      (SHORT[n] || [n]).forEach(function (l) { var i = self._find(l); if (i >= 0) { self._d.splice(i, 1); hit = true; } });
      if (hit) this._changed();
      return old;
    },
    /* serialização (CSSOM 6.7.2): uma abreviação no lugar do seu primeiro nome longo quando todos estão lá */
    get cssText() {
      var self = this, done = {}, out = [];
      this._d.forEach(function (d) {
        if (done[d[0]]) return;
        var shs = LONG_OF[d[0]] || [];
        for (var k = 0; k < shs.length; k++) {
          var r = self._short(shs[k]);
          if (r) {
            SHORT[shs[k]].forEach(function (l) { done[l] = 1; });
            out.push(shs[k] + ': ' + r.v + (r.p ? ' !important' : '') + ';');
            return;
          }
        }
        out.push(d[0] + ': ' + (d[3] !== undefined ? d[3] : d[1]) + (d[2] ? ' !important' : '') + ';');
      });
      return out.join(' ');
    },
    set cssText(t) { this._d = normalize(splitDecls(String(t))); this._changed(); },
    get parentRule() { return this._owner && this._owner instanceof CSSRule ? this._owner : null; },
    get cssFloat() { return this.getPropertyValue('float'); },
    set cssFloat(v) { this.setProperty('float', v); }
  };
  /* rule.style.backgroundColor: acesso em camelCase pelo Proxy */
  function declProxy(d) {
    if (typeof G.Proxy !== 'function') return d;
    return new G.Proxy(d, {
      get: function (t, k) {
        if (typeof k !== 'string' || k in t) return t[k];
        if (/^\d+$/.test(k)) return t.item(+k) || undefined;
        return t.getPropertyValue(camelToKebab(k));
      },
      set: function (t, k, v) {
        if (typeof k !== 'string' || k in t) { t[k] = v; return true; }
        t.setProperty(camelToKebab(k), v);
        return true;
      }
    });
  }

  /* ---------------------------------------------------------------- listas */
  function syncIndex(list, arr) {
    var old = list._n || 0;
    for (var i = 0; i < arr.length; i++) Object.defineProperty(list, i, { value: arr[i], configurable: true, enumerable: true, writable: false });
    for (var j = arr.length; j < old; j++) delete list[j];
    list._n = arr.length;
  }
  function CSSRuleList() { illegal(); }
  CSSRuleList.prototype = {
    get length() { return this._a.length; },
    item: function (i) { i = i >>> 0; return i < this._a.length ? this._a[i] : null; }
  };
  CSSRuleList.prototype[Symbol.iterator] = function () { return this._a.slice()[Symbol.iterator](); };
  function ruleList(arr) { var l = Object.create(CSSRuleList.prototype); Object.defineProperty(l, '_a', { value: arr, writable: true }); syncIndex(l, arr); return l; }

  function MediaList() { illegal(); }
  MediaList.prototype = {
    get mediaText() { return this._m.join(', '); },
    set mediaText(t) { this._m = parseMedia(t); this._changed(); },
    get length() { return this._m.length; },
    item: function (i) { i = i >>> 0; return i < this._m.length ? this._m[i] : null; },
    appendMedium: function (m) { m = String(m).trim(); if (m && this._m.indexOf(m) < 0) { this._m.push(m); this._changed(); } },
    deleteMedium: function (m) { var i = this._m.indexOf(String(m).trim()); if (i < 0) throw domErr('Mídia ausente', 'NotFoundError'); this._m.splice(i, 1); this._changed(); },
    toString: function () { return this.mediaText; },
    _changed: function () { if (this._owner) this._owner._mediaChanged(); }
  };
  function parseMedia(t) { t = String(t == null ? '' : t).trim(); return t ? t.split(',').map(function (x) { return x.replace(/\s+/g, ' ').trim(); }).filter(Boolean) : []; }
  function mediaList(text, owner) { var m = Object.create(MediaList.prototype); m._m = parseMedia(text); m._owner = owner; return m; }

  /* ---------------------------------------------------------------- regras */
  function CSSRule() { illegal(); }
  CSSRule.STYLE_RULE = 1; CSSRule.CHARSET_RULE = 2; CSSRule.IMPORT_RULE = 3; CSSRule.MEDIA_RULE = 4; CSSRule.FONT_FACE_RULE = 5;
  CSSRule.PAGE_RULE = 6; CSSRule.KEYFRAMES_RULE = 7; CSSRule.KEYFRAME_RULE = 8; CSSRule.MARGIN_RULE = 9; CSSRule.NAMESPACE_RULE = 10;
  CSSRule.COUNTER_STYLE_RULE = 11; CSSRule.SUPPORTS_RULE = 12; CSSRule.FONT_FEATURE_VALUES_RULE = 14;
  CSSRule.prototype = {
    get parentRule() { return this._parent instanceof CSSRule ? this._parent : null; },
    get parentStyleSheet() { var p = this._parent; while (p instanceof CSSRule) p = p._parent; return p || null; },
    _commit: function () { if (this._parent) this._parent._commit(); }
  };
  ['STYLE_RULE', 'CHARSET_RULE', 'IMPORT_RULE', 'MEDIA_RULE', 'FONT_FACE_RULE', 'PAGE_RULE', 'KEYFRAMES_RULE', 'KEYFRAME_RULE',
   'MARGIN_RULE', 'NAMESPACE_RULE', 'COUNTER_STYLE_RULE', 'SUPPORTS_RULE', 'FONT_FEATURE_VALUES_RULE'].forEach(function (k) { CSSRule.prototype[k] = CSSRule[k]; });
  function sub(Parent, name) {
    var C = function () { illegal(); };
    C.prototype = Object.create(Parent.prototype);
    C.prototype.constructor = C;
    Object.defineProperty(C, 'name', { value: name });
    return C;
  }
  var CSSStyleRule = sub(CSSRule, 'CSSStyleRule');
  Object.defineProperties(CSSStyleRule.prototype, {
    type: { get: function () { return 1; } },
    selectorText: { get: function () { return this._sel; }, set: function (v) { v = normSel(String(v)); if (v) { this._sel = v; this._commit(); } } },
    style: { get: function () { return this._styleP; }, set: function (v) { this._style.cssText = v; } },
    cssText: { get: function () { var t = this._style.cssText; return this._sel + ' {' + (t ? ' ' + t + ' ' : ' ') + '}'; } }
  });
  var CSSGroupingRule = sub(CSSRule, 'CSSGroupingRule');
  Object.defineProperties(CSSGroupingRule.prototype, {
    cssRules: { get: function () { return this._list; } },
    insertRule: { value: function (text, index) { return insertInto(this, this._rules, String(text), index === undefined ? 0 : index >>> 0, true); } },
    deleteRule: { value: function (index) { deleteFrom(this, this._rules, index); } },
    _innerText: { value: function () { return this._rules.map(function (r) { return '  ' + r.cssText; }).join('\n'); } }
  });
  var CSSConditionRule = sub(CSSGroupingRule, 'CSSConditionRule');
  Object.defineProperty(CSSConditionRule.prototype, 'conditionText', { get: function () { return this._cond; } });
  function groupText(r, kw, cond) { return kw + (cond ? ' ' + cond : '') + ' {\n' + r._innerText() + (r._rules.length ? '\n' : '') + '}'; }
  var CSSMediaRule = sub(CSSConditionRule, 'CSSMediaRule');
  Object.defineProperties(CSSMediaRule.prototype, {
    type: { get: function () { return 4; } },
    media: { get: function () { return this._media; }, set: function (v) { this._media.mediaText = v; } },
    conditionText: { get: function () { return this._media.mediaText; } },
    cssText: { get: function () { return groupText(this, '@media', this._media.mediaText); } },
    _mediaChanged: { value: function () { this._commit(); } }
  });
  var CSSSupportsRule = sub(CSSConditionRule, 'CSSSupportsRule');
  Object.defineProperties(CSSSupportsRule.prototype, {
    type: { get: function () { return 12; } },
    cssText: { get: function () { return groupText(this, '@supports', this._cond); } }
  });
  var CSSContainerRule = sub(CSSConditionRule, 'CSSContainerRule');
  Object.defineProperties(CSSContainerRule.prototype, {
    type: { get: function () { return 0; } },
    containerName: { get: function () { var m = /^([-\w]+)\s+(?=\()/.exec(this._cond); return m && m[1] !== 'not' ? m[1] : ''; } },
    containerQuery: { get: function () { return this._cond.replace(/^[-\w]+\s+(?=\()/, ''); } },
    cssText: { get: function () { return groupText(this, '@container', this._cond); } }
  });
  var CSSLayerBlockRule = sub(CSSGroupingRule, 'CSSLayerBlockRule');
  Object.defineProperties(CSSLayerBlockRule.prototype, {
    type: { get: function () { return 0; } },
    name: { get: function () { return this._cond; } },
    cssText: { get: function () { return groupText(this, '@layer', this._cond); } }
  });
  var CSSScopeRule = sub(CSSGroupingRule, 'CSSScopeRule');
  Object.defineProperties(CSSScopeRule.prototype, {
    type: { get: function () { return 0; } },
    cssText: { get: function () { return groupText(this, '@scope', this._cond); } }
  });
  var CSSLayerStatementRule = sub(CSSRule, 'CSSLayerStatementRule');
  Object.defineProperties(CSSLayerStatementRule.prototype, {
    type: { get: function () { return 0; } },
    nameList: { get: function () { return Object.freeze(this._cond.split(',').map(function (s) { return s.trim(); })); } },
    cssText: { get: function () { return '@layer ' + this._cond + ';'; } }
  });
  var CSSFontFaceRule = sub(CSSRule, 'CSSFontFaceRule');
  Object.defineProperties(CSSFontFaceRule.prototype, {
    type: { get: function () { return 5; } },
    style: { get: function () { return this._styleP; } },
    cssText: { get: function () { var t = this._style.cssText; return '@font-face {' + (t ? ' ' + t + ' ' : ' ') + '}'; } }
  });
  var CSSPageRule = sub(CSSRule, 'CSSPageRule');
  Object.defineProperties(CSSPageRule.prototype, {
    type: { get: function () { return 6; } },
    selectorText: { get: function () { return this._cond; }, set: function (v) { this._cond = String(v).trim(); this._commit(); } },
    style: { get: function () { return this._styleP; } },
    cssText: { get: function () { var t = this._style.cssText; return '@page' + (this._cond ? ' ' + this._cond : '') + ' {' + (t ? ' ' + t + ' ' : ' ') + '}'; } }
  });
  var CSSKeyframeRule = sub(CSSRule, 'CSSKeyframeRule');
  Object.defineProperties(CSSKeyframeRule.prototype, {
    type: { get: function () { return 8; } },
    keyText: { get: function () { return this._sel; }, set: function (v) { this._sel = normKey(v); this._commit(); } },
    style: { get: function () { return this._styleP; } },
    cssText: { get: function () { var t = this._style.cssText; return this._sel + ' {' + (t ? ' ' + t + ' ' : ' ') + '}'; } }
  });
  function normKey(k) { return String(k).split(',').map(function (s) { s = s.trim().toLowerCase(); return s === 'from' ? '0%' : s === 'to' ? '100%' : s; }).join(', '); }
  var CSSKeyframesRule = sub(CSSRule, 'CSSKeyframesRule');
  Object.defineProperties(CSSKeyframesRule.prototype, {
    type: { get: function () { return 7; } },
    name: { get: function () { return this._cond; }, set: function (v) { this._cond = String(v); this._commit(); } },
    cssRules: { get: function () { return this._list; } },
    length: { get: function () { return this._rules.length; } },
    cssText: { get: function () { return '@keyframes ' + this._cond + ' {\n' + this._rules.map(function (r) { return '  ' + r.cssText; }).join('\n') + (this._rules.length ? '\n' : '') + '}'; } },
    appendRule: { value: function (t) {
      var p = splitRules(String(t));
      if (p.length !== 1 || p[0].body === null) throw domErr('Regra de keyframe inválida', 'SyntaxError');
      var r = mkKeyframe(p[0], this);
      this._rules.push(r); syncIndex(this._list, this._rules); this._commit();
    } },
    deleteRule: { value: function (k) { var i = this._find(k); if (i >= 0) { this._rules.splice(i, 1); syncIndex(this._list, this._rules); this._commit(); } } },
    findRule: { value: function (k) { var i = this._find(k); return i < 0 ? null : this._rules[i]; } },
    _find: { value: function (k) { k = normKey(k); for (var i = this._rules.length - 1; i >= 0; i--) if (this._rules[i]._sel === k) return i; return -1; } }
  });
  var CSSImportRule = sub(CSSRule, 'CSSImportRule');
  Object.defineProperties(CSSImportRule.prototype, {
    type: { get: function () { return 3; } },
    href: { get: function () { var m = /^(?:url\(\s*)?["']?([^"')\s]*)/.exec(this._cond); return m ? m[1] : ''; } },
    media: { get: function () { return this._media; } },
    styleSheet: { get: function () { return null; } },
    layerName: { get: function () { var m = /\blayer(?:\(([^)]*)\))?/.exec(this._cond); return m ? (m[1] || '').trim() : null; } },
    cssText: { get: function () { return '@import ' + this._cond + ';'; } },
    _mediaChanged: { value: function () { this._commit(); } }
  });
  var CSSNamespaceRule = sub(CSSRule, 'CSSNamespaceRule');
  Object.defineProperties(CSSNamespaceRule.prototype, {
    type: { get: function () { return 10; } },
    namespaceURI: { get: function () { var m = /(?:url\(\s*)?["']([^"']*)["']\)?\s*$/.exec(this._cond) || /url\(([^)]*)\)\s*$/.exec(this._cond); return m ? m[1] : ''; } },
    prefix: { get: function () { var m = /^([-\w]+)\s+/.exec(this._cond); return m && !/^url\(/.test(this._cond) ? m[1] : ''; } },
    cssText: { get: function () { return '@namespace ' + this._cond + ';'; } }
  });
  /* qualquer outra regra-@ (@font-feature-values, @property, @counter-style...): guarda o texto */
  var CSSUnknownAtRule = sub(CSSRule, 'CSSRule');
  Object.defineProperties(CSSUnknownAtRule.prototype, {
    type: { get: function () { return 0; } },
    cssText: { get: function () { return this._raw; } }
  });

  function mkDecl(r, body) { r._style = new Decl(body, r); r._styleP = declProxy(r._style); }
  function mkKeyframe(p, parent) { var r = Object.create(CSSKeyframeRule.prototype); r._parent = parent; r._sel = normKey(p.prelude); mkDecl(r, p.body); return r; }
  /* filhos de regra de grupo: analisados na primeira vez que alguém olha */
  function mkGroup(r, body, parent) {
    r._parent = parent;
    r._body = body || '';
    return r;
  }
  function groupKids(r) {
    if (!r.hasOwnProperty('_rk')) {
      var a = [];
      Object.defineProperty(r, '_rk', { value: a, writable: true });
      splitRules(r._body).forEach(function (p) { var c = mkRule(p, r, true); if (c) a.push(c); });
      r._body = '';
      Object.defineProperty(r, '_lk', { value: ruleList(a), writable: true });
    }
    return r._rk;
  }
  Object.defineProperties(CSSGroupingRule.prototype, {
    _rules: { get: function () { return groupKids(this); } },
    _list: { get: function () { groupKids(this); return this._lk; } }
  });
  /* uma regra a partir de {prelude, body}; null se inválida */
  function mkRule(p, parent, nested) {
    var pre = p.prelude, r;
    if (pre[0] !== '@') {
      if (p.body === null || !pre) return null;
      r = Object.create(CSSStyleRule.prototype);
      r._parent = parent; r._sel = normSel(pre); mkDecl(r, p.body);
      return r;
    }
    var m = /^@([-\w]+)\s*([\s\S]*)$/.exec(pre);
    if (!m) return null;
    var kw = m[1].toLowerCase(), cond = m[2].replace(/\s+/g, ' ').trim();
    switch (kw) {
    case 'media': if (p.body === null) return null; r = Object.create(CSSMediaRule.prototype); r._media = mediaList(cond, r); return mkGroup(r, p.body, parent);
    case 'supports': if (p.body === null) return null; r = Object.create(CSSSupportsRule.prototype); r._cond = cond; return mkGroup(r, p.body, parent);
    case 'container': if (p.body === null) return null; r = Object.create(CSSContainerRule.prototype); r._cond = cond; return mkGroup(r, p.body, parent);
    case 'scope': if (p.body === null) return null; r = Object.create(CSSScopeRule.prototype); r._cond = cond; return mkGroup(r, p.body, parent);
    case 'layer':
      if (p.body === null) { r = Object.create(CSSLayerStatementRule.prototype); r._parent = parent; r._cond = cond; return r; }
      r = Object.create(CSSLayerBlockRule.prototype); r._cond = cond; return mkGroup(r, p.body, parent);
    case 'font-face': if (p.body === null) return null; r = Object.create(CSSFontFaceRule.prototype); r._parent = parent; mkDecl(r, p.body); return r;
    case 'page': if (p.body === null) return null; r = Object.create(CSSPageRule.prototype); r._parent = parent; r._cond = cond; mkDecl(r, p.body); return r;
    case 'keyframes': case '-webkit-keyframes': case '-moz-keyframes': {
      if (p.body === null) return null;
      r = Object.create(CSSKeyframesRule.prototype); r._parent = parent; r._cond = cond; r._rules = [];
      splitRules(p.body).forEach(function (q) { if (q.body !== null) r._rules.push(mkKeyframe(q, r)); });
      r._list = ruleList(r._rules);
      return r;
    }
    case 'import': {
      if (p.body !== null || nested) return null;
      r = Object.create(CSSImportRule.prototype); r._parent = parent; r._cond = cond;
      var mq = cond.replace(/^(url\([^)]*\)|"[^"]*"|'[^']*')\s*/, '').replace(/^layer(\([^)]*\))?\s*/, '').replace(/^supports\([^)]*\)\s*/, '');
      r._media = mediaList(mq, r);
      return r;
    }
    case 'namespace': if (p.body !== null) return null; r = Object.create(CSSNamespaceRule.prototype); r._parent = parent; r._cond = cond; return r;
    case 'charset': return null;   /* não vira regra no CSSOM */
    default:
      r = Object.create(CSSUnknownAtRule.prototype); r._parent = parent;
      r._raw = p.body === null ? pre + ';' : pre + ' {' + p.body + '}';
      return r;
    }
  }

  /* insertRule (CSSOM 6.1.3): uma regra só; índice até o tamanho; @import só antes das outras regras */
  function insertInto(owner, arr, text, index, nested) {
    if (index > arr.length) throw domErr('Índice ' + index + ' fora da lista de ' + arr.length + ' regras', 'IndexSizeError');
    var ps = splitRules(text);
    if (ps.length !== 1) throw domErr('insertRule precisa de exatamente uma regra: ' + text.slice(0, 80), 'SyntaxError');
    var r = mkRule(ps[0], owner, nested);
    if (!r) throw domErr('Regra inválida: ' + text.slice(0, 80), 'SyntaxError');
    if (r instanceof CSSImportRule) { for (var i = 0; i < index; i++) if (!(arr[i] instanceof CSSImportRule)) throw domErr('@import só antes das outras regras', 'HierarchyRequestError'); }
    else for (var j = index; j < arr.length; j++) if (arr[j] instanceof CSSImportRule) throw domErr('Regra antes de um @import', 'HierarchyRequestError');
    arr.splice(index, 0, r);
    syncIndex(owner._list, arr);
    owner._commit();
    return index;
  }
  function deleteFrom(owner, arr, index) {
    index = index >>> 0;
    if (index >= arr.length) throw domErr('Índice ' + index + ' fora da lista de ' + arr.length + ' regras', 'IndexSizeError');
    arr[index]._parent = null;
    arr.splice(index, 1);
    syncIndex(owner._list, arr);
    owner._commit();
  }

  /* ---------------------------------------------------------------- folhas */
  function StyleSheet() { illegal(); }
  function CSSStyleSheet(opts) {
    if (!(this instanceof CSSStyleSheet)) throw new TypeError("Construtor CSSStyleSheet precisa de 'new'");
    opts = opts || {};
    this._node = null;
    this._constructed = true;
    this._disabled = !!opts.disabled;
    this._href = null;
    this._title = null;
    this._ra = [];
    this._la = ruleList(this._ra);
    this._media = mediaList(typeof opts.media === 'string' ? opts.media : opts.media && opts.media.mediaText || '', this);
  }
  CSSStyleSheet.prototype = Object.create(StyleSheet.prototype);
  CSSStyleSheet.prototype.constructor = CSSStyleSheet;
  Object.defineProperties(CSSStyleSheet.prototype, {
    type: { get: function () { return 'text/css'; } },
    href: { get: function () { return this._href; } },
    ownerNode: { get: function () { return this._node; } },
    parentStyleSheet: { get: function () { return null; } },
    ownerRule: { get: function () { return null; } },
    title: { get: function () { return this._title; } },
    media: { get: function () { return this._media; }, set: function (v) { this._media.mediaText = v; } },
    disabled: { get: function () { return this._disabled; }, set: function (v) { v = !!v; if (v !== this._disabled) { this._disabled = v; this._commit(); } } },
    /* regras: analisadas na primeira leitura (ler elemento.sheet não custa nada) */
    _rules: { get: function () { this._ensure(); return this._ra; } },
    _list: { get: function () { this._ensure(); return this._la; } },
    _ensure: { value: function () {
      if (this._ra) return;
      this._ra = []; this._la = ruleList(this._ra);
      this._load(N.textOf(this._node) || '');
    } },
    cssRules: { get: function () { return this._list; } },
    rules: { get: function () { return this._list; } },
    insertRule: { value: function (text, index) { return insertInto(this, this._rules, String(text), index === undefined ? 0 : index >>> 0, false); } },
    deleteRule: { value: function (index) { deleteFrom(this, this._rules, index); } },
    addRule: { value: function (sel, style, index) {
      sel = sel === undefined ? 'undefined' : String(sel); style = style === undefined ? 'undefined' : String(style);
      var i = index === undefined ? this._rules.length : index >>> 0;
      insertInto(this, this._rules, sel + ' { ' + style + ' }', i, false);
      return -1;
    } },
    removeRule: { value: function (index) { deleteFrom(this, this._rules, index === undefined ? 0 : index); } },
    replaceSync: { value: function (text) {
      if (!this._constructed) throw domErr('replaceSync só em folha construída', 'NotAllowedError');
      this._load(String(text).replace(/@import[^;]*;/g, ''));
      this._commit();
    } },
    replace: { value: function (text) {
      var self = this;
      return new Promise(function (ok, no) { try { self.replaceSync(text); ok(self); } catch (e) { no(e); } });
    } },
    _load: { value: function (text) {
      var self = this, body = false;
      if (!this._ra) { this._ra = []; this._la = ruleList(this._ra); }
      this._ra.length = 0;
      splitRules(text).forEach(function (p) {
        var r = mkRule(p, self, false);
        if (!r) return;
        /* @import e @namespace só valem antes das outras regras (CSS Cascade 6, CSS Namespaces 3): depois, são ignoradas */
        if (r instanceof CSSImportRule || r instanceof CSSNamespaceRule) { if (body) return; }
        else if (!(r instanceof CSSLayerStatementRule)) body = true;
        self._ra.push(r);
      });
      syncIndex(this._la, this._ra);
    } },
    _text: { value: function () { return this._rules.map(function (r) { return r.cssText; }).join('\n'); } },
    _mediaChanged: { value: function () { if (this._node) this._node.setAttribute('media', this._media.mediaText); } },
    _commit: { value: function () {
      if (!this._node) return;
      var t = this._disabled ? '' : this._text();
      N.setText(this._node, t);
      this._src = N.hashOf(this._node);
    } }
  });
  function StyleSheetList() { illegal(); }
  StyleSheetList.prototype = {
    get length() { return this._a.length; },
    item: function (i) { i = i >>> 0; return i < this._a.length ? this._a[i] : null; }
  };
  StyleSheetList.prototype[Symbol.iterator] = function () { return this._a.slice()[Symbol.iterator](); };

  /* folha de um <style> ou <link rel=stylesheet>; a mesma enquanto o texto não mudar por fora */
  var cache = typeof WeakMap === 'function' ? new WeakMap() : null;
  function sheetFor(node) {
    var tag = node.localName;
    if (tag === 'link') {
      var rel = (node.getAttribute('rel') || '').toLowerCase().split(/\s+/);
      if (rel.indexOf('stylesheet') < 0) return null;
    } else if (tag !== 'style') return null;
    if (!node.isConnected) return null;
    var src = N.hashOf(node);
    if (src === null || src === undefined) return null;
    var s = cache && cache.get(node);
    if (s && s._src === src) return s;
    s = Object.create(CSSStyleSheet.prototype);
    s._node = node; s._constructed = false; s._disabled = false;
    s._href = tag === 'link' ? node.href || null : null;
    s._title = node.getAttribute('title');
    s._ra = null;
    s._media = mediaList(node.getAttribute('media') || '', s);
    s._src = src;
    if (cache) cache.set(node, s);
    return s;
  }
  function sheetsOf(doc) {
    var l = Object.create(StyleSheetList.prototype), a = [];
    var ns = doc.querySelectorAll('style, link');
    for (var i = 0; i < ns.length; i++) { var s = sheetFor(ns[i]); if (s) a.push(s); }
    l._a = a;
    syncIndex(l, a);
    return l;
  }

  return {
    tags: {
      StyleSheet: StyleSheet, CSSStyleSheet: CSSStyleSheet, StyleSheetList: StyleSheetList, CSSRuleList: CSSRuleList,
      MediaList: MediaList, CSSRule: CSSRule, CSSStyleRule: CSSStyleRule, CSSGroupingRule: CSSGroupingRule,
      CSSConditionRule: CSSConditionRule, CSSMediaRule: CSSMediaRule, CSSSupportsRule: CSSSupportsRule,
      CSSContainerRule: CSSContainerRule, CSSLayerBlockRule: CSSLayerBlockRule, CSSLayerStatementRule: CSSLayerStatementRule,
      CSSFontFaceRule: CSSFontFaceRule, CSSPageRule: CSSPageRule, CSSKeyframesRule: CSSKeyframesRule,
      CSSKeyframeRule: CSSKeyframeRule, CSSImportRule: CSSImportRule, CSSNamespaceRule: CSSNamespaceRule,
      CSSScopeRule: CSSScopeRule
    },
    sheetFor: sheetFor,
    sheetsOf: sheetsOf
  };
})
