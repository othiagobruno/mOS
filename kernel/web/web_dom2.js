/* mOS — DOM do motor web, parte 2: o que se escreve bem por cima da árvore que o js_dom.c já expõe.
 * Node (compareDocumentPosition, isEqualNode, normalize, lookupNamespaceURI...), CharacterData e Text.splitText,
 * Element (atributos com namespace, getClientRects, scroll*, checkVisibility, pointer capture, animate), Document
 * (createTreeWalker, createRange, importNode, createEvent, implementation), Range e StaticRange (DOM 5), Selection
 * (Selection API), TreeWalker, NodeIterator e NodeFilter (DOM 6), DOMImplementation, Option e Audio, Web Animations
 * (sem interpolação: o estado final entra no fim, com fill forwards/both), visualViewport, scheduler, navigator.locks,
 * permissions, geolocation e storage, Notification.
 *
 * Fica fora: atualização dos Range vivos quando a árvore muda por outros caminhos (DOM 5.3, "live range pre-remove
 * steps") e os passos de remoção do NodeIterator (DOM 6.1): sem ganchos de mutação síncronos no motor.
 *
 * Carregado na primeira vez que a página usa um desses membros (web_dom2.c instala trampolins nativos que chamam a
 * função daqui). Embutido em web_dom2_js.h por tools/gen_stream_js.py. */
