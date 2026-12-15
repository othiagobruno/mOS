/* mOS — WebSocket do motor web (WHATWG WebSockets e RFC 6455, cliente). O transporte e a montagem dos quadros são
 * nativos (web_net.c, recebidos em N): open/state/send/recv/close do fluxo TCP/TLS, frame (quadro mascarado), key,
 * accept, cookie/setcookie (pote do sistema), blob e origin. O tick da página chama pump() enquanto houver conexão.
 * Embutido em web_net_js.h por tools/gen_stream_js.py; avaliado na primeira vez que a página usa WebSocket. */
(function (G, N) {
  'use strict';
  var CONNECTING = 0, OPEN = 1, CLOSING = 2, CLOSED = 3;
  var S = new WeakMap(), live = [];
  var enc = new G.TextEncoder();
  function domErr(name, msg) { return new G.DOMException(msg, name); }
  function st(o) {
    var s = o !== null && typeof o === 'object' ? S.get(o) : undefined;
    if (!s) throw new TypeError('Invocação ilegal');
    return s;
  }
  function handler(proto, names) {
    names.forEach(function (k) {
      var key = '\u0001' + k, type = k.slice(2);
      Object.defineProperty(proto, k, {
        get: function () { st(this); return this[key] || null; },
        set: function (v) {
          st(this);
          if (this[key]) this.removeEventListener(type, this[key]);
          Object.defineProperty(this, key, { value: typeof v === 'function' ? v : null, writable: true, configurable: true });
          if (this[key]) this.addEventListener(type, this[key]);
        },
        enumerable: true, configurable: true
      });
    });
  }
  function isToken(t) { return t.length > 0 && /^[!#$%&'*+\-.^_`|~0-9A-Za-z]+$/.test(t); }
  function concat(a, alen, b) {
    if (alen + b.length > a.length) {
      var n = new Uint8Array(Math.max(alen + b.length, a.length * 2, 4096));
      n.set(a.subarray(0, alen));
      a = n;
    }
    a.set(b, alen);
    return a;
  }
  function latin1(u8, a, b) { var s = ''; for (var i = a; i < b; i++) s += String.fromCharCode(u8[i]); return s; }

  function WebSocket(url, protocols) {
    if (!new.target) throw new TypeError("Construtor WebSocket precisa de 'new'");
    if (arguments.length < 1) throw new TypeError('WebSocket: é preciso o URL');
    var base = (G.document && G.document.baseURI) || (G.location && G.location.href) || undefined;
    var u;
    try { u = new G.URL(String(url), base); } catch (e) { throw domErr('SyntaxError', 'WebSocket: URL inválido: ' + url); }
    if (u.protocol === 'http:') u.protocol = 'ws:';
    else if (u.protocol === 'https:') u.protocol = 'wss:';
    if (u.protocol !== 'ws:' && u.protocol !== 'wss:') throw domErr('SyntaxError', 'WebSocket: o esquema precisa ser ws: ou wss:');
    if (u.hash) throw domErr('SyntaxError', 'WebSocket: o URL não pode ter fragmento');
    var page = N.origin();
    if (u.protocol === 'ws:' && /^https:/.test(page)) throw domErr('SecurityError', 'WebSocket: ws: inseguro numa página https');
    var list = protocols === undefined ? [] : typeof protocols === 'string' ? [protocols] : Array.prototype.slice.call(protocols).map(String);
    var seen = {};
    list.forEach(function (p) {
      if (!isToken(p)) throw domErr('SyntaxError', 'WebSocket: subprotocolo inválido: ' + p);
      var k = p.toLowerCase();
      if (seen[k]) throw domErr('SyntaxError', 'WebSocket: subprotocolo repetido: ' + p);
      seen[k] = 1;
    });
    var self = Reflect.construct(G.EventTarget, [], new.target);
    var secure = u.protocol === 'wss:';
    var s = { self: self, url: u.href, state: CONNECTING, protocol: '', ext: '', binaryType: 'blob', buffered: 0,
              sock: -1, phase: 'conecta', key: N.key(), protos: list, inbuf: new Uint8Array(4096), inlen: 0,
              out: [], frag: null, fragOp: 0, closeSent: false, closeCode: 1005, closeReason: '', closeTimer: 0,
              wasClean: false, host: u.hostname, secure: secure, origin: u.protocol + '//' + u.host };
    S.set(self, s);
    var port = u.port ? Number(u.port) : secure ? 443 : 80;
    var host = u.hostname.replace(/^\[|\]$/g, '');
    s.sock = N.open(host, port, secure);
    if (s.sock < 0) { G.setTimeout(function () { fail(s, 1006, 'sem vaga para uma conexão nova'); }, 0); return self; }
    var path = (u.pathname || '/') + (u.search || '');
    var req = 'GET ' + path + ' HTTP/1.1\r\nHost: ' + u.host + '\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n' +
              'Sec-WebSocket-Key: ' + s.key + '\r\nSec-WebSocket-Version: 13\r\nOrigin: ' + page + '\r\n' +
              (list.length ? 'Sec-WebSocket-Protocol: ' + list.join(', ') + '\r\n' : '');
    var ck = N.cookie(s.url);
    if (ck) req += 'Cookie: ' + ck + '\r\n';
    req += 'User-Agent: mOS/0.1 Horizonte\r\nCache-Control: no-cache\r\nPragma: no-cache\r\n\r\n';
    s.out.push({ bytes: enc.encode(req), counts: false });
    live.push(s);
    return self;
  }

  function fire(s, ev) { s.self.dispatchEvent(ev); }
  function closeEvent(s) {
    var ev = new G.CloseEvent('close', { wasClean: s.wasClean, code: s.closeCode, reason: s.closeReason });
    return ev;
  }
  function finish(s) {
    if (s.state === CLOSED) return;
    s.state = CLOSED;
    if (s.sock >= 0) { N.close(s.sock); s.sock = -1; }
    if (s.closeTimer) { G.clearTimeout(s.closeTimer); s.closeTimer = 0; }
    var i = live.indexOf(s);
    if (i >= 0) live.splice(i, 1);
    fire(s, closeEvent(s));
  }
  /* "falhar a conexão" (RFC 6455 7.1.7): erro e depois close sem limpeza */
  function fail(s, code, why) {
    if (s.state === CLOSED) return;
    if (G.console && why) G.console.warn('WebSocket ' + s.url + ': ' + why);
    if (s.state === OPEN && !s.closeSent && s.sock >= 0 && code !== 1006) {
      var b = new Uint8Array(2); b[0] = code >> 8; b[1] = code & 255;
      N.send(s.sock, N.frame(8, b));
      s.closeSent = true;
    }
    s.wasClean = false;
    s.closeCode = 1006;
    s.closeReason = '';
    s.state = CLOSING;
    fire(s, new G.Event('error'));
    finish(s);
  }
  function queueFrame(s, op, bytes, counts) {
    var f = N.frame(op, bytes);
    s.out.push({ bytes: f, counts: counts ? bytes.length : 0, off: 0 });
  }
  function flush(s) {
    while (s.out.length && s.sock >= 0) {
      var o = s.out[0], off = o.off || 0;
      var k = N.send(s.sock, off ? o.bytes.subarray(off) : o.bytes);
      if (k < 0) return false;
      if (k === 0) return true;
      o.off = off + k;
      if (o.off >= o.bytes.length) { s.out.shift(); if (o.counts) s.buffered -= o.counts; }
      else return true;
    }
    return true;
  }

  function handshake(s) {
    var b = s.inbuf, n = s.inlen, end = -1;
    for (var i = 3; i < n; i++) if (b[i] === 10 && b[i - 1] === 13 && b[i - 2] === 10 && b[i - 3] === 13) { end = i + 1; break; }
    if (end < 0) { if (n > 65536) fail(s, 1006, 'cabeçalho grande demais'); return; }
    var head = latin1(b, 0, end - 4).split('\r\n');
    var m = /^HTTP\/1\.1 (\d{3})/.exec(head[0]);
    if (!m || m[1] !== '101') return fail(s, 1006, 'o servidor respondeu ' + (m ? m[1] : 'sem HTTP') + ' em vez de 101');
    var h = {};
    for (var j = 1; j < head.length; j++) {
      var c = head[j].indexOf(':');
      if (c <= 0) continue;
      var name = head[j].slice(0, c).trim().toLowerCase(), val = head[j].slice(c + 1).trim();
      if (name === 'set-cookie') N.setcookie(s.url, val);
      h[name] = h[name] === undefined ? val : h[name] + ', ' + val;
    }
    if (!h.upgrade || h.upgrade.toLowerCase() !== 'websocket') return fail(s, 1006, 'falta Upgrade: websocket');
    if (!h.connection || !/(^|,)\s*upgrade\s*(,|$)/i.test(h.connection)) return fail(s, 1006, 'falta Connection: Upgrade');
    if (h['sec-websocket-accept'] !== N.accept(s.key)) return fail(s, 1006, 'Sec-WebSocket-Accept errado');
    if (h['sec-websocket-extensions']) return fail(s, 1006, 'extensão que não foi pedida: ' + h['sec-websocket-extensions']);
    var p = h['sec-websocket-protocol'];
    if (p !== undefined) {
      if (s.protos.indexOf(p) < 0) return fail(s, 1006, 'subprotocolo que não foi pedido: ' + p);
      s.protocol = p;
    } else if (s.protos.length) s.protocol = '';
    s.inbuf.copyWithin(0, end, n);
    s.inlen = n - end;
    s.state = OPEN;
    s.phase = 'aberto';
    fire(s, new G.Event('open'));
    frames(s);
  }

  function deliver(s, op, data) {
    var v;
    if (op === 1) {
      try { v = new G.TextDecoder('utf-8', { fatal: true }).decode(data); } catch (e) { return fail(s, 1007, 'texto que não é UTF-8'); }
    } else if (s.binaryType === 'arraybuffer') v = data.slice().buffer;
    else v = new G.Blob([data]);
    fire(s, new G.MessageEvent('message', { data: v, origin: s.origin }));
  }

  function frames(s) {
    while (s.state === OPEN || s.state === CLOSING) {
      var b = s.inbuf, n = s.inlen;
      if (n < 2) return;
      var fin = b[0] & 0x80, rsv = b[0] & 0x70, op = b[0] & 15, masked = b[1] & 0x80, len = b[1] & 127, p = 2;
      if (rsv) return fail(s, 1002, 'bits RSV sem extensão');
      if (masked) return fail(s, 1002, 'quadro do servidor mascarado');
      if (len === 126) { if (n < 4) return; len = b[2] << 8 | b[3]; p = 4; }
      else if (len === 127) {
        if (n < 10) return;
        if (b[2] || b[3] || b[4] || b[5] & 0x80) return fail(s, 1009, 'mensagem grande demais');
        len = (b[6] << 24 >>> 0) + (b[7] << 16) + (b[8] << 8) + b[9] + b[5] * 4294967296;
        p = 10;
      }
      if (len > 256 * 1024 * 1024) return fail(s, 1009, 'mensagem grande demais');
      if (op >= 8 && (len > 125 || !fin)) return fail(s, 1002, 'quadro de controle inválido');
      if (n < p + len) return;
      var data = b.slice(p, p + len);
      b.copyWithin(0, p + len, n);
      s.inlen = n - p - len;
      if (op === 0) {
        if (!s.frag) return fail(s, 1002, 'continuação sem início');
        s.frag.push(data);
        if (fin) {
          var tot = 0, k;
          for (k = 0; k < s.frag.length; k++) tot += s.frag[k].length;
          var all = new Uint8Array(tot), o = 0;
          for (k = 0; k < s.frag.length; k++) { all.set(s.frag[k], o); o += s.frag[k].length; }
          var fo = s.fragOp;
          s.frag = null;
          if (s.state === OPEN) deliver(s, fo, all);
        }
      } else if (op === 1 || op === 2) {
        if (s.frag) return fail(s, 1002, 'mensagem nova no meio de uma fragmentada');
        if (fin) { if (s.state === OPEN) deliver(s, op, data); }
        else { s.frag = [data]; s.fragOp = op; }
      } else if (op === 9) {
        if (!s.closeSent) queueFrame(s, 10, data, false);
      } else if (op === 10) {
        /* pong: nada a fazer */
      } else if (op === 8) {
        var code = 1005, reason = '';
        if (len === 1) return fail(s, 1002, 'close com 1 byte');
        if (len >= 2) {
          code = data[0] << 8 | data[1];
          if (code < 1000 || (code >= 1004 && code <= 1006) || (code >= 1016 && code < 3000) || code > 4999) return fail(s, 1002, 'código de close inválido ' + code);
          try { reason = new G.TextDecoder('utf-8', { fatal: true }).decode(data.subarray(2)); } catch (e) { return fail(s, 1007, 'motivo do close não é UTF-8'); }
        }
        if (!s.closeSent) {
          queueFrame(s, 8, len >= 2 ? data.subarray(0, 2) : new Uint8Array(0), false);
          s.closeSent = true;
        }
        flush(s);
        s.state = CLOSING;
        s.wasClean = true;
        s.closeCode = code;
        s.closeReason = reason;
        finish(s);
        return;
      } else return fail(s, 1002, 'opcode desconhecido ' + op);
    }
  }

  function pumpOne(s) {
    if (s.state === CLOSED) return;
    var stt = N.state(s.sock);
    if (stt < 0 && s.state !== CLOSED) {
      /* fechado: se ainda há bytes lidos, processa; senão o servidor caiu */
      if (s.state === CLOSING && s.closeSent) { s.wasClean = false; s.closeCode = 1006; finish(s); return; }
      return fail(s, 1006, N.error(s.sock));
    }
    if (stt === 0) return;
    if (!flush(s)) return fail(s, 1006, N.error(s.sock));
    for (var it = 0; it < 64; it++) {
      var chunk = N.recv(s.sock);
      if (chunk === null) {
        if (s.state === CONNECTING) return fail(s, 1006, 'conexão encerrada no handshake');
        if (s.state === CLOSING && s.closeSent) { s.wasClean = false; s.closeCode = 1006; finish(s); return; }
        return fail(s, 1006, 'conexão encerrada sem close');
      }
      if (!chunk.length) break;
      s.inbuf = concat(s.inbuf, s.inlen, chunk);
      s.inlen += chunk.length;
      if (s.state === CONNECTING) handshake(s);
      else frames(s);
      if (s.state === CLOSED) return;
    }
    flush(s);
  }
  function pump() {
    var l = live.slice();
    for (var i = 0; i < l.length; i++) pumpOne(l[i]);
    return live.length;
  }

  function dataBytes(d) {
    if (typeof d === 'string') return { op: 1, bytes: enc.encode(d) };
    if (d instanceof ArrayBuffer) return { op: 2, bytes: new Uint8Array(d.slice(0)) };
    if (ArrayBuffer.isView(d)) return { op: 2, bytes: new Uint8Array(d.buffer.slice(d.byteOffset, d.byteOffset + d.byteLength)) };
    if (G.Blob && d instanceof G.Blob) return { op: 2, bytes: N.blob(d) };
    return { op: 1, bytes: enc.encode(String(d)) };
  }

  WebSocket.prototype = Object.create(G.EventTarget.prototype, { constructor: { value: WebSocket, writable: true, configurable: true } });
  Object.defineProperties(WebSocket.prototype, {
    url: { get: function () { return st(this).url; }, enumerable: true, configurable: true },
    readyState: { get: function () { return st(this).state; }, enumerable: true, configurable: true },
    bufferedAmount: { get: function () { return st(this).buffered; }, enumerable: true, configurable: true },
    extensions: { get: function () { return st(this).ext; }, enumerable: true, configurable: true },
    protocol: { get: function () { return st(this).protocol; }, enumerable: true, configurable: true },
    binaryType: {
      get: function () { return st(this).binaryType; },
      set: function (v) { var s = st(this); v = String(v); if (v === 'blob' || v === 'arraybuffer') s.binaryType = v; },
      enumerable: true, configurable: true
    }
  });
  WebSocket.prototype.send = function send(data) {
    var s = st(this);
    if (arguments.length < 1) throw new TypeError('send: é preciso o dado');
    if (s.state === CONNECTING) throw domErr('InvalidStateError', 'WebSocket ainda está conectando');
    var d = dataBytes(data);
    if (s.state !== OPEN || s.closeSent) { s.buffered += d.bytes.length; return; }
    s.buffered += d.bytes.length;
    queueFrame(s, d.op, d.bytes, true);
    flush(s);
  };
  WebSocket.prototype.close = function close(code, reason) {
    var s = st(this);
    if (code !== undefined) {
      code = Number(code) >>> 0 & 0xFFFF;
      if (code !== 1000 && (code < 3000 || code > 4999)) throw domErr('InvalidAccessError', 'close: código ' + code + ' não permitido');
    }
    var rb = reason === undefined ? new Uint8Array(0) : enc.encode(String(reason));
    if (rb.length > 123) throw domErr('SyntaxError', 'close: motivo com mais de 123 bytes');
    if (s.state === CLOSING || s.state === CLOSED) return;
    if (s.state === CONNECTING) {
      /* falha a conexão: CLOSING já, error e close numa tarefa depois (como nos navegadores) */
      s.state = CLOSING;
      if (s.sock >= 0) { N.close(s.sock); s.sock = -1; }
      var i = live.indexOf(s);
      if (i >= 0) live.splice(i, 1);
      G.setTimeout(function () { s.wasClean = false; s.closeCode = 1006; s.closeReason = ''; fire(s, new G.Event('error')); finish(s); }, 0);
      return;
    }
    var body;
    if (code === undefined) body = new Uint8Array(0);
    else { body = new Uint8Array(2 + rb.length); body[0] = code >> 8; body[1] = code & 255; body.set(rb, 2); }
    queueFrame(s, 8, body, false);
    s.closeSent = true;
    s.state = CLOSING;
    flush(s);
    s.closeTimer = G.setTimeout(function () { s.closeTimer = 0; if (s.state !== CLOSED) { s.wasClean = false; s.closeCode = 1006; finish(s); } }, 5000);
  };
  ['CONNECTING', 'OPEN', 'CLOSING', 'CLOSED'].forEach(function (k, i) {
    Object.defineProperty(WebSocket, k, { value: i, enumerable: true });
    Object.defineProperty(WebSocket.prototype, k, { value: i, enumerable: true });
  });
  handler(WebSocket.prototype, ['onopen', 'onerror', 'onclose', 'onmessage']);
  if (typeof Symbol === 'function' && Symbol.toStringTag) Object.defineProperty(WebSocket.prototype, Symbol.toStringTag, { value: 'WebSocket', configurable: true });
  return { tags: { WebSocket: WebSocket }, pump: pump };
})
