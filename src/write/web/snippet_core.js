// VSCode 格式 snippets 的纯逻辑: 读带注释的 JSON, 展开成补全项, 把 Monaco 独立版不认的变量先解析成文字; 浏览器与 node 共用
(function (root, factory) {
  if (typeof module === 'object' && module.exports) module.exports = factory();
  else root.HxSnippetCore = factory();
})(typeof self !== 'undefined' ? self : this, () => {
  'use strict';

  // 去掉字符串外的 // 与 /* */ 注释, 以及 } ] 前的多余逗号 (VSCode 的 snippet 文件允许)
  function stripJsonc(text) {
    let out = '';
    let i = 0;
    const n = text.length;
    while (i < n) {
      const c = text[i];
      if (c === '"') {
        let j = i + 1;
        while (j < n && text[j] !== '"') j += text[j] === '\\' ? 2 : 1;
        // VSCode 的解析器容许字符串里直接写制表符等控制字符, JSON.parse 不容许
        out += text.slice(i, j + 1).replace(/[\u0000-\u001f]/g, (ch) => '\\u' + ch.charCodeAt(0).toString(16).padStart(4, '0'));
        i = j + 1;
      } else if (c === '/' && text[i + 1] === '/') {
        while (i < n && text[i] !== '\n') i++;
      } else if (c === '/' && text[i + 1] === '*') {
        const end = text.indexOf('*/', i + 2);
        i = end < 0 ? n : end + 2;
      } else if (c === ',') {
        let j = i + 1;
        while (j < n && /\s/.test(text[j])) j++;
        // 逗号后面紧跟注释再跟 } 的情况: 先把注释去掉再判断
        const rest = stripJsonc.peek(text, j);
        if (rest === '}' || rest === ']') { i++; continue; }
        out += c;
        i++;
      } else {
        out += c;
        i++;
      }
    }
    return out;
  }
  // 从 j 起跳过空白与注释, 返回第一个有效字符
  stripJsonc.peek = (text, j) => {
    const n = text.length;
    for (;;) {
      while (j < n && /\s/.test(text[j])) j++;
      if (text[j] === '/' && text[j + 1] === '/') { while (j < n && text[j] !== '\n') j++; continue; }
      if (text[j] === '/' && text[j + 1] === '*') { const e = text.indexOf('*/', j + 2); j = e < 0 ? n : e + 2; continue; }
      return text[j];
    }
  };

  function parseJsonc(text) {
    return JSON.parse(stripJsonc(String(text).replace(/^\uFEFF/, '')));
  }

  // 一个来源 {source, path, scope, text} -> [{name, prefixes, body, description, scopes, source}]; scope 是文件名隐含的语言 (markdown.json)
  function parseSnippetFile(file) {
    const data = parseJsonc(file.text);
    const out = [];
    for (const [name, s] of Object.entries(data || {})) {
      if (!s || typeof s !== 'object' || s.body === undefined || s.prefix === undefined) continue;
      const prefixes = (Array.isArray(s.prefix) ? s.prefix : [s.prefix]).filter((p) => typeof p === 'string' && p);
      if (!prefixes.length) continue;
      const scope = file.scope || (typeof s.scope === 'string' ? s.scope : '');
      out.push({
        name,
        prefixes,
        body: Array.isArray(s.body) ? s.body.join('\n') : String(s.body),
        description: typeof s.description === 'string' ? s.description : '',
        scopes: scope.split(',').map((x) => x.trim()).filter(Boolean),
        source: file.source,
      });
    }
    return out;
  }

  // MDX 在 Markdown 之上, Markdown 的 snippets 也给它用
  function applies(sn, lang) {
    return !sn.scopes.length || sn.scopes.includes(lang) || (lang === 'mdx' && sn.scopes.includes('markdown'));
  }

  // 各来源按顺序合并, 同一前缀先到先得 (调用方把用户自己的放前面); 坏文件记进 errors 不影响别的
  function collect(files, lang) {
    const seen = new Set();
    const items = [];
    const errors = [];
    for (const f of files) {
      let list;
      try { list = parseSnippetFile(f); } catch (e) { errors.push(`${f.path || f.source}: ${e.message}`); continue; }
      for (const sn of list) {
        if (!applies(sn, lang)) continue;
        for (const prefix of sn.prefixes) {
          if (seen.has(prefix)) continue;
          seen.add(prefix);
          items.push({ ...sn, prefix });
        }
      }
    }
    return { items, errors };
  }

  // ---------- 变量 ----------
  const MONTHS = ['January', 'February', 'March', 'April', 'May', 'June', 'July', 'August', 'September', 'October',
    'November', 'December'];
  const DAYS = ['Sunday', 'Monday', 'Tuesday', 'Wednesday', 'Thursday', 'Friday', 'Saturday'];
  const pad = (v, w = 2) => String(v).padStart(w, '0');
  const COMMENTS = { markdown: { block: ['<!--', '-->'] }, mdx: { block: ['{/*', '*/}'] } };

  function uuid() {
    if (typeof crypto !== 'undefined' && crypto.randomUUID) return crypto.randomUUID();
    return 'xxxxxxxx-xxxx-4xxx-yxxx-xxxxxxxxxxxx'.replace(/[xy]/g, (c) => {
      const r = Math.floor(Math.random() * 16);
      return (c === 'x' ? r : (r & 3) | 8).toString(16);
    });
  }

  // ctx: {now, filePath, repo, selection, line, lineIndex, word, clipboard, lang, cursorIndex}; 返回 名字 -> 取值函数
  function variables(ctx) {
    const d = ctx.now || new Date();
    const path = ctx.filePath || '';
    const file = path.split('/').pop();
    const dir = path.includes('/') ? path.slice(0, path.lastIndexOf('/')) : '';
    const off = -d.getTimezoneOffset();
    const cm = COMMENTS[ctx.lang] || {};
    const repo = ctx.repo || '';
    return {
      TM_SELECTED_TEXT: () => ctx.selection || '',
      TM_CURRENT_LINE: () => ctx.line || '',
      TM_CURRENT_WORD: () => ctx.word || '',
      TM_LINE_INDEX: () => String(ctx.lineIndex || 0),
      TM_LINE_NUMBER: () => String((ctx.lineIndex || 0) + 1),
      TM_FILENAME: () => file,
      TM_FILENAME_BASE: () => (file.includes('.') ? file.slice(0, file.lastIndexOf('.')) : file),
      TM_DIRECTORY: () => dir,
      TM_DIRECTORY_BASE: () => dir.split('/').pop(),
      TM_FILEPATH: () => path,
      RELATIVE_FILEPATH: () => (repo && path.startsWith(repo + '/') ? path.slice(repo.length + 1) : path),
      CLIPBOARD: () => ctx.clipboard || '',
      WORKSPACE_NAME: () => repo.split('/').pop(),
      WORKSPACE_FOLDER: () => repo,
      CURSOR_INDEX: () => String(ctx.cursorIndex || 0),
      CURSOR_NUMBER: () => String((ctx.cursorIndex || 0) + 1),
      CURRENT_YEAR: () => String(d.getFullYear()),
      CURRENT_YEAR_SHORT: () => String(d.getFullYear()).slice(-2),
      CURRENT_MONTH: () => pad(d.getMonth() + 1),
      CURRENT_MONTH_NAME: () => MONTHS[d.getMonth()],
      CURRENT_MONTH_NAME_SHORT: () => MONTHS[d.getMonth()].slice(0, 3),
      CURRENT_DATE: () => pad(d.getDate()),
      CURRENT_DAY_NAME: () => DAYS[d.getDay()],
      CURRENT_DAY_NAME_SHORT: () => DAYS[d.getDay()].slice(0, 3),
      CURRENT_HOUR: () => pad(d.getHours()),
      CURRENT_MINUTE: () => pad(d.getMinutes()),
      CURRENT_SECOND: () => pad(d.getSeconds()),
      CURRENT_SECONDS_UNIX: () => String(Math.floor(d.getTime() / 1000)),
      CURRENT_TIMEZONE_OFFSET: () => (off >= 0 ? '+' : '-') + pad(Math.floor(Math.abs(off) / 60)) + ':' + pad(Math.abs(off) % 60),
      RANDOM: () => pad(Math.floor(Math.random() * 1e6), 6),
      RANDOM_HEX: () => pad(Math.floor(Math.random() * 0x1000000).toString(16), 6),
      UUID: uuid,
      BLOCK_COMMENT_START: () => (cm.block ? cm.block[0] : ''),
      BLOCK_COMMENT_END: () => (cm.block ? cm.block[1] : ''),
      LINE_COMMENT: () => cm.line || '',
    };
  }

  const escapeSnippet = (s) => s.replace(/[\\$}]/g, (c) => '\\' + c);

  // ${1:/upcase} 等格式 (VSCode 的 transform format)
  function applyFormat(format, m) {
    let out = '';
    let i = 0;
    const group = (n) => (m[n] === undefined ? '' : m[n]);
    while (i < format.length) {
      const c = format[i];
      if (c === '\\' && i + 1 < format.length) {
        const e = format[i + 1];
        out += e === 'n' ? '\n' : e === 't' ? '\t' : e;
        i += 2;
      } else if (c === '$' && /\d/.test(format[i + 1] || '')) {
        const num = /^\d+/.exec(format.slice(i + 1))[0];
        out += group(+num);
        i += 1 + num.length;
      } else if (c === '$' && format[i + 1] === '{') {
        const close = format.indexOf('}', i);
        const spec = /^\$\{(\d+)(?::(.*))?\}$/s.exec(format.slice(i, close + 1));
        if (!spec || close < 0) { out += c; i++; continue; }
        const v = group(+spec[1]);
        const arg = spec[2];
        if (arg === undefined) out += v;
        else if (arg === '/upcase') out += v.toUpperCase();
        else if (arg === '/downcase') out += v.toLowerCase();
        else if (arg === '/capitalize') out += v.charAt(0).toUpperCase() + v.slice(1);
        else if (arg === '/camelcase' || arg === '/pascalcase') {
          const words = v.split(/[^A-Za-z0-9]+/).filter(Boolean);
          const pas = words.map((w) => w.charAt(0).toUpperCase() + w.slice(1).toLowerCase()).join('');
          out += arg === '/pascalcase' ? pas : pas.charAt(0).toLowerCase() + pas.slice(1);
        } else if (arg.startsWith('+')) out += v ? arg.slice(1) : '';
        else if (arg.startsWith('?')) { const [a, b = ''] = arg.slice(1).split(':'); out += v ? a : b; }
        else out += v || arg.replace(/^-/, '');
        i = close + 1;
      } else {
        out += c;
        i++;
      }
    }
    return out;
  }

  // 从 i 读到未转义的 stop 字符, 跳过 format 里的 ${...}; 返回 [原文, 下标]
  function readUntil(s, i, stop) {
    let j = i;
    while (j < s.length && s[j] !== stop) {
      if (s[j] === '\\') j += 2;
      else if (s[j] === '$' && s[j + 1] === '{') { const e = s.indexOf('}', j); j = e < 0 ? s.length : e + 1; }
      else j++;
    }
    return [s.slice(i, j), j];
  }

  function transform(value, regex, format, flags) {
    let re;
    try { re = new RegExp(regex, flags.replace(/[^gimsuy]/g, '')); } catch (_) { return value; }
    return value.replace(re, (...args) => {
      const named = typeof args[args.length - 1] === 'object' && args[args.length - 1] !== null;
      return applyFormat(format, args.slice(0, named ? -3 : -2));
    });
  }

  // 解析 body 里认识的变量 (含嵌套在占位符里的), 其余语法原样交给 Monaco
  function resolveBody(body, vars) {
    function walk(s, i, inBrace) {
      let out = '';
      while (i < s.length) {
        const c = s[i];
        if (c === '\\') { out += s.slice(i, i + 2); i += 2; continue; }
        if (inBrace && c === '}') return [out, i];
        if (c !== '$') { out += c; i++; continue; }
        const simple = /^\$([A-Za-z_][A-Za-z0-9_]*)/.exec(s.slice(i));
        if (simple) {
          const fn = vars[simple[1]];
          out += fn ? escapeSnippet(fn()) : simple[0];
          i += simple[0].length;
          continue;
        }
        const head = /^\$\{(\d+|[A-Za-z_][A-Za-z0-9_]*)/.exec(s.slice(i));
        if (!head) { out += c; i++; continue; }
        const name = head[1];
        const isVar = !/^\d/.test(name);
        let j = i + head[0].length;
        const fn = isVar ? vars[name] : null;
        if (s[j] === '}') {
          out += fn ? escapeSnippet(fn()) : s.slice(i, j + 1);
          i = j + 1;
        } else if (s[j] === ':') {
          const [inner, end] = walk(s, j + 1, true);
          out += fn ? escapeSnippet(fn()) : `\${${name}:${inner}}`;
          i = end + 1;
        } else if (s[j] === '|' && !isVar) {
          const close = s.indexOf('|}', j + 1);
          const end = close < 0 ? s.length : close + 2;
          out += s.slice(i, end);
          i = end;
        } else if (s[j] === '/') {
          const [regex, a] = readUntil(s, j + 1, '/');
          const [format, b] = readUntil(s, a + 1, '/');
          const [flags, e] = readUntil(s, b + 1, '}');
          out += fn ? escapeSnippet(transform(fn(), regex, format, flags)) : s.slice(i, e + 1);
          i = e + 1;
        } else {
          out += s.slice(i, j);
          i = j;
        }
      }
      return [out, i];
    }
    return walk(body, 0, false)[0];
  }

  return { stripJsonc, parseJsonc, parseSnippetFile, applies, collect, variables, resolveBody, applyFormat, escapeSnippet };
});