(function (G, N) {
  'use strict';
  var document = G.document;
  function domErr(msg, name) {
    if (typeof G.DOMException === 'function') { try { return new G.DOMException(msg, name); } catch (e) {} }
    var x = new Error(msg); x.name = name; return x;
  }
  function illegal() { throw new TypeError('Construtor ilegal'); }
  function needNew(o, C, nm) { if (!(o instanceof C)) throw new TypeError("O construtor " + nm + " precisa de 'new'"); }
  function slot(map, o, what) {
    var s = map.get(o);
    if (!s) throw new TypeError("'" + what + "' chamado num objeto do tipo errado");
    return s;
  }
  function args(n, k, what) { if (n < k) throw new TypeError(what + ': são necessários ' + k + ' argumento' + (k > 1 ? 's' : '') + ', mas só ' + n + ' foi passado'); }
  function isNode(n) { return n !== null && typeof n === 'object' && n instanceof G.Node; }
  function needNode(n, what) { if (!isNode(n)) throw new TypeError(what + ': o argumento não é um Node'); return n; }
  function defs(proto, o) {
    for (var k in o) {
      var d = Object.getOwnPropertyDescriptor(o, k);
      if (d.get || d.set) Object.defineProperty(proto, k, { get: d.get, set: d.set, enumerable: true, configurable: true });
      else Object.defineProperty(proto, k, { value: d.value, writable: true, enumerable: false, configurable: true });
    }
  }
  function consts(C, o) {
    for (var k in o) {
      Object.defineProperty(C, k, { value: o[k], enumerable: true });
      Object.defineProperty(C.prototype, k, { value: o[k], enumerable: true });
    }
  }
  function tag(C, t) { Object.defineProperty(C.prototype, Symbol.toStringTag, { value: t, configurable: true }); }
  function handler(proto, names) {
    names.forEach(function (k) {
      var key = '\u0001' + k, type = k.slice(2);
      Object.defineProperty(proto, k, {
        get: function () { return this[key] || null; },
        set: function (v) {
          if (this[key]) this.removeEventListener(type, this[key]);
          Object.defineProperty(this, key, { value: typeof v === 'function' ? v : null, writable: true, configurable: true });
          if (this[key]) this.addEventListener(type, this[key]);
        },
        enumerable: true, configurable: true
      });
    });
  }
  function later(f) { G.setTimeout(f, 0); }

  /* ---------------------------------------------------------------- árvore */
  var ELEMENT = 1, ATTR = 2, TEXT = 3, CDATA = 4, PI = 7, COMMENT = 8, DOC = 9, DOCTYPE = 10, FRAG = 11;
  var XHTML = 'http://www.w3.org/1999/xhtml', XML = 'http://www.w3.org/XML/1998/namespace',
      XMLNS = 'http://www.w3.org/2000/xmlns/', XLINK = 'http://www.w3.org/1999/xlink';
  function isCD(n) { var t = n.nodeType; return t === TEXT || t === CDATA || t === PI || t === COMMENT; }
  function isText(n) { return n.nodeType === TEXT || n.nodeType === CDATA; }
  function nodeLength(n) {
    var t = n.nodeType;
    if (t === DOCTYPE || t === ATTR) return 0;
    if (isCD(n)) return n.data.length;
    var c = 0;
    for (var k = n.firstChild; k; k = k.nextSibling) c++;
    return c;
  }
  function index(n) { var i = 0; while ((n = n.previousSibling)) i++; return i; }
  function childAt(n, i) { var c = n.firstChild; while (c && i-- > 0) c = c.nextSibling; return c; }
  function rootOf(n) { var p; while ((p = n.parentNode)) n = p; return n; }
  function inclAnc(a, b) { for (; b; b = b.parentNode) if (b === a) return true; return false; }
  function docOf(n) { return n.nodeType === DOC ? n : n.ownerDocument; }
  function chain(n) { var a = []; for (; n; n = n.parentNode) a.push(n); return a.reverse(); }
  /* ordem da árvore entre dois nós da mesma árvore: -1 a antes de b, 1 depois, 0 o mesmo */
  function order(a, b) {
    if (a === b) return 0;
    var ca = chain(a), cb = chain(b), i = 0;
    while (i < ca.length && i < cb.length && ca[i] === cb[i]) i++;
    if (i === ca.length) return -1;
    if (i === cb.length) return 1;
    for (var s = ca[i]; s; s = s.nextSibling) if (s === cb[i]) return -1;
    return 1;
  }
  /* posição de um ponto de fronteira em relação a outro (DOM 5.2) */
  function cmpBP(na, oa, nb, ob) {
    if (na === nb) return oa === ob ? 0 : oa < ob ? -1 : 1;
    if (order(na, nb) > 0) return -cmpBP(nb, ob, na, oa);
    if (inclAnc(na, nb)) {
      var c = nb;
      while (c.parentNode !== na) c = c.parentNode;
      if (index(c) < oa) return 1;
    }
    return -1;
  }
  /* próximo nó na ordem da árvore dentro de root (ou null) */
  function following(n, root) {
    if (n.firstChild) return n.firstChild;
    for (; n && n !== root; n = n.parentNode) if (n.nextSibling) return n.nextSibling;
    return null;
  }
  function lastDesc(n) { while (n.lastChild) n = n.lastChild; return n; }
  function preceding(n, root) {
    if (n === root) return null;
    if (n.previousSibling) return lastDesc(n.previousSibling);
    return n.parentNode;
  }

  var M = {};   /* chave "Interface.membro" → implementação; web_dom2.c liga os trampolins a estas funções */

  /* ---------------------------------------------------------------- Node (DOM 4.4) */
  var DP = { DOCUMENT_POSITION_DISCONNECTED: 1, DOCUMENT_POSITION_PRECEDING: 2, DOCUMENT_POSITION_FOLLOWING: 4,
             DOCUMENT_POSITION_CONTAINS: 8, DOCUMENT_POSITION_CONTAINED_BY: 16, DOCUMENT_POSITION_IMPLEMENTATION_SPECIFIC: 32 };
  var ids = new WeakMap(), nextId = 1;
  function idOf(o) { var v = ids.get(o); if (!v) { v = nextId++; ids.set(o, v); } return v; }
  M['Node.compareDocumentPosition'] = function (other) {
    args(arguments.length, 1, 'compareDocumentPosition');
    needNode(other, 'compareDocumentPosition');
    if (this === other) return 0;
    var node1 = other, node2 = this, attr1 = null, attr2 = null;
    if (node1.nodeType === ATTR) { attr1 = node1; node1 = attr1.ownerElement; }
    if (node2.nodeType === ATTR) {
      attr2 = node2; node2 = attr2.ownerElement;
      if (attr1 && node1 && node2 === node1) {
        var at = node2.attributes;
        for (var i = 0; i < at.length; i++) {
          if (at[i].name === attr1.name) return DP.DOCUMENT_POSITION_IMPLEMENTATION_SPECIFIC + DP.DOCUMENT_POSITION_PRECEDING;
          if (at[i].name === attr2.name) return DP.DOCUMENT_POSITION_IMPLEMENTATION_SPECIFIC + DP.DOCUMENT_POSITION_FOLLOWING;
        }
      }
    }
    if (!node1 || !node2 || rootOf(node1) !== rootOf(node2))
      return DP.DOCUMENT_POSITION_DISCONNECTED + DP.DOCUMENT_POSITION_IMPLEMENTATION_SPECIFIC +
             (idOf(node1 || attr1) < idOf(node2 || attr2) ? DP.DOCUMENT_POSITION_PRECEDING : DP.DOCUMENT_POSITION_FOLLOWING);
    if ((!attr1 && node1 !== node2 && inclAnc(node1, node2)) || (attr2 && node1 === node2))
      return DP.DOCUMENT_POSITION_CONTAINS + DP.DOCUMENT_POSITION_PRECEDING;
    if ((!attr2 && node1 !== node2 && inclAnc(node2, node1)) || (attr1 && node1 === node2))
      return DP.DOCUMENT_POSITION_CONTAINED_BY + DP.DOCUMENT_POSITION_FOLLOWING;
    return order(node1, node2) < 0 ? DP.DOCUMENT_POSITION_PRECEDING : DP.DOCUMENT_POSITION_FOLLOWING;
  };
  function kids(n) { var a = []; for (var c = n.firstChild; c; c = c.nextSibling) a.push(c); return a; }
  function eqNode(a, b) {
    if (a.nodeType !== b.nodeType) return false;
    switch (a.nodeType) {
      case DOCTYPE: if (a.name !== b.name || a.publicId !== b.publicId || a.systemId !== b.systemId) return false; break;
      case ELEMENT: {
        if (a.namespaceURI !== b.namespaceURI || a.prefix !== b.prefix || a.localName !== b.localName) return false;
        var x = a.attributes, y = b.attributes;
        if (x.length !== y.length) return false;
        for (var i = 0; i < x.length; i++) {
          var hit = false;
          for (var j = 0; j < y.length; j++) if (x[i].name === y[j].name) { hit = x[i].value === y[j].value; break; }
          if (!hit) return false;
        }
        break;
      }
      case ATTR: if (a.name !== b.name || a.value !== b.value) return false; return true;
      case PI: if (a.target !== b.target || a.data !== b.data) return false; break;
      case TEXT: case CDATA: case COMMENT: if (a.data !== b.data) return false; break;
    }
    var ca = kids(a), cb = kids(b);
    if (ca.length !== cb.length) return false;
    for (var k = 0; k < ca.length; k++) if (!eqNode(ca[k], cb[k])) return false;
    return true;
  }
  M['Node.isEqualNode'] = function (o) {
    args(arguments.length, 1, 'isEqualNode');
    if (o === null) return false;
    return eqNode(this, needNode(o, 'isEqualNode'));
  };
  M['Node.isSameNode'] = function (o) { args(arguments.length, 1, 'isSameNode'); return this === o; };
  M['Node.normalize'] = function () {
    var list = [];
    (function walk(n) { for (var c = n.firstChild; c; c = c.nextSibling) { if (c.nodeType === TEXT) list.push(c); else walk(c); } })(this);
    for (var i = 0; i < list.length; i++) {
      var node = list[i];
      if (!node.parentNode) continue;
      if (node.data.length === 0) { node.parentNode.removeChild(node); continue; }
      var data = '', cur = node.nextSibling;
      while (cur && cur.nodeType === TEXT) { data += cur.data; cur = cur.nextSibling; }
      if (data) node.data = node.data + data;
      cur = node.nextSibling;
      while (cur && cur.nodeType === TEXT) { var nx = cur.nextSibling; cur.parentNode.removeChild(cur); cur = nx; }
    }
  };
  function locateNS(node, prefix) {
    switch (node.nodeType) {
      case ELEMENT: {
        if (prefix === 'xml') return XML;
        if (prefix === 'xmlns') return XMLNS;
        var np = node.prefix === undefined || node.prefix === '' ? null : node.prefix;
        if (node.namespaceURI != null && np === prefix) return node.namespaceURI;
        var at = node.attributes;
        for (var i = 0; i < at.length; i++) {
          var nm = at[i].name;
          if ((prefix !== null && nm === 'xmlns:' + prefix) || (prefix === null && nm === 'xmlns')) return at[i].value || null;
        }
        return node.parentElement ? locateNS(node.parentElement, prefix) : null;
      }
      case DOC: return node.documentElement ? locateNS(node.documentElement, prefix) : null;
      case DOCTYPE: case FRAG: return null;
      case ATTR: return node.ownerElement ? locateNS(node.ownerElement, prefix) : null;
      default: return node.parentElement ? locateNS(node.parentElement, prefix) : null;
    }
  }
  function optStr(v) { return v === undefined || v === null || v === '' ? null : String(v); }
  M['Node.lookupNamespaceURI'] = function (prefix) { return locateNS(this, optStr(prefix)); };
  M['Node.isDefaultNamespace'] = function (ns) { return locateNS(this, null) === optStr(ns); };
  function locatePrefix(el, ns) {
    if (el.namespaceURI === ns && el.prefix) return el.prefix;
    var at = el.attributes;
    for (var i = 0; i < at.length; i++) if (at[i].name.indexOf('xmlns:') === 0 && at[i].value === ns) return at[i].name.slice(6);
    return el.parentElement ? locatePrefix(el.parentElement, ns) : null;
  }
  M['Node.lookupPrefix'] = function (ns) {
    ns = optStr(ns);
    if (ns === null) return null;
    switch (this.nodeType) {
      case ELEMENT: return locatePrefix(this, ns);
      case DOC: return this.documentElement ? locatePrefix(this.documentElement, ns) : null;
      case DOCTYPE: case FRAG: return null;
      case ATTR: return this.ownerElement ? locatePrefix(this.ownerElement, ns) : null;
      default: return this.parentElement ? locatePrefix(this.parentElement, ns) : null;
    }
  };
  /* "convert nodes into a node" (DOM 4.2.6) */
  function toNode(doc, list) {
    var out = [];
    for (var i = 0; i < list.length; i++) out.push(isNode(list[i]) ? list[i] : doc.createTextNode(String(list[i])));
    if (out.length === 1) return out[0];
    var f = doc.createDocumentFragment();
    for (var k = 0; k < out.length; k++) f.appendChild(out[k]);
    return f;
  }
  M['Node.replaceChildren'] = function () {
    var doc = docOf(this), node = toNode(doc, arguments);
    if (arguments.length && inclAnc(node, this)) throw domErr('replaceChildren: o nó é ancestral do pai', 'HierarchyRequestError');
    if (!arguments.length) node = null;
    while (this.firstChild) this.removeChild(this.firstChild);
    if (node) this.appendChild(node);
  };

  /* ---------------------------------------------------------------- CharacterData e Text (DOM 4.10, 4.11) */
  function replaceData(n, offset, count, data) {
    var d = n.data;
    offset = offset >>> 0; count = count >>> 0;
    if (offset > d.length) throw domErr('O deslocamento ' + offset + ' passa do tamanho do texto (' + d.length + ')', 'IndexSizeError');
    if (offset + count > d.length) count = d.length - offset;
    dataSteps(n, offset, count, data.length);
    dataBusy = true;
    try { n.data = d.slice(0, offset) + data + d.slice(offset + count); } finally { dataBusy = false; }
  }
  /* "replace data", passos 8-11: os Range vivos com um ponto dentro do trecho trocado */
  var dataBusy = false;
  function dataSteps(n, offset, count, len) {
    liveRanges.forEach(function (s) {
      if (s.sc === n && s.so > offset && s.so <= offset + count) s.so = offset;
      if (s.ec === n && s.eo > offset && s.eo <= offset + count) s.eo = offset;
      if (s.sc === n && s.so > offset + count) s.so += len - count;
      if (s.ec === n && s.eo > offset + count) s.eo += len - count;
    });
  }
  M._data = function (n, len) { if (!dataBusy && liveRanges.size) dataSteps(n, 0, n.data.length, len); };
  M['CharacterData.substringData'] = function (offset, count) {
    args(arguments.length, 2, 'substringData');
    var d = this.data;
    offset = offset >>> 0; count = count >>> 0;
    if (offset > d.length) throw domErr('O deslocamento ' + offset + ' passa do tamanho do texto (' + d.length + ')', 'IndexSizeError');
    return d.substring(offset, offset + count);
  };
  M['CharacterData.appendData'] = function (data) { args(arguments.length, 1, 'appendData'); replaceData(this, this.data.length, 0, String(data)); };
  M['CharacterData.insertData'] = function (offset, data) { args(arguments.length, 2, 'insertData'); replaceData(this, offset, 0, String(data)); };
  M['CharacterData.deleteData'] = function (offset, count) { args(arguments.length, 2, 'deleteData'); replaceData(this, offset, count, ''); };
  M['CharacterData.replaceData'] = function (offset, count, data) { args(arguments.length, 3, 'replaceData'); replaceData(this, offset, count, String(data)); };
  M['Text.splitText'] = function (offset) {
    args(arguments.length, 1, 'splitText');
    var d = this.data;
    offset = offset >>> 0;
    if (offset > d.length) throw domErr('O deslocamento ' + offset + ' passa do tamanho do texto (' + d.length + ')', 'IndexSizeError');
    var nn = docOf(this).createTextNode(d.slice(offset)), p = this.parentNode;
    if (p) p.insertBefore(nn, this.nextSibling);
    /* Range vivos criados por aqui: os pontos que caem depois do corte vão para o nó novo (DOM 4.11, passos 7.2-7.5) */
    if (p) liveRanges.forEach(function (s) {
      if (s.sc === this && s.so > offset) { s.sc = nn; s.so -= offset; }
      if (s.ec === this && s.eo > offset) { s.ec = nn; s.eo -= offset; }
      if (p && s.sc === p && s.so === index(this) + 1) s.so++;
      if (p && s.ec === p && s.eo === index(this) + 1) s.eo++;
    }, this);
    replaceData(this, offset, d.length - offset, '');   /* passo 8: "replace data" com o resto */
    return nn;
  };

  /* ---------------------------------------------------------------- Element */
  function nsOfPrefix(el, pf) {
    if (pf === null) return null;
    if (pf === 'xlink') return XLINK;
    if (pf === 'xml') return XML;
    if (pf === 'xmlns') return XMLNS;
    return locateNS(el, pf);
  }
  function attrNS(el, ns, local) {
    ns = optStr(ns); local = String(local);
    var a = el.attributes;
    for (var i = 0; i < a.length; i++) {
      var nm = a[i].name, c = nm.indexOf(':'), ln = c < 0 ? nm : nm.slice(c + 1);
      var ans = nm === 'xmlns' ? XMLNS : nsOfPrefix(el, c < 0 ? null : nm.slice(0, c));
      if (ln === local && ans === ns) return a[i];
    }
    return null;
  }
  M['Element.getAttributeNames'] = function () { var a = this.attributes, r = []; for (var i = 0; i < a.length; i++) r.push(a[i].name); return r; };
  M['Element.hasAttributes'] = function () { return this.attributes.length > 0; };
  M['Element.getAttributeNS'] = function (ns, local) { args(arguments.length, 2, 'getAttributeNS'); var a = attrNS(this, ns, local); return a ? a.value : null; };
  M['Element.hasAttributeNS'] = function (ns, local) { args(arguments.length, 2, 'hasAttributeNS'); return !!attrNS(this, ns, local); };
  M['Element.removeAttributeNS'] = function (ns, local) { args(arguments.length, 2, 'removeAttributeNS'); var a = attrNS(this, ns, local); if (a) this.removeAttribute(a.name); };
  M['Element.getAttributeNodeNS'] = function (ns, local) { args(arguments.length, 2, 'getAttributeNodeNS'); var a = attrNS(this, ns, local); return a ? this.getAttributeNode(a.name) : null; };
  M['Element.setAttributeNS'] = function (ns, qname, value) {
    args(arguments.length, 3, 'setAttributeNS');
    qname = String(qname); ns = optStr(ns);
    var c = qname.indexOf(':'), pf = c < 0 ? null : qname.slice(0, c), local = c < 0 ? qname : qname.slice(c + 1);
    /* "validate and extract" (DOM 1.4) */
    if ((pf !== null && ns === null) || (pf === 'xml' && ns !== XML) ||
        ((qname === 'xmlns' || pf === 'xmlns') !== (ns === XMLNS)))
      throw domErr("setAttributeNS: o nome '" + qname + "' não combina com o namespace", 'NamespaceError');
    var a = attrNS(this, ns, local);
    this.setAttribute(a ? a.name : qname, String(value));
  };
  M['Element.getElementsByTagNameNS'] = function (ns, local) { args(arguments.length, 2, 'getElementsByTagNameNS'); return this.getElementsByTagName(String(local)); };
  M['Document.getElementsByTagNameNS'] = M['Element.getElementsByTagNameNS'];
  M['Element.webkitMatchesSelector'] = function (s) { return this.matches(s); };
  function rectList(a) {
    var L = G.DOMRectList;
    if (L) Object.setPrototypeOf(a, L.prototype);
    return a;
  }
  function hasBox(el) {
    if (!el.isConnected) return false;
    var d = G.getComputedStyle(el).display;
    return d !== 'none' && d !== 'contents';
  }
  M['Element.getClientRects'] = function () { return rectList(hasBox(this) ? [this.getBoundingClientRect()] : []); };
  function scrollArgs(el, a, rel, what) {
    var x, y;
    if (a.length === 1) {
      if (a[0] === null || a[0] === undefined) return;
      if (typeof a[0] !== 'object') throw new TypeError(what + ": o valor não é do tipo 'ScrollToOptions'");
      x = a[0].left; y = a[0].top;
    } else if (a.length >= 2) { x = a[0]; y = a[1]; }
    function fin(v) { v = +v; return isFinite(v) ? v : 0; }
    if (x !== undefined) el.scrollLeft = rel ? el.scrollLeft + fin(x) : fin(x);
    if (y !== undefined) el.scrollTop = rel ? el.scrollTop + fin(y) : fin(y);
  }
  M['Element.scroll'] = function () { scrollArgs(this, arguments, false, 'scroll'); };
  M['Element.scrollTo'] = function () { scrollArgs(this, arguments, false, 'scrollTo'); };
  M['Element.scrollBy'] = function () { scrollArgs(this, arguments, true, 'scrollBy'); };
  M['Element.checkVisibility'] = function (o) {
    o = o || {};
    if (!hasBox(this)) return false;
    for (var e = this; e && e.nodeType === ELEMENT; e = e.parentElement) {
      var s = G.getComputedStyle(e);
      if (s.display === 'none') return false;
      if (e !== this && s.contentVisibility === 'hidden') return false;
      if ((o.checkOpacity || o.opacityProperty) && s.opacity === '0') return false;
    }
    if ((o.checkVisibilityCSS || o.visibilityProperty) && G.getComputedStyle(this).visibility !== 'visible') return false;
    return true;
  };
  var captures = new WeakMap();
  M['Element.setPointerCapture'] = function (id) {
    args(arguments.length, 1, 'setPointerCapture');
    if (!this.isConnected) throw domErr('setPointerCapture: o elemento não está no documento', 'InvalidStateError');
    var s = captures.get(this);
    if (!s) captures.set(this, s = new Set());
    s.add(+id);
  };
  M['Element.releasePointerCapture'] = function (id) { args(arguments.length, 1, 'releasePointerCapture'); var s = captures.get(this); if (s) s.delete(+id); };
  M['Element.hasPointerCapture'] = function (id) { args(arguments.length, 1, 'hasPointerCapture'); var s = captures.get(this); return !!s && s.has(+id); };
  M['Element.requestFullscreen'] = function () { return Promise.reject(new TypeError('Tela cheia não é permitida para páginas no Horizonte')); };
  M['Element.requestPointerLock'] = function () { return Promise.reject(domErr('Pointer lock não é suportado', 'NotSupportedError')); };
  M['Element.getHTML'] = function () { return this.innerHTML; };
  M['Element.setHTMLUnsafe'] = function (html) { args(arguments.length, 1, 'setHTMLUnsafe'); this.innerHTML = String(html); };
  M['ShadowRoot.getHTML'] = M['Element.getHTML'];
  M['ShadowRoot.setHTMLUnsafe'] = M['Element.setHTMLUnsafe'];

  /* ---------------------------------------------------------------- Document */
  M['Document.importNode'] = function (node, deep) {
    args(arguments.length, 1, 'importNode');
    needNode(node, 'importNode');
    if (node.nodeType === DOC || node instanceof G.ShadowRoot) throw domErr('importNode: não se importa um documento', 'NotSupportedError');
    if (deep && typeof deep === 'object') deep = !deep.selfOnly;
    return node.cloneNode(!!deep);
  };
  M['Document.adoptNode'] = function (node) {
    args(arguments.length, 1, 'adoptNode');
    needNode(node, 'adoptNode');
    if (node.nodeType === DOC) throw domErr('adoptNode: não se adota um documento', 'NotSupportedError');
    if (G.ShadowRoot && node instanceof G.ShadowRoot) throw domErr('adoptNode: não se adota uma raiz de sombra', 'HierarchyRequestError');
    if (node.parentNode) node.parentNode.removeChild(node);
    return node;
  };
  M['Document.createAttribute'] = function (name) {
    args(arguments.length, 1, 'createAttribute');
    name = String(name);
    if (!/^[^\s"'>\/=\0]+$/.test(name)) throw domErr("createAttribute: '" + name + "' não é um nome válido", 'InvalidCharacterError');
    var e = this.createElement('div');
    e.setAttribute(name.toLowerCase(), '');
    var a = e.getAttributeNode(name.toLowerCase());
    if (e.removeAttributeNode) e.removeAttributeNode(a);
    return a;
  };
  M['Document.createAttributeNS'] = function (ns, qname) { args(arguments.length, 2, 'createAttributeNS'); return M['Document.createAttribute'].call(this, qname); };
  M['Document.createCDATASection'] = function (data) {
    args(arguments.length, 1, 'createCDATASection');
    if (G.HTMLDocument && this instanceof G.HTMLDocument) throw domErr('createCDATASection: documentos HTML não têm seções CDATA', 'NotSupportedError');
    return this.createTextNode(String(data));
  };
  var EVMAP = { event: 'Event', events: 'Event', htmlevents: 'Event', svgevents: 'Event', customevent: 'CustomEvent',
                uievent: 'UIEvent', uievents: 'UIEvent', mouseevent: 'MouseEvent', mouseevents: 'MouseEvent',
                keyboardevent: 'KeyboardEvent', focusevent: 'FocusEvent', compositionevent: 'CompositionEvent',
                textevent: 'CompositionEvent', messageevent: 'MessageEvent', storageevent: 'StorageEvent',
                touchevent: 'TouchEvent', hashchangeevent: 'HashChangeEvent', dragevent: 'DragEvent',
                beforeunloadevent: 'BeforeUnloadEvent', devicemotionevent: 'DeviceMotionEvent',
                deviceorientationevent: 'DeviceOrientationEvent' };
  M['Document.createEvent'] = function (iface) {
    args(arguments.length, 1, 'createEvent');
    var c = EVMAP[String(iface).toLowerCase()], C = c && G[c];
    if (!C) throw domErr("createEvent: a interface '" + iface + "' não é suportada", 'NotSupportedError');
    var e;
    try { e = new C(''); } catch (x) { e = new G.Event(''); Object.setPrototypeOf(e, C.prototype); }
    return e;
  };
  M['Document.execCommand'] = function () { return false; };
  M['Document.queryCommandSupported'] = function () { return false; };
  M['Document.queryCommandEnabled'] = function () { return false; };
  M['Document.queryCommandState'] = function () { return false; };
  M['Document.queryCommandIndeterm'] = function () { return false; };
  M['Document.queryCommandValue'] = function () { return ''; };
  M['Document.exitFullscreen'] = function () { return Promise.reject(new TypeError('O documento não está em tela cheia')); };
  M['Document.exitPointerLock'] = function () {};
  M['Document.fullscreenElement'] = function () { return null; };
  M['Document.fullscreenEnabled'] = function () { return false; };
  M['Document.fullscreen'] = function () { return false; };
  M['Document.pointerLockElement'] = function () { return null; };
  M['Document.pictureInPictureEnabled'] = function () { return false; };
  M['Document.pictureInPictureElement'] = function () { return null; };
  function CaretPosition() { illegal(); }
  tag(CaretPosition, 'CaretPosition');
  M['Document.caretPositionFromPoint'] = function (x, y) {
    args(arguments.length, 2, 'caretPositionFromPoint');
    var e = this.elementFromPoint(x, y);
    if (!e) return null;
    var c = Object.create(CaretPosition.prototype);
    Object.defineProperties(c, {
      offsetNode: { value: e.firstChild && isText(e.firstChild) ? e.firstChild : e, enumerable: true },
      offset: { value: 0, enumerable: true },
      getClientRect: { value: function () { var r = e.getBoundingClientRect(); return new G.DOMRect(r.left, r.top, 0, r.height); } }
    });
    return c;
  };
  M['Document.caretRangeFromPoint'] = function (x, y) {
    var c = M['Document.caretPositionFromPoint'].call(this, x, y);
    if (!c) return null;
    var r = this.createRange();
    r.setStart(c.offsetNode, 0);
    return r;
  };

  /* ---------------------------------------------------------------- NodeFilter, TreeWalker, NodeIterator (DOM 6) */
  var NodeFilter = {
    FILTER_ACCEPT: 1, FILTER_REJECT: 2, FILTER_SKIP: 3, SHOW_ALL: 0xFFFFFFFF, SHOW_ELEMENT: 0x1, SHOW_ATTRIBUTE: 0x2,
    SHOW_TEXT: 0x4, SHOW_CDATA_SECTION: 0x8, SHOW_ENTITY_REFERENCE: 0x10, SHOW_ENTITY: 0x20,
    SHOW_PROCESSING_INSTRUCTION: 0x40, SHOW_COMMENT: 0x80, SHOW_DOCUMENT: 0x100, SHOW_DOCUMENT_TYPE: 0x200,
    SHOW_DOCUMENT_FRAGMENT: 0x400, SHOW_NOTATION: 0x800
  };
  var ACCEPT = 1, REJECT = 2, SKIP = 3;
  /* "filter" (DOM 6): whatToShow, depois o filtro do script (função ou objeto com acceptNode) */
  function runFilter(s, node) {
    if (s.active) throw domErr('O filtro chamou o próprio percurso', 'InvalidStateError');
    if (!(s.what & (1 << (node.nodeType - 1)))) return SKIP;
    if (s.filter === null) return ACCEPT;
    s.active = true;
    try {
      var f = s.filter, r;
      if (typeof f === 'function') r = f(node);
      else {
        var m = f.acceptNode;
        if (typeof m !== 'function') throw new TypeError('NodeFilter: acceptNode não é uma função');
        r = m.call(f, node);
      }
      return (r >>> 0) & 0xFFFF;
    } finally { s.active = false; }
  }
  function travState(root, what, filter) {
    needNode(root, 'createTreeWalker');
    return { root: root, what: what === undefined ? 0xFFFFFFFF : what >>> 0, filter: filter === undefined ? null : filter, active: false };
  }
  var TW = new WeakMap();
  function TreeWalker() { illegal(); }
  tag(TreeWalker, 'TreeWalker');
  function tw(o) { return slot(TW, o, 'TreeWalker'); }
  function twChildren(w, first) {
    var s = tw(w), node = first ? s.cur.firstChild : s.cur.lastChild;
    while (node) {
      var r = runFilter(s, node);
      if (r === ACCEPT) { s.cur = node; return node; }
      if (r === SKIP) {
        var child = first ? node.firstChild : node.lastChild;
        if (child) { node = child; continue; }
      }
      while (node) {
        var sib = first ? node.nextSibling : node.previousSibling;
        if (sib) { node = sib; break; }
        var par = node.parentNode;
        if (!par || par === s.root || par === s.cur) return null;
        node = par;
      }
    }
    return null;
  }
  function twSiblings(w, next) {
    var s = tw(w), node = s.cur;
    if (node === s.root) return null;
    for (;;) {
      var sib = next ? node.nextSibling : node.previousSibling;
      while (sib) {
        node = sib;
        var r = runFilter(s, node);
        if (r === ACCEPT) { s.cur = node; return node; }
        sib = next ? node.firstChild : node.lastChild;
        if (r === REJECT || !sib) sib = next ? node.nextSibling : node.previousSibling;
      }
      node = node.parentNode;
      if (!node || node === s.root) return null;
      if (runFilter(s, node) === ACCEPT) return null;
    }
  }
  defs(TreeWalker.prototype, {
    get root() { return tw(this).root; },
    get whatToShow() { return tw(this).what; },
    get filter() { return tw(this).filter; },
    get currentNode() { return tw(this).cur; },
    set currentNode(n) { tw(this).cur = needNode(n, 'currentNode'); },
    parentNode: function () {
      var s = tw(this), node = s.cur;
      while (node && node !== s.root) {
        node = node.parentNode;
        if (node && runFilter(s, node) === ACCEPT) { s.cur = node; return node; }
      }
      return null;
    },
    firstChild: function () { return twChildren(this, true); },
    lastChild: function () { return twChildren(this, false); },
    nextSibling: function () { return twSiblings(this, true); },
    previousSibling: function () { return twSiblings(this, false); },
    previousNode: function () {
      var s = tw(this), node = s.cur;
      while (node !== s.root) {
        var sib = node.previousSibling;
        while (sib) {
          node = sib;
          var r = runFilter(s, node);
          while (r !== REJECT && node.lastChild) { node = node.lastChild; r = runFilter(s, node); }
          if (r === ACCEPT) { s.cur = node; return node; }
          sib = node.previousSibling;
        }
        if (node === s.root || !node.parentNode) return null;
        node = node.parentNode;
        if (runFilter(s, node) === ACCEPT) { s.cur = node; return node; }
      }
      return null;
    },
    nextNode: function () {
      var s = tw(this), node = s.cur, r = ACCEPT;
      for (;;) {
        while (r !== REJECT && node.firstChild) {
          node = node.firstChild;
          r = runFilter(s, node);
          if (r === ACCEPT) { s.cur = node; return node; }
        }
        var sib = null, tmp = node;
        while (tmp) {
          if (tmp === s.root) return null;
          sib = tmp.nextSibling;
          if (sib) { node = sib; break; }
          tmp = tmp.parentNode;
        }
        if (!sib) return null;
        r = runFilter(s, node);
        if (r === ACCEPT) { s.cur = node; return node; }
      }
    }
  });
  M['Document.createTreeWalker'] = function (root, what, filter) {
    args(arguments.length, 1, 'createTreeWalker');
    var s = travState(root, what, filter), w = Object.create(TreeWalker.prototype);
    s.cur = root;
    TW.set(w, s);
    return w;
  };
  var NI = new WeakMap();
  function NodeIterator() { illegal(); }
  tag(NodeIterator, 'NodeIterator');
  function ni(o) { return slot(NI, o, 'NodeIterator'); }
  function niTraverse(it, next) {
    var s = ni(it), node = s.ref, before = s.before;
    for (;;) {
      if (next) {
        if (!before) { node = following(node, s.root); if (!node) return null; }
        else before = false;
      } else {
        if (before) { node = preceding(node, s.root); if (!node) return null; }
        else before = true;
      }
      if (runFilter(s, node) === ACCEPT) break;
    }
    s.ref = node; s.before = before;
    return node;
  }
  defs(NodeIterator.prototype, {
    get root() { return ni(this).root; },
    get referenceNode() { return ni(this).ref; },
    get pointerBeforeReferenceNode() { return ni(this).before; },
    get whatToShow() { return ni(this).what; },
    get filter() { return ni(this).filter; },
    nextNode: function () { return niTraverse(this, true); },
    previousNode: function () { return niTraverse(this, false); },
    detach: function () {}
  });
  M['Document.createNodeIterator'] = function (root, what, filter) {
    args(arguments.length, 1, 'createNodeIterator');
    var s = travState(root, what, filter), it = Object.create(NodeIterator.prototype);
    s.ref = root; s.before = true;
    NI.set(it, s);
    liveIters.add(s);
    N.watch(1);
    return it;
  };
  var liveIters = new Set();
  /* "NodeIterator pre-removing steps" (DOM 6.1) */
  function niPreRemove(s, node) {
    if (!node.contains(s.ref) || node.contains(s.root)) return;
    if (s.before) {
      var x = node, next = null;
      while (x && x !== s.root) { if (x.nextSibling) { next = x.nextSibling; break; } x = x.parentNode; }
      if (next) { s.ref = next; return; }
      s.before = false;
    }
    var ps = node.previousSibling;
    if (!ps) { s.ref = node.parentNode; return; }
    while (ps.lastChild) ps = ps.lastChild;
    s.ref = ps;
  }
  /* chamados pelo C (js_dom.c) com o nó ainda no pai, e logo depois de inserido */
  M._removing = function (node) {
    var par = node.parentNode;
    if (!par) return;
    var idx = index(node);
    liveRanges.forEach(function (s) {   /* DOM 4.2.3, "removing steps" dos Range vivos */
      if (node.contains(s.sc)) { s.sc = par; s.so = idx; }
      if (node.contains(s.ec)) { s.ec = par; s.eo = idx; }
      if (s.sc === par && s.so > idx) s.so--;
      if (s.ec === par && s.eo > idx) s.eo--;
    });
    liveIters.forEach(function (s) { niPreRemove(s, node); });
  };
  M._inserted = function (node) {
    var par = node.parentNode;
    if (!par || !liveRanges.size) return;
    var idx = index(node);
    liveRanges.forEach(function (s) {   /* DOM 4.2.3, "insert": os pontos depois do índice andam um */
      if (s.sc === par && s.so > idx) s.so++;
      if (s.ec === par && s.eo > idx) s.eo++;
    });
  };

  /* ---------------------------------------------------------------- AbstractRange, StaticRange, Range (DOM 5) */
  var RS = new WeakMap(), liveRanges = new Set();
  function rs(o) { return slot(RS, o, 'Range'); }
  function AbstractRange() { illegal(); }
  tag(AbstractRange, 'AbstractRange');
  defs(AbstractRange.prototype, {
    get startContainer() { return rs(this).sc; },
    get startOffset() { return rs(this).so; },
    get endContainer() { return rs(this).ec; },
    get endOffset() { return rs(this).eo; },
    get collapsed() { var s = rs(this); return s.sc === s.ec && s.so === s.eo; }
  });
  function StaticRange(init) {
    needNew(this, StaticRange, 'StaticRange');
    if (!init || typeof init !== 'object') throw new TypeError('StaticRange: o argumento não é um StaticRangeInit');
    ['startContainer', 'startOffset', 'endContainer', 'endOffset'].forEach(function (k) {
      if (init[k] === undefined) throw new TypeError("StaticRange: falta o membro obrigatório '" + k + "'");
    });
    var sc = needNode(init.startContainer, 'StaticRange'), ec = needNode(init.endContainer, 'StaticRange');
    if (sc.nodeType === DOCTYPE || sc.nodeType === ATTR || ec.nodeType === DOCTYPE || ec.nodeType === ATTR)
      throw domErr('StaticRange: o contêiner não pode ser DocumentType nem Attr', 'InvalidNodeTypeError');
    RS.set(this, { sc: sc, so: init.startOffset >>> 0, ec: ec, eo: init.endOffset >>> 0 });
  }
  StaticRange.prototype = Object.create(AbstractRange.prototype, { constructor: { value: StaticRange, writable: true, configurable: true } });
  tag(StaticRange, 'StaticRange');
  function Range() {
    needNew(this, Range, 'Range');
    var s = { sc: document, so: 0, ec: document, eo: 0 };
    RS.set(this, s);
    liveRanges.add(s);
    N.watch(1);
  }
  Range.prototype = Object.create(AbstractRange.prototype, { constructor: { value: Range, writable: true, configurable: true } });
  tag(Range, 'Range');
  consts(Range, { START_TO_START: 0, START_TO_END: 1, END_TO_END: 2, END_TO_START: 3 });
  function newRange(doc) { var r = new Range(), s = rs(r); s.sc = s.ec = doc; return r; }
  function setBP(r, node, offset, start, what) {
    needNode(node, what);
    if (node.nodeType === DOCTYPE) throw domErr(what + ': o nó é um DocumentType', 'InvalidNodeTypeError');
    offset = offset >>> 0;
    if (offset > nodeLength(node)) throw domErr(what + ': o deslocamento ' + offset + ' passa do tamanho do nó', 'IndexSizeError');
    var s = rs(r), other = rootOf(node) !== rootOf(s.sc);
    if (start) {
      if (other || cmpBP(node, offset, s.ec, s.eo) > 0) { s.ec = node; s.eo = offset; }
      s.sc = node; s.so = offset;
    } else {
      if (other || cmpBP(node, offset, s.sc, s.so) < 0) { s.sc = node; s.so = offset; }
      s.ec = node; s.eo = offset;
    }
    selChanged(r);
  }
  function parentOf(node, what) {
    var p = needNode(node, what).parentNode;
    if (!p) throw domErr(what + ': o nó não tem pai', 'InvalidNodeTypeError');
    return p;
  }
  function contained(node, s) {
    return rootOf(node) === rootOf(s.sc) && cmpBP(node, 0, s.sc, s.so) > 0 && cmpBP(node, nodeLength(node), s.ec, s.eo) < 0;
  }
  function partial(node, s) { return inclAnc(node, s.sc) !== inclAnc(node, s.ec); }
  function common(s) { var c = s.sc; while (!inclAnc(c, s.ec)) c = c.parentNode; return c; }
  function cloneCD(n, data) { var c = n.cloneNode(false); c.data = data; return c; }
  /* extrair (move) ou clonar (DOM 5.5, "extract" e "clone the contents") */
  function contents(r, s, move) {
    var doc = docOf(s.sc), frag = doc.createDocumentFragment();
    if (s.sc === s.ec && s.so === s.eo) return frag;
    var oSN = s.sc, oSO = s.so, oEN = s.ec, oEO = s.eo;
    if (oSN === oEN && isCD(oSN)) {
      frag.appendChild(cloneCD(oSN, oSN.data.substring(oSO, oEO)));
      if (move) replaceData(oSN, oSO, oEO - oSO, '');
      return frag;
    }
    var ca = oSN;
    while (!inclAnc(ca, oEN)) ca = ca.parentNode;
    var firstP = null, lastP = null, ch = kids(ca), inner = [];
    if (!inclAnc(oSN, oEN)) for (var i = 0; i < ch.length; i++) if (partial(ch[i], s)) { firstP = ch[i]; break; }
    if (!inclAnc(oEN, oSN)) for (var j = ch.length - 1; j >= 0; j--) if (partial(ch[j], s)) { lastP = ch[j]; break; }
    for (var k = 0; k < ch.length; k++) if (contained(ch[k], s)) inner.push(ch[k]);
    for (var q = 0; q < inner.length; q++)
      if (inner[q].nodeType === DOCTYPE) throw domErr('O intervalo contém um DocumentType', 'HierarchyRequestError');
    var newNode, newOffset;
    if (move) {
      if (inclAnc(oSN, oEN)) { newNode = oSN; newOffset = oSO; }
      else {
        var ref = oSN;
        while (ref.parentNode && !inclAnc(ref.parentNode, oEN)) ref = ref.parentNode;
        newNode = ref.parentNode; newOffset = index(ref) + 1;
      }
    }
    if (firstP && isCD(firstP)) {
      frag.appendChild(cloneCD(oSN, oSN.data.substring(oSO)));
      if (move) replaceData(oSN, oSO, nodeLength(oSN) - oSO, '');
    } else if (firstP) {
      var c1 = firstP.cloneNode(false);
      frag.appendChild(c1);
      c1.appendChild(contents(null, { sc: oSN, so: oSO, ec: firstP, eo: nodeLength(firstP) }, move));
    }
    for (var m = 0; m < inner.length; m++) frag.appendChild(move ? inner[m] : inner[m].cloneNode(true));
    if (lastP && isCD(lastP)) {
      frag.appendChild(cloneCD(oEN, oEN.data.substring(0, oEO)));
      if (move) replaceData(oEN, 0, oEO, '');
    } else if (lastP) {
      var c2 = lastP.cloneNode(false);
      frag.appendChild(c2);
      c2.appendChild(contents(null, { sc: lastP, so: 0, ec: oEN, eo: oEO }, move));
    }
    if (move && r) { s.sc = s.ec = newNode; s.so = s.eo = newOffset; }
    return frag;
  }
  function rectOf(e) { return e && e.getBoundingClientRect ? e.getBoundingClientRect() : null; }
  function rangeRects(s) {
    var out = [];
    function add(n) {
      var e = n.nodeType === ELEMENT ? n : n.parentElement;
      if (!e || !hasBox(e)) return;
      var r = e.getBoundingClientRect();
      if (r.width || r.height) out.push(r);
    }
    if (s.sc === s.ec && s.so === s.eo) {
      var r0 = rectOf(s.sc.nodeType === ELEMENT ? s.sc : s.sc.parentElement);
      if (r0) out.push(new G.DOMRect(r0.left, r0.top, 0, r0.height));
      return out;
    }
    var ca = common(s);
    if (isCD(s.sc)) add(s.sc);
    for (var n = ca.firstChild ? ca.firstChild : null; n; n = following(n, ca)) {
      if (!contained(n, s)) continue;
      if (n.nodeType === ELEMENT) { add(n); var l = n; while (l.lastChild) l = l.lastChild; n = l; }
      else if (isText(n)) add(n);
    }
    if (isCD(s.ec) && s.ec !== s.sc) add(s.ec);
    return out;
  }
  defs(Range.prototype, {
    get commonAncestorContainer() { return common(rs(this)); },
    setStart: function (node, offset) { args(arguments.length, 2, 'setStart'); setBP(this, node, offset, true, 'setStart'); },
    setEnd: function (node, offset) { args(arguments.length, 2, 'setEnd'); setBP(this, node, offset, false, 'setEnd'); },
    setStartBefore: function (node) { var p = parentOf(node, 'setStartBefore'); setBP(this, p, index(node), true, 'setStartBefore'); },
    setStartAfter: function (node) { var p = parentOf(node, 'setStartAfter'); setBP(this, p, index(node) + 1, true, 'setStartAfter'); },
    setEndBefore: function (node) { var p = parentOf(node, 'setEndBefore'); setBP(this, p, index(node), false, 'setEndBefore'); },
    setEndAfter: function (node) { var p = parentOf(node, 'setEndAfter'); setBP(this, p, index(node) + 1, false, 'setEndAfter'); },
    collapse: function (toStart) {
      var s = rs(this);
      if (toStart) { s.ec = s.sc; s.eo = s.so; } else { s.sc = s.ec; s.so = s.eo; }
      selChanged(this);
    },
    selectNode: function (node) {
      var p = parentOf(node, 'selectNode'), i = index(node), s = rs(this);
      s.sc = s.ec = p; s.so = i; s.eo = i + 1;
      selChanged(this);
    },
    selectNodeContents: function (node) {
      needNode(node, 'selectNodeContents');
      if (node.nodeType === DOCTYPE) throw domErr('selectNodeContents: o nó é um DocumentType', 'InvalidNodeTypeError');
      var s = rs(this);
      s.sc = s.ec = node; s.so = 0; s.eo = nodeLength(node);
      selChanged(this);
    },
    compareBoundaryPoints: function (how, src) {
      args(arguments.length, 2, 'compareBoundaryPoints');
      how = (how >>> 0) & 0xFFFF;
      if (how > 3) throw domErr('compareBoundaryPoints: modo inválido', 'NotSupportedError');
      var a = rs(this), b = rs(src);
      if (rootOf(a.sc) !== rootOf(b.sc)) throw domErr('compareBoundaryPoints: intervalos em árvores diferentes', 'WrongDocumentError');
      switch (how) {
        case 0: return cmpBP(a.sc, a.so, b.sc, b.so);
        case 1: return cmpBP(a.ec, a.eo, b.sc, b.so);
        case 2: return cmpBP(a.ec, a.eo, b.ec, b.eo);
        default: return cmpBP(a.sc, a.so, b.ec, b.eo);
      }
    },
    deleteContents: function () {
      var s = rs(this);
      if (s.sc === s.ec && s.so === s.eo) return;
      var oSN = s.sc, oSO = s.so, oEN = s.ec, oEO = s.eo;
      if (oSN === oEN && isCD(oSN)) { replaceData(oSN, oSO, oEO - oSO, ''); selChanged(this); return; }
      var ca = common(s), rm = [];
      for (var n = following(ca, ca); n; n = following(n, ca))
        if (contained(n, s) && !(n.parentNode && contained(n.parentNode, s))) rm.push(n);
      var newNode, newOffset;
      if (inclAnc(oSN, oEN)) { newNode = oSN; newOffset = oSO; }
      else {
        var ref = oSN;
        while (ref.parentNode && !inclAnc(ref.parentNode, oEN)) ref = ref.parentNode;
        newNode = ref.parentNode; newOffset = index(ref) + 1;
      }
      if (isCD(oSN)) replaceData(oSN, oSO, nodeLength(oSN) - oSO, '');
      for (var i = 0; i < rm.length; i++) if (rm[i].parentNode) rm[i].parentNode.removeChild(rm[i]);
      if (isCD(oEN)) replaceData(oEN, 0, oEO, '');
      s.sc = s.ec = newNode; s.so = s.eo = newOffset;
      selChanged(this);
    },
    extractContents: function () { var f = contents(this, rs(this), true); selChanged(this); return f; },
    cloneContents: function () { return contents(null, rs(this), false); },
    insertNode: function (node) {
      args(arguments.length, 1, 'insertNode');
      needNode(node, 'insertNode');
      var s = rs(this), st = s.sc;
      if (st.nodeType === PI || st.nodeType === COMMENT || (isText(st) && !st.parentNode) || st === node)
        throw domErr('insertNode: não se insere nesse ponto', 'HierarchyRequestError');
      var ref = isText(st) ? st : childAt(st, s.so), parent = ref ? ref.parentNode : st;
      if (isText(st)) ref = st.splitText(s.so);
      if (node === ref) ref = ref.nextSibling;
      if (node.parentNode) node.parentNode.removeChild(node);
      var newOffset = (ref ? index(ref) : nodeLength(parent)) + (node.nodeType === FRAG ? nodeLength(node) : 1);
      parent.insertBefore(node, ref);
      if (s.sc === s.ec && s.so === s.eo) { s.ec = parent; s.eo = newOffset; }
      selChanged(this);
    },
    surroundContents: function (np) {
      args(arguments.length, 1, 'surroundContents');
      needNode(np, 'surroundContents');
      var s = rs(this), ca = common(s);
      for (var n = following(ca, ca); n; n = following(n, ca))
        if (!isText(n) && partial(n, s)) throw domErr('surroundContents: o intervalo corta um elemento ao meio', 'InvalidStateError');
      if (np.nodeType === DOC || np.nodeType === DOCTYPE || np.nodeType === FRAG)
        throw domErr('surroundContents: tipo de nó inválido', 'InvalidNodeTypeError');
      var frag = this.extractContents();
      while (np.firstChild) np.removeChild(np.firstChild);
      this.insertNode(np);
      np.appendChild(frag);
      this.selectNode(np);
    },
    cloneRange: function () { var s = rs(this), r = new Range(), t = rs(r); t.sc = s.sc; t.so = s.so; t.ec = s.ec; t.eo = s.eo; return r; },
    detach: function () {},
    isPointInRange: function (node, offset) {
      args(arguments.length, 2, 'isPointInRange');
      var s = rs(this);
      needNode(node, 'isPointInRange');
      if (rootOf(node) !== rootOf(s.sc)) return false;
      if (node.nodeType === DOCTYPE) throw domErr('isPointInRange: o nó é um DocumentType', 'InvalidNodeTypeError');
      offset = offset >>> 0;
      if (offset > nodeLength(node)) throw domErr('isPointInRange: deslocamento fora do nó', 'IndexSizeError');
      return cmpBP(node, offset, s.sc, s.so) >= 0 && cmpBP(node, offset, s.ec, s.eo) <= 0;
    },
    comparePoint: function (node, offset) {
      args(arguments.length, 2, 'comparePoint');
      var s = rs(this);
      needNode(node, 'comparePoint');
      if (rootOf(node) !== rootOf(s.sc)) throw domErr('comparePoint: o nó está em outra árvore', 'WrongDocumentError');
      if (node.nodeType === DOCTYPE) throw domErr('comparePoint: o nó é um DocumentType', 'InvalidNodeTypeError');
      offset = offset >>> 0;
      if (offset > nodeLength(node)) throw domErr('comparePoint: deslocamento fora do nó', 'IndexSizeError');
      if (cmpBP(node, offset, s.sc, s.so) < 0) return -1;
      if (cmpBP(node, offset, s.ec, s.eo) > 0) return 1;
      return 0;
    },
    intersectsNode: function (node) {
      args(arguments.length, 1, 'intersectsNode');
      var s = rs(this);
      needNode(node, 'intersectsNode');
      if (rootOf(node) !== rootOf(s.sc)) return false;
      var p = node.parentNode;
      if (!p) return true;
      var i = index(node);
      return cmpBP(p, i, s.ec, s.eo) < 0 && cmpBP(p, i + 1, s.sc, s.so) > 0;
    },
    toString: function () {
      var s = rs(this);
      if (s.sc === s.ec && isText(s.sc)) return s.sc.data.substring(s.so, s.eo);
      var out = '';
      if (isText(s.sc)) out += s.sc.data.substring(s.so);
      var ca = common(s);
      for (var n = following(ca, ca); n; n = following(n, ca)) if (isText(n) && contained(n, s)) out += n.data;
      if (isText(s.ec)) out += s.ec.data.substring(0, s.eo);
      return out;
    },
    getClientRects: function () { return rectList(rangeRects(rs(this))); },
    getBoundingClientRect: function () {
      var a = rangeRects(rs(this));
      if (!a.length) return new G.DOMRect(0, 0, 0, 0);
      var l = Infinity, t = Infinity, r = -Infinity, b = -Infinity;
      a.forEach(function (x) { l = Math.min(l, x.left); t = Math.min(t, x.top); r = Math.max(r, x.right); b = Math.max(b, x.bottom); });
      return new G.DOMRect(l, t, r - l, b - t);
    },
    /* scripts do fragmento rodam quando ele entra no documento (DOM Parsing, "createContextualFragment"): cada
       <script> vira um criado por createElement, que o motor executa ao inserir */
    createContextualFragment: function (html) {
      args(arguments.length, 1, 'createContextualFragment');
      var s = rs(this), node = s.sc, doc = docOf(node);
      var el = node.nodeType === ELEMENT ? node : node.nodeType === DOC || node.nodeType === FRAG ? null : node.parentElement;
      var name = !el || el.localName === 'html' ? 'body' : el.localName;
      var ctx = doc.createElement(name);
      ctx.innerHTML = String(html);
      var f = doc.createDocumentFragment();
      while (ctx.firstChild) f.appendChild(ctx.firstChild);
      var ss = f.querySelectorAll('script');
      for (var i = 0; i < ss.length; i++) {
        var o = ss[i], n = doc.createElement('script'), at = o.attributes;
        for (var k = 0; k < at.length; k++) n.setAttribute(at[k].name, at[k].value);
        n.textContent = o.textContent;
        o.parentNode.replaceChild(n, o);
      }
      return f;
    }
  });
  M['Document.createRange'] = function () { return newRange(this); };

  /* ---------------------------------------------------------------- Selection (Selection API) */
  var SS = new WeakMap(), sels = new WeakMap();
  function Selection() { illegal(); }
  tag(Selection, 'Selection');
  function sl(o) { return slot(SS, o, 'Selection'); }
  function selOf(doc) {
    var s = sels.get(doc);
    if (!s) {
      s = Object.create(Selection.prototype);
      SS.set(s, { doc: doc, range: null, dir: 'none', pending: false });
      sels.set(doc, s);
    }
    return s;
  }
  var rangeSel = new WeakMap();   /* Range → estado da seleção que o usa */
  function notify(st) {
    if (st.pending) return;
    st.pending = true;
    later(function () {
      st.pending = false;
      try { st.doc.dispatchEvent(new G.Event('selectionchange')); } catch (e) {}
    });
  }
  function selChanged(r) { var st = r && rangeSel.get(r); if (st) notify(st); }
  function setRange(st, r, dir) {
    if (st.range) rangeSel.delete(st.range);
    st.range = r; st.dir = dir;
    if (r) rangeSel.set(r, st);
    notify(st);
  }
  function inDoc(st, node) { return rootOf(node) === st.doc; }
  function checkPoint(node, offset, what) {
    if (node.nodeType === DOCTYPE) throw domErr(what + ': o nó é um DocumentType', 'InvalidNodeTypeError');
    if ((offset >>> 0) > nodeLength(node)) throw domErr(what + ': deslocamento fora do nó', 'IndexSizeError');
  }
  function anchorOf(st) { if (!st.range) return null; var s = rs(st.range); return st.dir === 'backward' ? [s.ec, s.eo] : [s.sc, s.so]; }
  function focusOf(st) { if (!st.range) return null; var s = rs(st.range); return st.dir === 'backward' ? [s.sc, s.so] : [s.ec, s.eo]; }
  defs(Selection.prototype, {
    get anchorNode() { var a = anchorOf(sl(this)); return a ? a[0] : null; },
    get anchorOffset() { var a = anchorOf(sl(this)); return a ? a[1] : 0; },
    get focusNode() { var a = focusOf(sl(this)); return a ? a[0] : null; },
    get focusOffset() { var a = focusOf(sl(this)); return a ? a[1] : 0; },
    get isCollapsed() { var st = sl(this); return !st.range || st.range.collapsed; },
    get rangeCount() { return sl(this).range ? 1 : 0; },
    get type() { var st = sl(this); return !st.range ? 'None' : st.range.collapsed ? 'Caret' : 'Range'; },
    get direction() { var st = sl(this); return !st.range || st.range.collapsed ? 'none' : st.dir; },
    getRangeAt: function (i) {
      args(arguments.length, 1, 'getRangeAt');
      var st = sl(this);
      if ((i >>> 0) !== 0 || !st.range) throw domErr('getRangeAt: índice ' + i + ' fora da seleção', 'IndexSizeError');
      return st.range;
    },
    addRange: function (r) {
      args(arguments.length, 1, 'addRange');
      rs(r);
      var st = sl(this);
      if (!inDoc(st, r.startContainer) || st.range) return;
      setRange(st, r, 'forward');
    },
    removeRange: function (r) {
      args(arguments.length, 1, 'removeRange');
      var st = sl(this);
      if (r !== st.range) throw domErr('removeRange: o intervalo não está na seleção', 'NotFoundError');
      setRange(st, null, 'none');
    },
    removeAllRanges: function () { var st = sl(this); if (st.range) setRange(st, null, 'none'); },
    empty: function () { this.removeAllRanges(); },
    collapse: function (node, offset) {
      args(arguments.length, 1, 'collapse');
      var st = sl(this);
      if (node === null) { this.removeAllRanges(); return; }
      needNode(node, 'collapse');
      checkPoint(node, offset, 'collapse');
      if (!inDoc(st, node)) return;
      var r = newRange(st.doc);
      r.setStart(node, offset >>> 0);
      setRange(st, r, 'none');
    },
    setPosition: function (node, offset) { return this.collapse(node === undefined ? null : node, offset); },
    collapseToStart: function () {
      var st = sl(this);
      if (!st.range) throw domErr('collapseToStart: a seleção está vazia', 'InvalidStateError');
      var r = newRange(st.doc);
      r.setStart(st.range.startContainer, st.range.startOffset);
      setRange(st, r, 'none');
    },
    collapseToEnd: function () {
      var st = sl(this);
      if (!st.range) throw domErr('collapseToEnd: a seleção está vazia', 'InvalidStateError');
      var r = newRange(st.doc);
      r.setStart(st.range.endContainer, st.range.endOffset);
      setRange(st, r, 'none');
    },
    extend: function (node, offset) {
      args(arguments.length, 1, 'extend');
      var st = sl(this);
      needNode(node, 'extend');
      if (!st.range) throw domErr('extend: a seleção está vazia', 'InvalidStateError');
      if (!inDoc(st, node)) return;
      checkPoint(node, offset, 'extend');
      offset = offset >>> 0;
      var a = anchorOf(st), r = newRange(st.doc), back = cmpBP(node, offset, a[0], a[1]) < 0;
      if (back) { r.setStart(node, offset); r.setEnd(a[0], a[1]); }
      else { r.setStart(a[0], a[1]); r.setEnd(node, offset); }
      setRange(st, r, back ? 'backward' : 'forward');
    },
    setBaseAndExtent: function (an, ao, fn, fo) {
      args(arguments.length, 4, 'setBaseAndExtent');
      var st = sl(this);
      needNode(an, 'setBaseAndExtent'); needNode(fn, 'setBaseAndExtent');
      checkPoint(an, ao, 'setBaseAndExtent'); checkPoint(fn, fo, 'setBaseAndExtent');
      if (!inDoc(st, an) || !inDoc(st, fn)) return;
      ao = ao >>> 0; fo = fo >>> 0;
      var r = newRange(st.doc), back = cmpBP(fn, fo, an, ao) < 0;
      if (back) { r.setStart(fn, fo); r.setEnd(an, ao); } else { r.setStart(an, ao); r.setEnd(fn, fo); }
      setRange(st, r, back ? 'backward' : 'forward');
    },
    selectAllChildren: function (node) {
      args(arguments.length, 1, 'selectAllChildren');
      var st = sl(this);
      needNode(node, 'selectAllChildren');
      if (node.nodeType === DOCTYPE) throw domErr('selectAllChildren: o nó é um DocumentType', 'InvalidNodeTypeError');
      if (!inDoc(st, node)) return;
      var r = newRange(st.doc);
      r.selectNodeContents(node);
      setRange(st, r, 'forward');
    },
    deleteFromDocument: function () { var st = sl(this); if (st.range) st.range.deleteContents(); },
    containsNode: function (node, partialOk) {
      args(arguments.length, 1, 'containsNode');
      var st = sl(this);
      needNode(node, 'containsNode');
      if (!st.range || !inDoc(st, node)) return false;
      var s = rs(st.range), len = nodeLength(node);
      if (partialOk) return cmpBP(s.sc, s.so, node, len) <= 0 && cmpBP(s.ec, s.eo, node, 0) >= 0;
      return cmpBP(s.sc, s.so, node, 0) <= 0 && cmpBP(s.ec, s.eo, node, len) >= 0;
    },
    modify: function () {},
    getComposedRanges: function () {
      var st = sl(this);
      if (!st.range) return [];
      var s = rs(st.range);
      return [new StaticRange({ startContainer: s.sc, startOffset: s.so, endContainer: s.ec, endOffset: s.eo })];
    },
    toString: function () { var st = sl(this); return st.range ? st.range.toString() : ''; }
  });
  M['Document.getSelection'] = function () { return this.defaultView || this === document ? selOf(this) : null; };
  M['Window.getSelection'] = function () { return selOf(document); };

  /* ---------------------------------------------------------------- DOMImplementation (DOM 4.5.1) */
  var IMPL = new WeakMap(), impls = new WeakMap();
  function DOMImplementation() { illegal(); }
  tag(DOMImplementation, 'DOMImplementation');
  function escAttr(s) { return String(s).replace(/&/g, '&amp;').replace(/"/g, '&quot;').replace(/</g, '&lt;'); }
  defs(DOMImplementation.prototype, {
    createHTMLDocument: function (title) {
      slot(IMPL, this, 'DOMImplementation');
      var d = new G.DOMParser().parseFromString('<!DOCTYPE html><html><head></head><body></body></html>', 'text/html');
      if (title !== undefined) { var t = d.createElement('title'); t.textContent = String(title); d.head.appendChild(t); }
      return d;
    },
    createDocument: function (ns, qname, doctype) {
      args(arguments.length, 2, 'createDocument');
      slot(IMPL, this, 'DOMImplementation');
      qname = qname === null ? '' : String(qname);
      ns = optStr(ns);
      var c = qname.indexOf(':'), src;
      if (qname) {
        if (!/^[A-Za-z_][\w.\-]*(:[A-Za-z_][\w.\-]*)?$/.test(qname)) throw domErr("createDocument: '" + qname + "' não é um nome válido", 'InvalidCharacterError');
        if (c >= 0 && ns === null) throw domErr('createDocument: prefixo sem namespace', 'NamespaceError');
        src = '<' + qname + (ns !== null ? ' xmlns' + (c >= 0 ? ':' + qname.slice(0, c) : '') + '="' + escAttr(ns) + '"' : '') + '/>';
      } else src = '<x/>';
      var d = new G.DOMParser().parseFromString(src, 'application/xml');
      if (!qname && d.documentElement) d.removeChild(d.documentElement);
      return d;
    },
    createDocumentType: function (name, pub, sys) {
      args(arguments.length, 3, 'createDocumentType');
      slot(IMPL, this, 'DOMImplementation');
      name = String(name);
      if (/[\s\0>]/.test(name)) throw domErr("createDocumentType: '" + name + "' não é um nome válido", 'InvalidCharacterError');
      return document['\x01doctype'](name, String(pub), String(sys));
    },
    hasFeature: function () { return true; }
  });
  M['Document.constructor'] = function () {
    var d = new G.DOMParser().parseFromString('<x/>', 'application/xml');
    if (d.documentElement) d.removeChild(d.documentElement);
    /* o protótipo é o do new.target (Document ou uma subclasse), não o de XMLDocument */
    Object.setPrototypeOf(d, this && Object.getPrototypeOf(this) || G.Document.prototype);
    return d;
  };
  M['Document.implementation'] = function () {
    var i = impls.get(this);
    if (!i) { i = Object.create(DOMImplementation.prototype); IMPL.set(i, { doc: this }); impls.set(this, i); }
    return i;
  };

  /* ---------------------------------------------------------------- Option e Audio (HTML, "legacy factory functions") */
  function protoOf(tagName, iface) {
    var C = G[iface];
    return C && C.prototype ? C.prototype : Object.getPrototypeOf(document.createElement(tagName));
  }
  function Option(text, value, defaultSelected, selected) {
    needNew(this, Option, 'Option');
    var o = document.createElement('option');
    if (text !== undefined && String(text) !== '') o.appendChild(document.createTextNode(String(text)));
    if (value !== undefined) o.setAttribute('value', String(value));
    if (defaultSelected) o.setAttribute('selected', '');
    if (selected) o.selected = true;
    return o;
  }
  Option.prototype = protoOf('option', 'HTMLOptionElement');
  function Audio(src) {
    needNew(this, Audio, 'Audio');
    var a = document.createElement('audio');
    a.setAttribute('preload', 'auto');
    if (src !== undefined) a.setAttribute('src', String(src));
    return a;
  }
  Audio.prototype = protoOf('audio', 'HTMLAudioElement');

  /* ---------------------------------------------------------------- Web Animations (sem interpolação) */
  var TL = new WeakMap(), timelines = new WeakMap();
  function AnimationTimeline() { illegal(); }
  tag(AnimationTimeline, 'AnimationTimeline');
  defs(AnimationTimeline.prototype, {
    get currentTime() { var s = slot(TL, this, 'AnimationTimeline'); return G.performance.now() - s.origin; },
    get duration() { return null; }
  });
  function DocumentTimeline(opts) {
    needNew(this, DocumentTimeline, 'DocumentTimeline');
    TL.set(this, { origin: opts && +opts.originTime || 0 });
  }
  DocumentTimeline.prototype = Object.create(AnimationTimeline.prototype, { constructor: { value: DocumentTimeline, writable: true, configurable: true } });
  tag(DocumentTimeline, 'DocumentTimeline');
  function timelineOf(doc) {
    var t = timelines.get(doc);
    if (!t) { t = Object.create(DocumentTimeline.prototype); TL.set(t, { origin: 0 }); timelines.set(doc, t); }
    return t;
  }
  M['Document.timeline'] = function () { return timelineOf(this); };
  var KE = new WeakMap();
  function AnimationEffect() { illegal(); }
  tag(AnimationEffect, 'AnimationEffect');
  function timing(o, base) {
    var t = base ? Object.assign({}, base) : { delay: 0, endDelay: 0, fill: 'auto', iterationStart: 0, iterations: 1,
                                              duration: 'auto', direction: 'normal', easing: 'linear' };
    if (typeof o === 'number') o = { duration: o };
    if (!o || typeof o !== 'object') return t;
    ['delay', 'endDelay', 'iterationStart'].forEach(function (k) { if (o[k] !== undefined) t[k] = +o[k] || 0; });
    if (o.iterations !== undefined) {
      var it = +o.iterations;
      if (isNaN(it) || it < 0) throw new TypeError('iterations precisa ser um número não negativo');
      t.iterations = it;
    }
    if (o.duration !== undefined) {
      if (o.duration !== 'auto') {
        var d = +o.duration;
        if (isNaN(d) || d < 0) throw new TypeError('duration precisa ser um número não negativo ou "auto"');
        t.duration = d;
      } else t.duration = 'auto';
    }
    ['fill', 'direction', 'easing'].forEach(function (k) { if (o[k] !== undefined) t[k] = String(o[k]); });
    return t;
  }
  function frames(k) {
    if (k === null || k === undefined) return [];
    if (typeof k !== 'object') throw new TypeError('keyframes precisa ser um objeto ou um vetor');
    if (typeof k[Symbol.iterator] === 'function') {
      return Array.from(k).map(function (f) {
        if (f === null || typeof f !== 'object') throw new TypeError('Cada keyframe precisa ser um objeto');
        var o = {};
        for (var p in f) o[p] = p === 'offset' ? (f[p] === null ? null : +f[p]) : String(f[p]);
        return o;
      });
    }
    var props = Object.keys(k), n = 0, map = {};
    props.forEach(function (p) {
      var v = Array.isArray(k[p]) ? k[p] : [k[p]];
      map[p] = v;
      if (p !== 'offset' && p !== 'easing' && p !== 'composite') n = Math.max(n, v.length);
    });
    var out = [];
    for (var i = 0; i < n; i++) {
      var f = {};
      props.forEach(function (p) {
        var v = map[p];
        if (p === 'easing' || p === 'composite') { f[p] = String(v[Math.min(i, v.length - 1)]); return; }
        if (p === 'offset') { if (i < v.length) f.offset = v[i] === null ? null : +v[i]; return; }
        if (v.length === n || (v.length === 1 && i === n - 1)) f[p] = String(v.length === n ? v[i] : v[0]);
      });
      out.push(f);
    }
    return out;
  }
  function KeyframeEffect(target, keyframes, options) {
    needNew(this, KeyframeEffect, 'KeyframeEffect');
    if (target instanceof KeyframeEffect) {
      var src = KE.get(target);
      KE.set(this, { target: src.target, frames: src.frames.slice(), timing: Object.assign({}, src.timing), pseudo: src.pseudo, composite: src.composite });
      return;
    }
    KE.set(this, { target: target || null, frames: frames(keyframes), timing: timing(options),
                   pseudo: options && options.pseudoElement || null, composite: options && options.composite || 'replace' });
  }
  KeyframeEffect.prototype = Object.create(AnimationEffect.prototype, { constructor: { value: KeyframeEffect, writable: true, configurable: true } });
  tag(KeyframeEffect, 'KeyframeEffect');
  function ke(o) { return slot(KE, o, 'KeyframeEffect'); }
  function durOf(t) { return t.duration === 'auto' ? 0 : t.duration; }
  function activeEnd(t) { return Math.max(0, t.delay + durOf(t) * t.iterations + t.endDelay); }
  defs(AnimationEffect.prototype, {
    getTiming: function () { return Object.assign({}, ke(this).timing); },
    getComputedTiming: function () {
      var s = ke(this), t = s.timing, a = animOfEffect.get(this), lt = a ? a.currentTime : null, d = durOf(t);
      var r = Object.assign({}, t, { duration: d, endTime: activeEnd(t), activeDuration: d * t.iterations, localTime: lt,
                                     progress: null, currentIteration: null });
      if (r.fill === 'auto') r.fill = 'none';
      if (lt !== null && d > 0) {
        var x = Math.max(0, lt - t.delay), it = Math.min(Math.floor(x / d), Math.max(0, t.iterations - 1));
        if (x < d * t.iterations) { r.currentIteration = it; r.progress = (x - it * d) / d; }
        else if (r.fill === 'forwards' || r.fill === 'both') { r.currentIteration = Math.max(0, Math.ceil(t.iterations) - 1); r.progress = 1; }
      }
      return r;
    },
    updateTiming: function (o) { var s = ke(this); s.timing = timing(o, s.timing); var a = animOfEffect.get(this); if (a) reschedule(a); }
  });
  defs(KeyframeEffect.prototype, {
    get target() { return ke(this).target; },
    set target(v) { ke(this).target = v || null; },
    get pseudoElement() { return ke(this).pseudo; },
    set pseudoElement(v) { ke(this).pseudo = v == null ? null : String(v); },
    get composite() { return ke(this).composite; },
    set composite(v) { ke(this).composite = String(v); },
    get iterationComposite() { return 'replace'; },
    getKeyframes: function () {
      var f = ke(this).frames, n = f.length;
      return f.map(function (x, i) {
        var o = { offset: x.offset === undefined ? null : x.offset, computedOffset: x.offset != null ? x.offset : n > 1 ? i / (n - 1) : 1,
                  easing: x.easing || 'linear', composite: x.composite || 'auto' };
        for (var p in x) if (!(p in o)) o[p] = x[p];
        return o;
      });
    },
    setKeyframes: function (k) { ke(this).frames = frames(k); }
  });
  var AN = new WeakMap(), animOfEffect = new WeakMap(), running = new Set();
  function an(o) { return slot(AN, o, 'Animation'); }
  function Animation(effect, timeline) {
    needNew(this, Animation, 'Animation');
    var self = Reflect.construct(G.EventTarget, [], Animation);
    var s = { self: self, effect: null, timeline: timeline === undefined ? timelineOf(document) : timeline, state: 'idle', start: null,
              hold: null, rate: 1, timer: 0, id: '', saved: null, replace: 'active' };
    AN.set(self, s);
    setEffect(s, effect || null);
    newFinished(s);
    s.ready = Promise.resolve(self);
    return self;
  }
  Animation.prototype = Object.create(G.EventTarget.prototype, { constructor: { value: Animation, writable: true, configurable: true } });
  tag(Animation, 'Animation');
  handler(Animation.prototype, ['onfinish', 'oncancel', 'onremove']);
  function setEffect(s, e) {
    if (s.effect) animOfEffect.delete(s.effect);
    s.effect = e;
    if (e) animOfEffect.set(e, s.self);
  }
  function newFinished(s) {
    s.finished = new Promise(function (ok, no) { s.ok = ok; s.no = no; });
    s.finished.catch(function () {});
  }
  function now(s) { return s.timeline ? s.timeline.currentTime : null; }
  function curTime(s) {
    if (s.state === 'idle') return null;
    if (s.hold !== null) return s.hold;
    var t = now(s);
    return t === null || s.start === null ? null : (t - s.start) * s.rate;
  }
  function endOf(s) { return s.effect ? activeEnd(ke(s.effect).timing) : 0; }
  function fillOf(s) { var f = s.effect ? ke(s.effect).timing.fill : 'none'; return f === 'forwards' || f === 'both'; }
  function playbackEvent(type, s) {
    var e = new G.Event(type);
    Object.defineProperty(e, 'currentTime', { value: curTime(s), enumerable: true });
    Object.defineProperty(e, 'timelineTime', { value: now(s), enumerable: true });
    if (AnimationPlaybackEvent) Object.setPrototypeOf(e, AnimationPlaybackEvent.prototype);
    return e;
  }
  function lastFrame(s) {
    if (!s.effect) return null;
    var f = ke(s.effect).frames;
    if (!f.length) return null;
    var dir = ke(s.effect).timing.direction, its = ke(s.effect).timing.iterations;
    var rev = dir === 'reverse' || (dir === 'alternate' && its % 2 === 0) || (dir === 'alternate-reverse' && its % 2 === 1);
    return rev ? f[0] : f[f.length - 1];
  }
  function cssName(p) { return p === 'cssFloat' ? 'float' : p === 'cssOffset' ? 'offset' : p.replace(/[A-Z]/g, function (c) { return '-' + c.toLowerCase(); }); }
  function applyFill(s, commit) {
    var f = lastFrame(s), el = s.effect && ke(s.effect).target;
    if (!f || !el || !el.style) return;
    if (!commit && !s.saved) s.saved = {};
    for (var p in f) {
      if (p === 'offset' || p === 'easing' || p === 'composite') continue;
      var n = cssName(p);
      if (!commit && !(n in s.saved)) s.saved[n] = [el.style.getPropertyValue(n), el.style.getPropertyPriority(n)];
      el.style.setProperty(n, f[p]);
    }
  }
  function unfill(s) {
    var el = s.effect && ke(s.effect).target;
    if (!s.saved || !el || !el.style) { s.saved = null; return; }
    for (var n in s.saved) {
      if (s.saved[n][0]) el.style.setProperty(n, s.saved[n][0], s.saved[n][1]);
      else el.style.removeProperty(n);
    }
    s.saved = null;
  }
  function finishNow(s) {
    G.clearTimeout(s.timer); s.timer = 0;
    s.hold = s.rate < 0 ? 0 : endOf(s);
    s.state = 'finished';
    if (fillOf(s)) applyFill(s, false); else running.delete(s.self);
    var ok = s.ok;
    later(function () { ok(s.self); s.self.dispatchEvent(playbackEvent('finish', s)); });
  }
  function reschedule(a) {
    var s = an(a);
    G.clearTimeout(s.timer); s.timer = 0;
    if (s.state !== 'running') return;
    var end = endOf(s), ct = curTime(s);
    if (!isFinite(end) || s.rate === 0) return;
    var left = s.rate > 0 ? (end - ct) / s.rate : ct / -s.rate;
    s.timer = G.setTimeout(function () { finishNow(s); }, Math.max(0, left));
  }
  defs(Animation.prototype, {
    get id() { return an(this).id; },
    set id(v) { an(this).id = String(v); },
    get effect() { return an(this).effect; },
    set effect(v) { setEffect(an(this), v || null); reschedule(this); },
    get timeline() { return an(this).timeline; },
    set timeline(v) { an(this).timeline = v; },
    get startTime() { var s = an(this); return s.hold !== null || s.state === 'idle' ? null : s.start; },
    set startTime(v) { var s = an(this); if (v === null) return; s.start = +v; s.hold = null; if (s.state === 'idle' || s.state === 'paused') s.state = 'running'; reschedule(this); },
    get currentTime() { return curTime(an(this)); },
    set currentTime(v) {
      var s = an(this);
      if (v === null) { if (s.state !== 'idle') throw new TypeError('currentTime não pode virar null numa animação ativa'); return; }
      v = +v;
      if (s.state === 'running') { s.start = now(s) - v / s.rate; s.hold = null; }
      else { s.hold = v; if (s.state === 'idle') s.state = 'paused'; }
      if (s.state === 'finished' && v < endOf(s)) { unfill(s); s.state = 'paused'; newFinished(s); }
      reschedule(this);
    },
    get playbackRate() { return an(this).rate; },
    set playbackRate(v) { var s = an(this), ct = curTime(s); s.rate = +v; if (s.state === 'running' && ct !== null) s.start = now(s) - ct / (s.rate || 1); reschedule(this); },
    get playState() { return an(this).state; },
    get replaceState() { return an(this).replace; },
    get pending() { return false; },
    get ready() { return an(this).ready; },
    get finished() { return an(this).finished; },
    play: function () {
      var s = an(this), end = endOf(s), ct = curTime(s);
      if (s.rate > 0 && end === Infinity && (ct === null || ct >= end)) throw domErr('play: a animação não termina', 'InvalidStateError');
      if (s.state === 'finished') { unfill(s); newFinished(s); ct = null; }
      if (ct === null || (s.rate > 0 && ct >= end) || (s.rate < 0 && ct <= 0)) ct = s.rate < 0 ? end : 0;
      s.state = 'running'; s.hold = null; s.start = now(s) - ct / (s.rate || 1);
      running.add(this);
      reschedule(this);
    },
    pause: function () {
      var s = an(this);
      if (s.state === 'paused') return;
      var ct = curTime(s);
      if (s.state === 'finished') { unfill(s); newFinished(s); }
      s.hold = ct === null ? 0 : ct; s.state = 'paused';
      running.add(this);
      reschedule(this);
    },
    finish: function () {
      var s = an(this);
      if (s.rate === 0 || (s.rate > 0 && endOf(s) === Infinity)) throw domErr('finish: a animação não termina', 'InvalidStateError');
      if (s.state !== 'finished') finishNow(s);
    },
    cancel: function () {
      var s = an(this);
      if (s.state === 'idle') return;
      G.clearTimeout(s.timer); s.timer = 0;
      unfill(s);
      s.no(domErr('A animação foi cancelada', 'AbortError'));
      newFinished(s);
      s.state = 'idle'; s.start = null; s.hold = null;
      running.delete(this);
      var self = this;
      later(function () { self.dispatchEvent(playbackEvent('cancel', s)); });
    },
    reverse: function () { var s = an(this); s.rate = -s.rate; this.play(); },
    updatePlaybackRate: function (r) { this.playbackRate = r; },
    persist: function () { an(this).replace = 'persisted'; },
    commitStyles: function () { var s = an(this); if (s.state === 'finished' || s.state === 'running') applyFill(s, true); }
  });
  var AnimationPlaybackEvent = function AnimationPlaybackEvent(type, init) {
    needNew(this, AnimationPlaybackEvent, 'AnimationPlaybackEvent');
    var e = Reflect.construct(G.Event, [type, init], AnimationPlaybackEvent);
    Object.defineProperty(e, 'currentTime', { value: init && init.currentTime != null ? +init.currentTime : null, enumerable: true });
    Object.defineProperty(e, 'timelineTime', { value: init && init.timelineTime != null ? +init.timelineTime : null, enumerable: true });
    return e;
  };
  AnimationPlaybackEvent.prototype = Object.create(G.Event.prototype, { constructor: { value: AnimationPlaybackEvent, writable: true, configurable: true } });
  tag(AnimationPlaybackEvent, 'AnimationPlaybackEvent');
  M['Element.animate'] = function (keyframes, options) {
    args(arguments.length, 1, 'animate');
    var e = new KeyframeEffect(this, keyframes, options), a = new Animation(e, timelineOf(this.ownerDocument || document));
    if (options && typeof options === 'object' && options.id !== undefined) a.id = String(options.id);
    a.play();
    return a;
  };
  function animsFor(pred) {
    var out = [];
    running.forEach(function (a) { var s = AN.get(a); if (s && s.effect && pred(ke(s.effect).target)) out.push(a); });
    return out;
  }
  M['Element.getAnimations'] = function (o) {
    var el = this, sub = o && o.subtree;
    return animsFor(function (t) { return t === el || (sub && t && el.contains(t)); });
  };
  M['Document.getAnimations'] = function () { var d = this; return animsFor(function (t) { return t && t.ownerDocument === d; }); };

  /* ---------------------------------------------------------------- MediaQueryList, visualViewport */
  function MediaQueryList() { illegal(); }
  try {
    MediaQueryList.prototype = Object.getPrototypeOf(G.matchMedia('all'));
    Object.defineProperty(MediaQueryList.prototype, 'constructor', { value: MediaQueryList, writable: true, configurable: true });
    tag(MediaQueryList, 'MediaQueryList');
  } catch (e) {}
  function VisualViewport() { illegal(); }
  VisualViewport.prototype = Object.create(G.EventTarget.prototype, { constructor: { value: VisualViewport, writable: true, configurable: true } });
  tag(VisualViewport, 'VisualViewport');
  defs(VisualViewport.prototype, {
    get offsetLeft() { return 0; },
    get offsetTop() { return 0; },
    get pageLeft() { return G.scrollX; },
    get pageTop() { return G.scrollY; },
    get width() { var d = document.documentElement; return d && d.clientWidth || G.innerWidth; },
    get height() { var d = document.documentElement; return d && d.clientHeight || G.innerHeight; },
    get scale() { return 1; }
  });
  handler(VisualViewport.prototype, ['onresize', 'onscroll', 'onscrollend']);
  var vv = Reflect.construct(G.EventTarget, [], VisualViewport);
  G.addEventListener('resize', function () { vv.dispatchEvent(new G.Event('resize')); });
  G.addEventListener('scroll', function () { vv.dispatchEvent(new G.Event('scroll')); });

  /* ---------------------------------------------------------------- Prioritized Task Scheduling */
  var PRI = { 'user-blocking': 1, 'user-visible': 1, background: 1 };
  function Scheduler() { illegal(); }
  tag(Scheduler, 'Scheduler');
  defs(Scheduler.prototype, {
    postTask: function (cb, o) {
      args(arguments.length, 1, 'postTask');
      if (typeof cb !== 'function') throw new TypeError('postTask: o primeiro argumento não é uma função');
      o = o || {};
      var sig = o.signal, delay = Math.max(0, +o.delay || 0), pri = o.priority !== undefined ? String(o.priority) : null;
      if (pri !== null && !PRI[pri]) throw new TypeError("postTask: prioridade '" + pri + "' inválida");
      return new Promise(function (ok, no) {
        if (sig && sig.aborted) { no(sig.reason); return; }
        function ab() { G.clearTimeout(t); no(sig.reason); }
        var t = G.setTimeout(function () {
          if (sig) sig.removeEventListener('abort', ab);
          try { ok(cb()); } catch (e) { no(e); }
        }, delay);
        if (sig) sig.addEventListener('abort', ab);
      });
    },
    yield: function () { return new Promise(function (ok) { G.setTimeout(ok, 0); }); }
  });
  var scheduler = Object.create(Scheduler.prototype);
  function TaskSignal() { illegal(); }
  TaskSignal.prototype = Object.create(G.AbortSignal ? G.AbortSignal.prototype : G.EventTarget.prototype, { constructor: { value: TaskSignal, writable: true, configurable: true } });
  tag(TaskSignal, 'TaskSignal');
  var TSP = new WeakMap();
  defs(TaskSignal.prototype, { get priority() { var p = TSP.get(this); return p ? p.v : 'user-visible'; } });
  handler(TaskSignal.prototype, ['onprioritychange']);
  function TaskController(init) {
    needNew(this, TaskController, 'TaskController');
    var c = Reflect.construct(G.AbortController, [], TaskController), pri = init && init.priority !== undefined ? String(init.priority) : 'user-visible';
    if (!PRI[pri]) throw new TypeError("TaskController: prioridade '" + pri + "' inválida");
    Object.setPrototypeOf(c.signal, TaskSignal.prototype);
    TSP.set(c.signal, { v: pri, changing: false });
    return c;
  }
  TaskController.prototype = Object.create(G.AbortController.prototype, { constructor: { value: TaskController, writable: true, configurable: true } });
  tag(TaskController, 'TaskController');
  defs(TaskController.prototype, {
    setPriority: function (p) {
      p = String(p);
      if (!PRI[p]) throw new TypeError("setPriority: prioridade '" + p + "' inválida");
      var st = TSP.get(this.signal);
      if (st.changing) throw domErr('setPriority chamado durante prioritychange', 'NotAllowedError');
      if (st.v === p) return;
      var prev = st.v;
      st.v = p; st.changing = true;
      try {
        var e = new G.Event('prioritychange');
        Object.defineProperty(e, 'previousPriority', { value: prev, enumerable: true });
        this.signal.dispatchEvent(e);
      } finally { st.changing = false; }
    }
  });

  /* ---------------------------------------------------------------- navigator: permissions, locks, geolocation, storage */
  function Permissions() { illegal(); }
  tag(Permissions, 'Permissions');
  function PermissionStatus() { illegal(); }
  PermissionStatus.prototype = Object.create(G.EventTarget.prototype, { constructor: { value: PermissionStatus, writable: true, configurable: true } });
  tag(PermissionStatus, 'PermissionStatus');
  handler(PermissionStatus.prototype, ['onchange']);
  defs(Permissions.prototype, {
    query: function (d) {
      if (!d || typeof d !== 'object' || d.name === undefined) return Promise.reject(new TypeError("query: falta o membro obrigatório 'name'"));
      var name = String(d.name);
      var known = ['geolocation', 'notifications', 'push', 'midi', 'camera', 'microphone', 'speaker-selection', 'background-fetch',
                   'background-sync', 'persistent-storage', 'ambient-light-sensor', 'accelerometer', 'gyroscope', 'magnetometer',
                   'screen-wake-lock', 'nfc', 'display-capture', 'clipboard-read', 'clipboard-write', 'payment-handler',
                   'idle-detection', 'periodic-background-sync', 'storage-access', 'window-management', 'local-fonts'];
      if (known.indexOf(name) < 0) return Promise.reject(new TypeError("query: '" + name + "' não é um nome de permissão válido"));
      var ps = Reflect.construct(G.EventTarget, [], PermissionStatus);
      var state = name === 'notifications' || name === 'push' || name === 'geolocation' ? 'denied' : 'prompt';
      Object.defineProperty(ps, 'state', { value: state, enumerable: true });
      Object.defineProperty(ps, 'name', { value: name, enumerable: true });
      return Promise.resolve(ps);
    }
  });
  var permissions = Object.create(Permissions.prototype);
  function Lock() { illegal(); }
  tag(Lock, 'Lock');
  function LockManager() { illegal(); }
  tag(LockManager, 'LockManager');
  var held = {}, queued = {};
  function grantable(name, mode) {
    var h = held[name] || [];
    if (!h.length) return true;
    return mode === 'shared' && h.every(function (r) { return r.mode === 'shared'; });
  }
  function pump(name) {
    var q = queued[name] || [];
    while (q.length && grantable(name, q[0].mode)) grant(q.shift());
  }
  function grant(req) {
    var h = held[req.name] || (held[req.name] = []);
    h.push(req);
    var lock = Object.create(Lock.prototype);
    Object.defineProperty(lock, 'name', { value: req.name, enumerable: true });
    Object.defineProperty(lock, 'mode', { value: req.mode, enumerable: true });
    function done() {
      var i = h.indexOf(req);
      if (i >= 0) h.splice(i, 1);
      pump(req.name);
    }
    Promise.resolve().then(function () { return req.cb(lock); }).then(function (v) { done(); req.ok(v); }, function (e) { done(); req.no(e); });
  }
  defs(LockManager.prototype, {
    request: function (name, a, b) {
      var cb = typeof a === 'function' ? a : b, o = typeof a === 'function' ? {} : (a || {});
      if (typeof cb !== 'function') return Promise.reject(new TypeError('request: falta a função de retorno'));
      name = String(name);
      if (name.charAt(0) === '-') return Promise.reject(domErr("request: nomes que começam com '-' são reservados", 'NotSupportedError'));
      var mode = o.mode === 'shared' ? 'shared' : 'exclusive', sig = o.signal;
      if (sig && sig.aborted) return Promise.reject(sig.reason);
      return new Promise(function (ok, no) {
        var req = { name: name, mode: mode, cb: cb, ok: ok, no: no };
        if (o.ifAvailable && !grantable(name, mode)) {
          Promise.resolve().then(function () { return cb(null); }).then(ok, no);
          return;
        }
        if (o.steal) {
          (held[name] || []).forEach(function (r) { r.no(domErr('A trava foi tomada por outro pedido', 'AbortError')); });
          held[name] = [];
          grant(req);
          return;
        }
        var q = queued[name] || (queued[name] = []);
        q.push(req);
        if (sig) sig.addEventListener('abort', function () {
          var i = q.indexOf(req);
          if (i >= 0) { q.splice(i, 1); no(sig.reason); }
        });
        pump(name);
      });
    },
    query: function () {
      var h = [], p = [];
      Object.keys(held).forEach(function (n) { held[n].forEach(function (r) { h.push({ name: n, mode: r.mode, clientId: '' }); }); });
      Object.keys(queued).forEach(function (n) { queued[n].forEach(function (r) { p.push({ name: n, mode: r.mode, clientId: '' }); }); });
      return Promise.resolve({ held: h, pending: p });
    }
  });
  var locks = Object.create(LockManager.prototype);
  function GeolocationPositionError() { illegal(); }
  tag(GeolocationPositionError, 'GeolocationPositionError');
  consts(GeolocationPositionError, { PERMISSION_DENIED: 1, POSITION_UNAVAILABLE: 2, TIMEOUT: 3 });
  function GeolocationPosition() { illegal(); }
  function GeolocationCoordinates() { illegal(); }
  function Geolocation() { illegal(); }
  tag(Geolocation, 'Geolocation');
  var watchId = 0;
  function denyGeo(err) {
    if (typeof err !== 'function') return;
    var e = Object.create(GeolocationPositionError.prototype);
    Object.defineProperty(e, 'code', { value: 1, enumerable: true });
    Object.defineProperty(e, 'message', { value: 'O Horizonte não fornece a localização às páginas', enumerable: true });
    later(function () { err(e); });
  }
  defs(Geolocation.prototype, {
    getCurrentPosition: function (ok, err) { args(arguments.length, 1, 'getCurrentPosition'); denyGeo(err); },
    watchPosition: function (ok, err) { args(arguments.length, 1, 'watchPosition'); denyGeo(err); return ++watchId; },
    clearWatch: function () {}
  });
  var geolocation = Object.create(Geolocation.prototype);
  function StorageManager() { illegal(); }
  tag(StorageManager, 'StorageManager');
  defs(StorageManager.prototype, {
    estimate: function () { return Promise.resolve({ quota: 1073741824, usage: 0, usageDetails: {} }); },
    persist: function () { return Promise.resolve(false); },
    persisted: function () { return Promise.resolve(false); },
    getDirectory: function () { return Promise.reject(domErr('O sistema de arquivos de origem não está disponível', 'SecurityError')); }
  });
  var storage = Object.create(StorageManager.prototype);
  M['Navigator.permissions'] = function () { return permissions; };
  M['Navigator.locks'] = function () { return locks; };
  M['Navigator.geolocation'] = function () { return geolocation; };
  M['Navigator.storage'] = function () { return storage; };
  M['Navigator.scheduling'] = function () { return null; };

  /* Service Workers 1 (3.4): o contêiner existe, mas sem registros; register rejeita como num navegador que recusa */
  function handlerProps(proto, names) {
    names.forEach(function (nm) {
      var key = new WeakMap();
      Object.defineProperty(proto, 'on' + nm, {
        configurable: true, enumerable: true,
        get: function () { var h = key.get(this); return h ? h.fn : null; },
        set: function (fn) {
          var h = key.get(this);
          if (h) this.removeEventListener(nm, h.w);
          if (typeof fn !== 'function' && (fn === null || typeof fn !== 'object')) { key.delete(this); return; }
          var self = this, rec = { fn: fn, w: function (e) { return typeof rec.fn === 'function' ? rec.fn.call(self, e) : undefined; } };
          key.set(this, rec);
          this.addEventListener(nm, rec.w);
        }
      });
    });
  }
  function ServiceWorkerContainer() { illegal(); }
  tag(ServiceWorkerContainer, 'ServiceWorkerContainer');
  Object.setPrototypeOf(ServiceWorkerContainer.prototype, G.EventTarget.prototype);
  Object.setPrototypeOf(ServiceWorkerContainer, G.EventTarget);
  var swReady = new Promise(function () {});   /* sem registro ativo, ready nunca resolve */
  defs(ServiceWorkerContainer.prototype, {
    register: function (url) {
      args(arguments.length, 1, 'register');
      return Promise.reject(domErr('O registro de service workers não está disponível', 'SecurityError'));
    },
    getRegistration: function () { return Promise.resolve(undefined); },
    getRegistrations: function () { return Promise.resolve([]); },
    startMessages: function () {}
  });
  Object.defineProperty(ServiceWorkerContainer.prototype, 'controller', { configurable: true, enumerable: true, get: function () { return null; } });
  Object.defineProperty(ServiceWorkerContainer.prototype, 'ready', { configurable: true, enumerable: true, get: function () { return swReady; } });
  handlerProps(ServiceWorkerContainer.prototype, ['controllerchange', 'message', 'messageerror']);
  var swc = Reflect.construct(G.EventTarget, [], ServiceWorkerContainer);
  M['Navigator.serviceWorker'] = function () { return swc; };

  /* ---------------------------------------------------------------- Notification (sem permissão: sempre "denied") */
  function Notification(title, o) {
    needNew(this, Notification, 'Notification');
    args(arguments.length, 1, 'Notification');
    var self = Reflect.construct(G.EventTarget, [], Notification);
    o = o || {};
    var p = { title: String(title), body: o.body !== undefined ? String(o.body) : '', tag: o.tag !== undefined ? String(o.tag) : '',
              icon: o.icon !== undefined ? String(o.icon) : '', badge: o.badge !== undefined ? String(o.badge) : '',
              image: o.image !== undefined ? String(o.image) : '', lang: o.lang !== undefined ? String(o.lang) : '',
              dir: o.dir || 'auto', data: o.data === undefined ? null : o.data, requireInteraction: !!o.requireInteraction,
              silent: o.silent === undefined ? null : !!o.silent, renotify: !!o.renotify, timestamp: o.timestamp !== undefined ? +o.timestamp : Date.now(),
              actions: [], vibrate: [] };
    for (var k in p) Object.defineProperty(self, k, { value: p[k], enumerable: true });
    later(function () { self.dispatchEvent(new G.Event('error')); });
    return self;
  }
  Notification.prototype = Object.create(G.EventTarget.prototype, { constructor: { value: Notification, writable: true, configurable: true } });
  tag(Notification, 'Notification');
  handler(Notification.prototype, ['onclick', 'onshow', 'onerror', 'onclose']);
  defs(Notification.prototype, { close: function () {} });
  Object.defineProperty(Notification, 'permission', { get: function () { return 'denied'; }, enumerable: true });
  Object.defineProperty(Notification, 'maxActions', { get: function () { return 2; }, enumerable: true });
  Notification.requestPermission = function (cb) {
    var p = Promise.resolve('denied');
    if (typeof cb === 'function') p.then(cb);
    return p;
  };

  /* ---------------------------------------------------------------- Popover API (HTML 6.12) */
  var openAuto = [];   /* a pilha dos popovers auto (e hint) abertos, do mais antigo ao mais novo */
  function popoverType(el) {
    var v = el.getAttribute('popover');
    if (v === null) return null;
    v = v.toLowerCase();
    return v === 'manual' ? 'manual' : v === 'hint' ? 'hint' : 'auto';
  }
  function popCheck(el, open, throwIt) {
    if (popoverType(el) === null) {
      if (throwIt) throw new DOMException('O elemento não tem um atributo popover válido', 'NotSupportedError');
      return false;
    }
    if (N.popoverOpen(el) !== open) return false;   /* open: o estado em que tem de estar (aberto para fechar) */
    if (!el.isConnected) {
      if (throwIt) throw new DOMException('O popover não está no documento', 'InvalidStateError');
      return false;
    }
    if (open === false && el.localName === 'dialog' && el.hasAttribute('open')) {
      if (throwIt) throw new DOMException('O dialog já está aberto', 'InvalidStateError');
      return false;
    }
    return true;
  }
  function fireToggle(el, oldS, newS) {
    /* "queue a popover toggle event task": um só toggle por volta, com o estado antigo do primeiro */
    /* se já há um na fila, ele sai e volta para o fim com o estado antigo dele (como os navegadores) */
    if (el.__dom2tg) { clearTimeout(el.__dom2tg.id); oldS = el.__dom2tg.oldS; }
    var rec = { oldS: oldS, newS: newS };
    Object.defineProperty(el, '__dom2tg', { value: rec, configurable: true, writable: true });
    rec.id = setTimeout(function () {
      delete el.__dom2tg;
      el.dispatchEvent(new G.ToggleEvent('toggle', { oldState: rec.oldS, newState: rec.newS }));
    }, 0);
  }
  function nearestOpenAncestor(n) {
    for (; n; n = n.parentNode || (n.host || null)) if (openAuto.indexOf(n) >= 0) return n;
    return null;
  }
  function hideUntil(anc) {
    while (openAuto.length && openAuto[openAuto.length - 1] !== anc) {
      var top = openAuto[openAuto.length - 1];
      popHide(top, false, true);
      if (openAuto[openAuto.length - 1] === top) openAuto.pop();
    }
  }
  function popShow(el, throwIt, invoker) {
    if (!popCheck(el, false, throwIt)) return;
    var be = new G.ToggleEvent('beforetoggle', { cancelable: true, oldState: 'closed', newState: 'open' });
    if (!el.dispatchEvent(be)) return;
    if (!popCheck(el, false, false)) return;
    var t = popoverType(el);
    if (t !== 'manual') {
      var anc = nearestOpenAncestor(el.parentNode);
      if (!anc && invoker) anc = nearestOpenAncestor(invoker);
      hideUntil(anc);
      if (!popCheck(el, false, false)) return;
      openAuto.push(el);
    }
    N.setPopover(el, true);
    fireToggle(el, 'closed', 'open');
  }
  function popHide(el, throwIt, events) {
    if (!popCheck(el, true, throwIt)) return;
    var i = openAuto.indexOf(el);
    if (i >= 0) hideUntil(el);
    if (events) el.dispatchEvent(new G.ToggleEvent('beforetoggle', { oldState: 'open', newState: 'closed' }));
    if (!N.popoverOpen(el)) return;
    i = openAuto.indexOf(el);
    if (i >= 0) openAuto.splice(i, 1);
    N.setPopover(el, false);
    fireToggle(el, 'open', 'closed');
  }
  M['HTMLElement.showPopover'] = function (opts) {
    popShow(this, true, opts && typeof opts === 'object' && opts.source || null);
  };
  M['HTMLElement.hidePopover'] = function () { popHide(this, true, true); };
  M['HTMLElement.togglePopover'] = function (opt) {
    var force, src = null;
    if (opt !== null && typeof opt === 'object') { force = opt.force; src = opt.source || null; } else force = opt;
    var open = N.popoverOpen(this);
    if (force === undefined ? open : !force) { if (open) popHide(this, true, true); else popCheck(this, true, true); }
    else if (!open) popShow(this, true, src);
    else popCheck(this, false, true);
    return N.popoverOpen(this);
  };
  M['HTMLElement.popover'] = function () { return popoverType(this); };
  M['HTMLElement.popover='] = function (v) {
    if (v === null) this.removeAttribute('popover'); else this.setAttribute('popover', String(v));
  };
  M._after = function (t, type, ev) {
    if (type === 'click') {
      for (var b = t; b && b.nodeType === 1; b = b.parentNode) {
        if (!b.hasAttribute('popovertarget')) continue;
        var ok = b.localName === 'button' || (b.localName === 'input' && /^(button|submit|reset|image)$/i.test(b.type || ''));
        if (!ok || b.disabled || (b.form && b.type === 'submit' && b.localName === 'button' && b.getAttribute('type') === null)) break;
        var tg = (b.getRootNode && b.getRootNode().getElementById ? b.getRootNode() : document).getElementById(b.getAttribute('popovertarget'));
        if (!tg || popoverType(tg) === null) break;
        var act = (b.getAttribute('popovertargetaction') || 'toggle').toLowerCase();
        var open = N.popoverOpen(tg);
        if (open && act !== 'show') popHide(tg, false, true);
        else if (!open && act !== 'hide') popShow(tg, false, b);
        return;
      }
      if (openAuto.length && ev.isTrusted) {   /* light dismiss: só a entrada real do usuário */
        var anc = nearestOpenAncestor(t);
        if (!anc) {
          /* o clique no botão que abriu um popover não o fecha: o botão faz o toggle */
          for (var x = t; x && x.nodeType === 1; x = x.parentNode) if (x.hasAttribute('popovertarget')) return;
        }
        hideUntil(anc);
      }
    } else if (type === 'keydown' && ev.key === 'Escape' && ev.isTrusted && openAuto.length) {
      popHide(openAuto[openAuto.length - 1], false, true);
    }
  };

  /* ---------------------------------------------------------------- Iterator helpers (ECMA-262 27.1.2-4, ES2025) */
  /* %IteratorPrototype%: o último da cadeia de um iterador de Array antes de Object.prototype */
  var IP = (function () {
    var p = Object.getPrototypeOf([][Symbol.iterator]());
    while (Object.getPrototypeOf(p) && Object.getPrototypeOf(p) !== Object.prototype) p = Object.getPrototypeOf(p);
    return p;
  })();
  var DONE = {};
  function callable(f) { return typeof f === 'function'; }
  function isObj(o) { return o !== null && (typeof o === 'object' || typeof o === 'function'); }
  function iterDirect(o) {
    if (!isObj(o)) throw new TypeError('O iterador não é um objeto');
    return { iter: o, next: o.next };
  }
  function stepNext(rec) {
    var r = rec.next.call(rec.iter);
    if (!isObj(r)) throw new TypeError('O resultado do iterador não é um objeto');
    return r.done ? DONE : r.value;
  }
  function iterClose(it) {
    var ret = it.return;
    if (ret === undefined || ret === null) return;
    var r = ret.call(it);
    if (!isObj(r)) throw new TypeError('O resultado de return() não é um objeto');
  }
  function closeThrow(it, e) {
    try { var ret = it.return; if (ret !== undefined && ret !== null) ret.call(it); } catch (_) {}
    throw e;
  }
  function flattenable(o, iterStrings) {
    if (!isObj(o) && !(iterStrings && typeof o === 'string')) throw new TypeError('O valor não é iterável nem iterador');
    var m = o[Symbol.iterator], it = (m === undefined || m === null) ? o : m.call(o);
    if (!isObj(it)) throw new TypeError('O iterador não é um objeto');
    return iterDirect(it);
  }
  function toLimit(it, v) {
    var n = Number(v);
    if (n !== n) closeThrow(it, new RangeError('O limite tem de ser um número'));
    n = n === Infinity || n === -Infinity ? n : Math.trunc(n) || 0;
    if (n < 0) closeThrow(it, new RangeError('O limite não pode ser negativo'));
    return n;
  }
  /* %IteratorHelperPrototype% (27.1.2.1): estado 0 início, 1 parado, 2 rodando, 3 terminado */
  var HS = new WeakMap();
  var IHP = Object.create(IP);
  defs(IHP, {
    next: function () {
      var st = HS.get(this);
      if (!st) throw new TypeError('next() chamado em algo que não é um Iterator Helper');
      if (st.s === 2) throw new TypeError('O gerador já está rodando');
      if (st.s === 3) return { value: undefined, done: true };
      st.s = 2;
      var v;
      try { v = st.step(st); } catch (e) { st.s = 3; throw e; }
      if (v === DONE) { st.s = 3; return { value: undefined, done: true }; }
      st.s = 1;
      return { value: v, done: false };
    },
    return: function () {
      var st = HS.get(this);
      if (!st) throw new TypeError('return() chamado em algo que não é um Iterator Helper');
      if (st.s === 2) throw new TypeError('O gerador já está rodando');
      if (st.s === 3) return { value: undefined, done: true };
      st.s = 3;
      if (st.inner) { var inn = st.inner; st.inner = null; try { iterClose(inn.iter); } catch (e) { closeThrow(st.rec.iter, e); } }
      iterClose(st.rec.iter);
      return { value: undefined, done: true };
    }
  });
  Object.defineProperty(IHP, Symbol.toStringTag, { value: 'Iterator Helper', configurable: true });
  function helper(rec, step, extra) {
    var h = Object.create(IHP), st = { rec: rec, step: step, s: 0, n: 0, inner: null };
    if (extra) for (var k in extra) st[k] = extra[k];
    HS.set(h, st);
    return h;
  }
  function thisIter(o, what) {
    if (!isObj(o)) throw new TypeError('Iterator.prototype.' + what + ' chamado em algo que não é objeto');
    return o;
  }
  function needFn(o, f, what) {
    if (!callable(f)) closeThrow(o, new TypeError('Iterator.prototype.' + what + ': o argumento não é uma função'));
  }
  M['%Iterator%.map'] = function (fn) {
    var o = thisIter(this, 'map'); needFn(o, fn, 'map');
    return helper(iterDirect(o), function (st) {
      var v = stepNext(st.rec);
      if (v === DONE) return DONE;
      try { return fn(v, st.n++); } catch (e) { closeThrow(st.rec.iter, e); }
    });
  };
  M['%Iterator%.filter'] = function (fn) {
    var o = thisIter(this, 'filter'); needFn(o, fn, 'filter');
    return helper(iterDirect(o), function (st) {
      for (;;) {
        var v = stepNext(st.rec);
        if (v === DONE) return DONE;
        var ok;
        try { ok = fn(v, st.n++); } catch (e) { closeThrow(st.rec.iter, e); }
        if (ok) return v;
      }
    });
  };
  M['%Iterator%.take'] = function (limit) {
    var o = thisIter(this, 'take'), n = toLimit(o, limit);
    return helper(iterDirect(o), function (st) {
      if (st.left === 0) { iterClose(st.rec.iter); return DONE; }
      if (st.left !== Infinity) st.left--;
      return stepNext(st.rec);
    }, { left: n });
  };
  M['%Iterator%.drop'] = function (limit) {
    var o = thisIter(this, 'drop'), n = toLimit(o, limit);
    return helper(iterDirect(o), function (st) {
      while (st.left > 0) {
        if (st.left !== Infinity) st.left--;
        if (stepNext(st.rec) === DONE) return DONE;
      }
      return stepNext(st.rec);
    }, { left: n });
  };
  M['%Iterator%.flatMap'] = function (fn) {
    var o = thisIter(this, 'flatMap'); needFn(o, fn, 'flatMap');
    return helper(iterDirect(o), function (st) {
      for (;;) {
        if (!st.inner) {
          var v = stepNext(st.rec);
          if (v === DONE) return DONE;
          try { st.inner = flattenable(fn(v, st.n++), false); } catch (e) { closeThrow(st.rec.iter, e); }
        }
        var w;
        try { w = stepNext(st.inner); } catch (e) { st.inner = null; closeThrow(st.rec.iter, e); }
        if (w === DONE) { st.inner = null; continue; }
        return w;
      }
    });
  };
  M['%Iterator%.reduce'] = function (fn) {
    var o = thisIter(this, 'reduce'); needFn(o, fn, 'reduce');
    var rec = iterDirect(o), acc, n = 0, v;
    if (arguments.length < 2) {
      acc = stepNext(rec);
      if (acc === DONE) throw new TypeError('reduce de um iterador vazio sem valor inicial');
      n = 1;
    } else acc = arguments[1];
    for (;;) {
      v = stepNext(rec);
      if (v === DONE) return acc;
      try { acc = fn(acc, v, n++); } catch (e) { closeThrow(o, e); }
    }
  };
  M['%Iterator%.toArray'] = function () {
    var rec = iterDirect(thisIter(this, 'toArray')), a = [], v;
    while ((v = stepNext(rec)) !== DONE) a.push(v);
    return a;
  };
  M['%Iterator%.forEach'] = function (fn) {
    var o = thisIter(this, 'forEach'); needFn(o, fn, 'forEach');
    var rec = iterDirect(o), n = 0, v;
    while ((v = stepNext(rec)) !== DONE) { try { fn(v, n++); } catch (e) { closeThrow(o, e); } }
  };
  function seek(name, want, ret) {
    M['%Iterator%.' + name] = function (fn) {
      var o = thisIter(this, name); needFn(o, fn, name);
      var rec = iterDirect(o), n = 0, v, r;
      for (;;) {
        v = stepNext(rec);
        if (v === DONE) return ret === 'value' ? undefined : !want;
        try { r = !!fn(v, n++); } catch (e) { closeThrow(o, e); }
        if (r === want) { iterClose(o); return ret === 'value' ? v : want; }
      }
    };
  }
  seek('some', true, 'bool');
  seek('every', false, 'bool');
  seek('find', true, 'value');
  /* %WrapForValidIteratorPrototype% (27.1.3.2.1.1) e o construtor abstrato %Iterator% (27.1.3.1) */
  var WS = new WeakMap();
  var WVP = Object.create(IP);
  defs(WVP, {
    next: function () { var r = WS.get(this); if (!r) throw new TypeError('next() inválido'); return r.next.call(r.iter); },
    return: function () {
      var r = WS.get(this); if (!r) throw new TypeError('return() inválido');
      var ret = r.iter.return;
      if (ret === undefined || ret === null) return { value: undefined, done: true };
      return ret.call(r.iter);
    }
  });
  function Iterator() {
    if (new.target === undefined || new.target === Iterator) throw new TypeError('Iterator é abstrato: crie uma subclasse');
  }
  Object.defineProperty(Iterator, 'prototype', { value: IP, writable: false, enumerable: false, configurable: false });
  defs(Iterator, {
    from: function (o) {
      var rec = flattenable(o, true);
      if (IP.isPrototypeOf(rec.iter)) return rec.iter;
      var w = Object.create(WVP);
      WS.set(w, rec);
      return w;
    }
  });

  /* ---------------------------------------------------------------- Window */
  M['Window.stop'] = function () {};
  M['Window.close'] = function () {};
  M['Window.blur'] = function () {};
  M['Window.find'] = function () { return false; };

  return {
    m: M,
    tags: {
      NodeFilter: NodeFilter, TreeWalker: TreeWalker, NodeIterator: NodeIterator, AbstractRange: AbstractRange,
      StaticRange: StaticRange, Range: Range, Selection: Selection, DOMImplementation: DOMImplementation,
      Option: Option, Audio: Audio, CaretPosition: CaretPosition, AnimationTimeline: AnimationTimeline,
      DocumentTimeline: DocumentTimeline, AnimationEffect: AnimationEffect, KeyframeEffect: KeyframeEffect,
      Animation: Animation, AnimationPlaybackEvent: AnimationPlaybackEvent, MediaQueryList: MediaQueryList,
      VisualViewport: VisualViewport, visualViewport: vv, Scheduler: Scheduler, scheduler: scheduler,
      TaskController: TaskController, TaskSignal: TaskSignal, Permissions: Permissions, PermissionStatus: PermissionStatus,
      LockManager: LockManager, Lock: Lock, Geolocation: Geolocation, GeolocationPosition: GeolocationPosition,
      GeolocationCoordinates: GeolocationCoordinates, GeolocationPositionError: GeolocationPositionError,
      StorageManager: StorageManager, Notification: Notification, ServiceWorkerContainer: ServiceWorkerContainer, Iterator: Iterator
    }
  };
})
