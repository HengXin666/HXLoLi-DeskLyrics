// 代码块: 照博客 swizzle 的 src/theme/CodeBlock/Content/String.tsx 与 theme-classic 的 CodeBlock 系列组件出 DOM
export function codeComponents(site, React) {
  const h = React.createElement;
  const { Highlight, Prism } = site.req('prism-react-renderer');
  const katex = site.req('katex');
  const { FaUndo, FaCopy } = site.req('react-icons/fa');
  const faStyle = { marginRight: '5px', animation: 'checkmark 0.5s ease-in-out' };
  const { cssModule, t, svg, codeUtils, themeConfig, TC } = site;
  const prismTheme = themeConfig.prism.theme;
  const magicComments = themeConfig.prism.magicComments;

  // 和 theme-classic 的 prism-include-languages 一样把 additionalLanguages 挂到 prism-react-renderer 的 Prism 上
  const before = globalThis.Prism;
  globalThis.Prism = Prism;
  for (const lang of themeConfig.prism.additionalLanguages || []) {
    if (lang === 'php') site.req('prismjs/components/prism-markup-templating.js');
    site.req(`prismjs/components/prism-${lang}`);
  }
  if (before === undefined) delete globalThis.Prism;

  const content = cssModule('src/theme/CodeBlock/Content/styles.module.css');
  const container = cssModule(TC + 'theme/CodeBlock/Container/styles.module.css');
  const line = cssModule(TC + 'theme/CodeBlock/Line/styles.module.css');
  const copy = cssModule(TC + 'theme/CodeBlock/CopyButton/styles.module.css');
  const wrap = cssModule(TC + 'theme/CodeBlock/WordWrapButton/styles.module.css');
  const tabs = cssModule(TC + 'theme/Tabs/styles.module.css');
  const tabItem = cssModule(TC + 'theme/TabItem/styles.module.css');
  const icons = { copy: svg('Icon/Copy/index.js'), ok: svg('Icon/Success/index.js'), wrap: svg('Icon/WordWrap/index.js') };
  const cx = (...a) => a.filter(Boolean).join(' ') || undefined;
  const icon = (s, className) =>
    h('svg', { viewBox: s.viewBox, className, 'aria-hidden': 'true' }, ...s.paths.map((d) => h('path', { fill: 'currentColor', d })));
  const prismVars = {};
  if (prismTheme.plain.color) prismVars['--prism-color'] = prismTheme.plain.color;
  if (prismTheme.plain.backgroundColor) prismVars['--prism-background-color'] = prismTheme.plain.backgroundColor;

  // 同一组名的代码块合成一个选项卡; 先渲染一遍收集, 第二遍输出 (博客里是 zustand 全局表, 效果相同)
  let groups = new Map();
  let collecting = false;

  function Line({ tokens, classNames, getLineProps, getTokenProps }) {
    if (tokens.length === 1 && tokens[0].content === '\n') tokens[0].content = '';
    const props = getLineProps({ line: tokens, className: cx(classNames, line.codeLine) });
    const parts = tokens.map((token, key) => h('span', { key, ...getTokenProps({ token }) }));
    return h('span', props, h('span', { className: line.codeLineNumber }), h('span', { className: line.codeLineContent }, parts), h('br'));
  }

  function Simple({ children, className = '', metastring, title: titleProp, language: languageProp, fk = '', tab = false, dataLine }) {
    const tabClass = tab ? 'leetcode-tabs-content' : undefined;
    if (/[vV][sS][cC][oO][dD][eE]/.test(metastring || '')) return VsCode({ children, className, metastring, fk, tab, dataLine });
    const center = (body) => h('div', { className: tabClass, style: { textAlign: 'center' }, 'data-line': dataLine }, body);
    switch (fk.toLowerCase()) {
      case 'mermaid':
        return center(h('pre', { className: 'hx-mermaid' }, children));
      case 'latex':
      case 'katex':
        return center(h('span', { dangerouslySetInnerHTML: { __html: katex.renderToString(children, { throwOnError: false }) } }));
      case 'bilibili':
        return center(bilibili(metastring || ''));
      default:
        break;
    }
    let language = (languageProp ?? codeUtils.parseLanguage(className) ?? themeConfig.prism.defaultLanguage)?.toLowerCase();
    if (language === 'c++') language = 'cpp';
    const title = codeUtils.parseCodeBlockTitle(metastring) || titleProp;
    const { lineClassNames, code } = codeUtils.parseLines(children, { metastring, language, magicComments });
    const langClass = language && !className.includes(`language-${language}`) ? `language-${language}` : undefined;
    return h(
      'div',
      { className: cx(className, langClass, container.codeBlockContainer, 'theme-code-block'), style: prismVars, 'data-line': dataLine },
      title && h('div', { className: content.codeBlockTitle }, title),
      h(
        'div',
        { className: cx(content.codeBlockContent, tabClass), style: { borderTopLeftRadius: '0px', borderTopRightRadius: '0px' } },
        h(Highlight, { theme: prismTheme, code, language: language ?? 'text', prism: Prism }, ({ className: pc, tokens: lines, getLineProps, getTokenProps }) =>
          h(
            'pre',
            { tabIndex: 0, className: cx(pc, content.codeBlock, 'thin-scrollbar') },
            h(
              'code',
              { className: cx(content.codeBlockLines, content.codeBlockLinesWithNumbering) },
              lines.map((tokens, i) => h(Line, { key: i, tokens, classNames: lineClassNames[i], getLineProps, getTokenProps })),
            ),
          ),
        ),
        h(
          'div',
          { className: content.buttonGroup },
          fk && h('span', { className: content.languageName }, fk),
          // 代码横向放不下时博客才显示换行按钮; 预览页量过宽度后再决定显不显示
          h(
            'button',
            { type: 'button', className: 'clean-btn', 'aria-label': t('theme.CodeBlock.wordWrapToggle', 'Toggle word wrap'), title: t('theme.CodeBlock.wordWrapToggle', 'Toggle word wrap'), hidden: true, 'data-hx-wrap': wrap.wordWrapButtonEnabled || '' },
            icon(icons.wrap, wrap.wordWrapButtonIcon),
          ),
          h(
            'button',
            { type: 'button', 'aria-label': t('theme.CodeBlock.copyButtonAriaLabel', 'Copy code to clipboard'), title: t('theme.CodeBlock.copy', 'Copy'), className: cx('clean-btn', copy.copyButton), 'data-hx-copied': copy.copyButtonCopied || '' },
            h('span', { className: copy.copyButtonIcons, 'aria-hidden': 'true' }, icon(icons.copy, copy.copyButtonIcon), icon(icons.ok, copy.copyButtonSuccessIcon)),
          ),
        ),
      ),
    );
  }

  function bilibili(meta) {
    const m = (re) => (re.exec(meta) || [])[1];
    const av = m(/##[aA][vV](\d+)##/);
    const bv = m(/##[bB][vV]([0-9a-zA-Z]+)##/);
    if (!av && !bv) return h('span', { style: { color: '#ED6E69' } }, '解析失败! ', h('br'), ' 无法解析到av号或者bv号于: ', meta);
    const w = m(/##[wW](\d+%?)##/);
    const width = w ? (w.includes('%') ? w : `${w}px`) : '75%';
    const height = m(/##[hH](\d+)##/) || '400';
    const page = Number(m(/##[pP]=(\d+)##/)) || 1;
    const danmaku = m(/##danmaku=(false)##/) === 'false' ? 0 : 1;
    const id = bv ? `bvid=BV${bv}` : `aid=${av}`;
    return h('iframe', {
      src: `https://player.bilibili.com/player.html?isOutside=true&${id}&danmaku=${danmaku}&high_quality=1&autoplay=0&p=${page}`,
      allowFullScreen: true,
      title: 'Bilibili Video',
      sandbox: 'allow-top-navigation allow-same-origin allow-forms allow-scripts',
      style: { width, height: `${height}px` },
    });
  }

  // 博客里是只在浏览器加载的 Monaco 编辑器; 预览用同样的外框, 里面放静态高亮的代码
  function VsCode({ children, className, metastring, fk, tab, dataLine }) {
    const bar = (cls) =>
      h(
        'div',
        { className: cls, style: { display: 'flex', justifyContent: 'space-between', width: '100%' } },
        h('div', { style: { display: 'flex', alignItems: 'center' }, className: 'leetcode-vscode-title' }, fk),
        h('div', { style: { display: 'flex', alignItems: 'center', justifyContent: 'flex-end' } },
          h('button', { className: `${cls} tabs__item` }, h(FaUndo, { style: faStyle }), '还原'),
          h('button', { className: `${cls} tabs__item` }, h(FaCopy, { style: faStyle }), '复制')),
      );
    const body = h('div', { className: tab ? 'leetcode-tabs-content-on-vscode' : 'leetcode-tabs-content' },
      Simple({ children, className, metastring: (metastring || '').replace(/[vV][sS][cC][oO][dD][eE]/g, ''), fk: '', tab: false }));
    if (tab) return h('div', { style: { width: '100%', height: 'auto' }, 'data-line': dataLine }, body, bar('leetcode_tabst-on-vscode'));
    return h('div', { style: { width: '100%', height: 'auto', marginTop: '20px', marginBottom: '20px' }, 'data-line': dataLine }, bar('leetcode_tabs'), body);
  }

  function Group(props, fk, name, title) {
    let g = groups.get(name);
    if (!g) groups.set(name, (g = { head: title, list: [] }));
    if (!g.list.some((it) => it.title === title)) g.list.push({ props, fk, title });
    if (collecting || g.head !== title) return null;
    return h(
      'div',
      { className: 'leetcode_tabs_block', 'data-line': props.dataLine },
      h(
        'div',
        { className: cx('tabs-container', tabs.tabList) },
        h('ul', { role: 'tablist', 'aria-orientation': 'horizontal', className: 'tabs leetcode_tabs' },
          g.list.map((it, i) =>
            h('li', { key: i, role: 'tab', tabIndex: i ? -1 : 0, 'aria-selected': i === 0, className: cx('tabs__item', tabs.tabItem, i === 0 && 'tabs__item--active') }, it.title))),
        h('div', { className: 'margin-top--md' },
          g.list.map((it, i) =>
            h('div', { key: i, role: 'tabpanel', className: tabItem.tabItem, hidden: i !== 0 }, h(Simple, { ...it.props, fk: it.fk, tab: true, dataLine: undefined })))),
      ),
    );
  }

  function CodeBlockString({ children, className = '', metastring, title, showLineNumbers, language, ...rest }) {
    const dataLine = rest['data-line'];
    const fk = className.length ? className.split('-')[1] : '';
    const match = metastring && metastring.match(/\[(.+?)-(.+)\]/);
    if (match) {
      const props = { children, className: '', metastring: metastring.replace(/\[(.+?)-(.+)\]/, ''), title, language: fk, dataLine };
      return Group(props, fk, match[1], match[2]);
    }
    return h(Simple, { children, className, metastring, title, language, fk, dataLine });
  }

  // MDXComponents 的 code: 不含换行的是行内代码, 否则是代码块
  function code(props) {
    const kids = React.Children.toArray(props.children);
    const inline = props.children !== undefined && kids.every((el) => typeof el === 'string' && !el.includes('\n'));
    if (inline) return h('code', props);
    const text = kids.some((el) => React.isValidElement(el)) ? props.children : kids.join('');
    return h(CodeBlockString, { ...props, children: text });
  }

  // MDX 的 pre 只包着代码块; 源码行号转给里面的 code
  function pre(props) {
    const child = React.Children.only(props.children);
    return React.isValidElement(child) ? React.cloneElement(child, { 'data-line': props['data-line'] }) : child;
  }

  return {
    components: { code, pre },
    begin(collect) {
      collecting = collect;
      if (collect) groups = new Map();
    },
    hasGroups: () => groups.size > 0,
  };
}
