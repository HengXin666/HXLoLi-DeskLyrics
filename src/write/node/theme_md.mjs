// 正文元素: 标题锚点, details, 提示块, 链接, 图片, 任务列表; 照 theme-classic 与博客 swizzle 的 MDXComponents 出 DOM
export function mdComponents(site, React) {
  const h = React.createElement;
  const { cssModule, t, svg, themeConfig, TC } = site;
  const cx = (...a) => a.filter(Boolean).join(' ') || undefined;
  const heading = cssModule(TC + 'theme/Heading/styles.module.css');
  const detailsClassic = cssModule(TC + 'theme/Details/styles.module.css');
  const detailsCommon = cssModule('node_modules/@docusaurus/theme-common/lib/components/Details/styles.module.css');
  const adm = cssModule(TC + 'theme/Admonition/Layout/styles.module.css');
  const ul = cssModule(TC + 'theme/MDXComponents/Ul/styles.module.css');
  const hideOnScroll = themeConfig.navbar && themeConfig.navbar.hideOnScroll;
  const { FaEdit } = site.req('react-icons/fa');
  const faStyle = { marginRight: '5px', animation: 'checkmark 0.5s ease-in-out' };

  const text = (node) => {
    if (typeof node === 'string' || typeof node === 'number') return String(node);
    if (Array.isArray(node)) return node.map(text).join('');
    if (React.isValidElement(node)) return text(node.props.children);
    return '';
  };

  const Heading = (As) => ({ id, ...props }) => {
    if (As === 'h1' || !id) return h(As, { ...props, id: undefined });
    const label = t('theme.common.headingLinkTitle', 'Direct link to {heading}', { heading: typeof props.children === 'string' ? props.children : id });
    return h(
      As,
      { ...props, id, className: cx('anchor', hideOnScroll ? heading.anchorWithHideOnScrollNavbar : heading.anchorWithStickyNavbar, props.className) },
      props.children,
      h('a', { href: `#${id}`, className: 'hash-link', 'aria-label': label, title: label }, '\u200b'),
    );
  };

  // 收起状态同博客页面加载完后的样子 (Collapsible 已挂上内联样式); 预览页点 summary 时切换
  function details(props) {
    const items = React.Children.toArray(props.children);
    const summary = items.find((it) => React.isValidElement(it) && it.type === 'summary');
    const rest = items.filter((it) => it !== summary);
    const open = !!props.open;
    return h(
      'details',
      {
        ...props,
        open: open || undefined,
        'data-collapsed': String(!open),
        className: cx(detailsCommon.details, detailsCommon.isBrowser, 'alert alert--info', detailsClassic.details, props.className),
      },
      summary || h('summary', null, 'Details'),
      h(
        'div',
        { style: open ? { display: 'block', overflow: 'visible', height: 'auto' } : { display: 'none', overflow: 'hidden', height: '0px' } },
        h('div', { className: detailsCommon.collapsibleContent }, rest),
      ),
    );
  }

  const icon = (name) => {
    const s = svg(`Admonition/Icon/${name}.js`);
    return h('svg', { viewBox: s.viewBox }, ...s.paths.map((d) => h('path', { fillRule: s.evenodd ? 'evenodd' : undefined, d })));
  };
  const TYPES = {
    note: ['alert alert--secondary', 'Note', t('theme.admonition.note', 'note')],
    tip: ['alert alert--success', 'Tip', t('theme.admonition.tip', 'tip')],
    info: ['alert alert--info', 'Info', t('theme.admonition.info', 'info')],
    warning: ['alert alert--warning', 'Warning', t('theme.admonition.warning', 'warning')],
    danger: ['alert alert--danger', 'Danger', t('theme.admonition.danger', 'danger')],
    secondary: ['alert alert--secondary', 'Note', 'secondary'],
    important: ['alert alert--info', 'Info', 'important'],
    success: ['alert alert--success', 'Tip', 'success'],
    caution: ['alert alert--warning', 'Warning', t('theme.admonition.caution', 'caution')],
  };

  function admonition(props) {
    const items = React.Children.toArray(props.children);
    const wrapper = items.find((it) => React.isValidElement(it) && it.type === 'mdxAdmonitionTitle');
    const rest = items.filter((it) => it !== wrapper);
    const [infima, iconName, fallbackTitle] = TYPES[props.type] || TYPES.info;
    const title = props.title ?? (wrapper ? wrapper.props.children : fallbackTitle);
    return h(
      'div',
      { className: cx('theme-admonition', `theme-admonition-${props.type}`, adm.admonition, infima, props.className), 'data-line': props['data-line'] },
      h('div', { className: adm.admonitionHeading }, h('span', { className: adm.admonitionIcon }, icon(iconName)), title),
      rest.length ? h('div', { className: adm.admonitionContent }, rest) : null,
    );
  }

  // 博客的 MDXComponents/A: 普通链接都包成 HXLink; 指向演示页的链接在博客里是嵌入的 PPT
  function a(props) {
    const href = props.href || '';
    const label = text(props.children);
    const path = href.split(/[?#]/, 1)[0].toLowerCase();
    const ppt = /##\s*PPT\b/i.test(label) || /(^|\s)#ppt(?=\s|##|$)/i.test(label);
    if (path.endsWith('.tsx') || (ppt && /\.html?$/.test(path))) return h('div', { className: 'hx-preview-ph' }, `PPT: ${label || href}`);
    return h(
      'span',
      { className: 'tailwind' },
      h(
        'a',
        { href, className: 'relative inline-block transition-all duration-300 text-fuchsia-400 hover:text-pink-700', target: '_blank', rel: 'noopener noreferrer' },
        props.children,
        h('span', { className: 'absolute right-0 bottom-0 h-0.5 bg-purple-700 w-0 transition-all duration-500' }),
        h('span', { className: 'absolute left-0 bottom-0 h-0.5 bg-purple-700 w-0' }),
      ),
    );
  }

  // 博客的 MDXComponents/Img: ##w数字## 定宽, ##r数字## 圆角 (默认 10px); .svg 当 draw.io 图, 带编辑栏
  function img({ alt, src = '', ...props }) {
    const m = (re) => (re.exec(alt || '') || [])[1];
    const w = m(/##[wW](\d+%?)##/);
    const width = w ? (w.includes('%') ? w : `${w}px`) : undefined;
    const r = m(/##[rR](\d+)##/);
    if (!/\.svg($|[?#])/.test(src)) return h('img', { alt, src, ...props, style: { cursor: 'zoom-in', width, borderRadius: r ? `${r}px` : '10px' } });
    return h(
      'div',
      { style: { width: '100%', height: 'auto', marginTop: '20px', marginBottom: '20px' } },
      h('div', { className: 'leetcode_tabs', style: { display: 'flex', justifyContent: 'space-between', width: '100%' } },
        h('div', { style: { display: 'flex', alignItems: 'center' }, className: 'leetcode-vscode-title' }, 'draw.io'),
        h('div', { style: { display: 'flex', alignItems: 'center', justifyContent: 'flex-end' } }, h('button', { className: 'leetcode_tabs tabs__item' }, h(FaEdit, { style: faStyle }), '编辑'))),
      h('div', { className: 'leetcode-tabs-content' },
        h('img', { alt, src, ...props, style: { cursor: 'zoom-in', width: width || 'auto', borderRadius: r ? `${r}px` : '10px' } })),
    );
  }

  return {
    h1: Heading('h1'), h2: Heading('h2'), h3: Heading('h3'), h4: Heading('h4'), h5: Heading('h5'), h6: Heading('h6'),
    details,
    Details: details,
    admonition,
    a,
    img,
    ul: (props) => h('ul', { ...props, className: props.className && cx(props.className, props.className.includes('contains-task-list') && ul.containsTaskList) }),
    Head: () => null,
  };
}
