// 博客自己的组件里正文会用到的: 引用关系框 (src/components/NoteReferences), 照它的 DOM 输出, 三个标签页都画, 预览页点标签切换
export function blogComponents(site, React) {
  const h = React.createElement;
  const css = site.cssModule('src/components/NoteReferences/styles.module.css');
  const { FaExternalLinkAlt, FaArrowRight, FaArrowLeft, FaBullseye } = site.req('react-icons/fa');

  const parse = (raw) => {
    if (raw && typeof raw === 'object') return raw;
    try {
      return JSON.parse(raw) || {};
    } catch {
      return {};
    }
  };

  function NoteReferences({ data }) {
    const p = parse(data);
    const tabs = [
      { key: 'out', label: '本文引用', icon: FaArrowRight, list: p.out || [], empty: '本文没有引用站内其它文档。' },
      { key: 'in', label: '本文被引用', icon: FaArrowLeft, list: p.in || [], empty: '还没有别的文档引用本文。' },
      { key: 'ext', label: '站外来源', icon: FaExternalLinkAlt, list: p.ext || [], empty: '本文没有引用站外来源。' },
    ];
    const internal = (edges) =>
      h('ul', { className: css.list }, edges.map(([permalink, title], i) =>
        h('li', { key: i }, h('a', { href: permalink, className: css.link }, title || permalink))));
    const external = (edges) =>
      h('ul', { className: css.list }, edges.map(([url, label], i) => {
        let host = url;
        try {
          host = new URL(url).hostname.replace(/^www\./, '');
        } catch {
          // 不是完整网址时照原样显示
        }
        return h('li', { key: i }, h('a', { href: url, target: '_blank', rel: 'noreferrer', className: css.link, title: url },
          h(FaExternalLinkAlt, { size: 10, className: css.icon }), h('span', { className: css.extText }, label ? `${host}@${label}` : host)));
      }));
    return h(
      'section',
      { className: css.box, 'aria-label': '引用关系', 'data-hx-tabs': css.tabActive + ' ' + css.tab },
      h('div', { className: css.tabs, role: 'tablist' }, tabs.map((t, i) =>
        h('button', { key: t.key, role: 'tab', 'aria-selected': i === 0, className: i === 0 ? css.tabActive : css.tab }, h(t.icon, { size: 10 }), ` ${t.label} (${t.list.length})`))),
      tabs.map((t, i) =>
        h('div', { key: t.key, className: css.panel, hidden: i !== 0 },
          t.list.length
            ? t.key === 'ext' ? external(t.list) : internal(t.list)
            : h('p', { className: css.empty }, h(FaBullseye, { size: 10, className: css.icon }), ` ${t.empty}`))),
    );
  }

  return { NoteReferences };
}
