// 文章页的外框: 照博客 swizzle 的 BlogLayout, BlogPostPage, BlogPostItem 的头 (标题, 日期, 阅读时间, 作者) 与尾 (标签, 编辑此页, 最后更新)
import { execFileSync } from 'node:child_process';
import fs from 'node:fs';
import path from 'node:path';
import { pathToFileURL } from 'node:url';

export function pageParts(site, React, repo) {
  const h = React.createElement;
  const { cssModule, t, svg, siteConfig, blog, req, TC } = site;
  const cx = (...a) => a.filter(Boolean).join(' ') || undefined;
  const yaml = req('js-yaml');
  const readingTime = req('reading-time');
  const blogDir = path.join(repo, blog.path || 'blog');
  const css = {
    title: cssModule('src/theme/BlogPostItem/Header/Title/styles.module.css'),
    info: cssModule('src/theme/BlogPostItem/Header/Info/styles.module.css'),
    authors: cssModule('src/theme/BlogPostItem/Header/Authors/styles.module.css'),
    author: cssModule(TC + 'theme/Blog/Components/Author/styles.module.css'),
    socials: cssModule(TC + 'theme/Blog/Components/Author/Socials/styles.module.css'),
    tags: cssModule(TC + 'theme/TagsListInline/styles.module.css'),
    tag: cssModule(TC + 'theme/Tag/styles.module.css'),
    edit: cssModule(TC + 'theme/Icon/Edit/styles.module.css'),
    meta: cssModule(TC + 'theme/EditMetaRow/styles.module.css'),
    layout: cssModule(TC + 'theme/Layout/styles.module.css'),
  };
  const locale = siteConfig.i18n.defaultLocale;
  const fmtDate = (d, month) => new Intl.DateTimeFormat(locale, { day: 'numeric', month, year: 'numeric', timeZone: 'UTC' }).format(d);
  const staticUrl = (p) => pathToFileURL(path.join(repo, 'static', p)).href;

  const readYaml = (file) => {
    try {
      return yaml.load(fs.readFileSync(path.join(blogDir, file), 'utf8')) || {};
    } catch {
      return {};
    }
  };

  // git 的最后提交 (作者, 时间), 每个文件只查一次
  const lastCommit = new Map();
  function lastUpdated(abs) {
    if (!lastCommit.has(abs)) {
      let m = null;
      try {
        m = /^(\d+),(.*)$/.exec(execFileSync('git', ['log', '-1', '--format=%at,%an', '--', abs], { cwd: repo, encoding: 'utf8' }).trim());
      } catch {
        // 不在 git 里
      }
      lastCommit.set(abs, m && { at: new Date(Number(m[1]) * 1000), by: m[2] });
    }
    return lastCommit.get(abs);
  }

  const socialIcon = (platform) => {
    if (platform === 'github') {
      const s = svg('Icon/Socials/GitHub/index.js');
      return { s, label: 'GitHub', extra: { width: '1em', height: '1em', preserveAspectRatio: 'xMidYMid', style: { '--dark': '#000', '--light': '#fff' } }, cls: cssModule(TC + 'theme/Icon/Socials/GitHub/styles.module.css').githubSvg };
    }
    const s = svg('Icon/Socials/Default/index.js');
    return { s, label: platform, extra: { width: '1em', height: '1em', fill: 'none', stroke: 'currentColor', strokeWidth: 2, strokeLinecap: 'round', strokeLinejoin: 'round' } };
  };
  const socialUrl = (platform, v) => (/^https?:/.test(v) ? v : { github: `https://github.com/${v}`, x: `https://x.com/${v}`, twitter: `https://twitter.com/${v}` }[platform] || v);

  function Author({ a }) {
    const link = a.url || (a.email && `mailto:${a.email}`) || undefined;
    const ext = (props, ...kids) => h('a', { ...props, target: '_blank', rel: 'noopener noreferrer' }, ...kids);
    const maybe = (kid) => (link ? ext({ href: link }, kid) : kid);
    return h(
      'div',
      { className: 'avatar margin-bottom--sm' },
      a.image_url && (link ? ext({ href: link, className: 'avatar__photo-link' }, h('img', { className: cx('avatar__photo', css.author.authorImage), src: a.image_url.trim(), alt: a.name })) : h('img', { className: cx('avatar__photo', css.author.authorImage), src: a.image_url.trim(), alt: a.name })),
      (a.name || a.title) &&
        h(
          'div',
          { className: cx('avatar__intro', css.author.authorDetails) },
          h('div', { className: 'avatar__name' }, a.name && maybe(h('span', { className: css.author.authorName }, a.name))),
          a.title && h('small', { className: css.author.authorTitle, title: a.title }, a.title),
          h(
            'div',
            { className: css.socials.authorSocials },
            Object.entries(a.socials || {}).map(([p, v]) => {
              const { s, label, extra, cls } = socialIcon(p);
              return ext(
                { key: p, href: socialUrl(p, v), className: css.socials.authorSocialLink, title: label },
                h('svg', { xmlns: 'http://www.w3.org/2000/svg', viewBox: s.viewBox, ...extra, className: cx(css.socials.authorSocialLink, cls) }, ...s.paths.map((d) => h('path', d === 'M0 0h24v24H0z' ? { stroke: 'none', d, fill: 'none' } : { d }))),
              );
            }),
          ),
        ),
    );
  }

  function header(fm, rel, content, contentTitle) {
    const authorsMap = readYaml('authors.yml');
    const names = [].concat(fm.authors || []);
    const authors = names.map((n) => (typeof n === 'string' ? authorsMap[n] || { name: n } : n));
    let date = fm.date ? new Date(fm.date) : null;
    const m = !date && /(\d{4})[-/](\d{1,2})[-/](\d{1,2})/.exec(rel);
    if (m) date = new Date(Date.UTC(+m[1], +m[2] - 1, +m[3]));
    const minutes = Math.ceil(readingTime(content).minutes);
    const single = authors.length === 1;
    return h(
      'header',
      null,
      h('h1', { className: css.title.title, style: { textAlign: 'center', whiteSpace: 'nowrap' } }, fm.title || contentTitle || ''),
      h(
        'div',
        { className: cx(css.info.container, 'margin-vert--md'), style: { textAlign: 'center' } },
        date && !isNaN(date) && h('time', { dateTime: date.toISOString() }, fmtDate(date, 'long')),
        blog.showReadingTime !== false && ' · ',
        blog.showReadingTime !== false && t('theme.blog.post.readingTime.plurals', '{readingTime} min read', { readingTime: minutes }).split('|').pop(),
      ),
      authors.length > 0 &&
        h('div', { className: 'margin-top--md margin-bottom--sm row' },
          authors.map((a, i) => h('div', { key: i, className: cx(single ? 'col col--12' : 'col col--6', css.authors.authorCol) }, h(Author, { a })))),
    );
  }

  function footer(fm, abs) {
    const tagsMap = readYaml('tags.yml');
    const tags = [].concat(fm.tags || []).map((k) => {
      const d = tagsMap[k] || {};
      return { label: d.label || String(k), permalink: `/${blog.routeBasePath || 'blog'}/tags/${(d.permalink || String(k)).replace(/^\//, '')}`, description: d.description };
    });
    const editUrl = typeof blog.editUrl === 'string' ? blog.editUrl + path.relative(repo, abs).split(path.sep).join('/') : null;
    const last = blog.showLastUpdateTime ? lastUpdated(abs) : null;
    const edit = svg('Icon/Edit/index.js');
    return h(
      'footer',
      { className: 'docusaurus-mt-lg' },
      tags.length > 0 &&
        h('div', { className: 'row margin-top--sm theme-blog-footer-edit-meta-row' },
          h('div', { className: 'col' },
            h('b', null, t('theme.tags.tagsListLabel', 'Tags:')),
            h('ul', { className: cx(css.tags.tags, 'padding--none', 'margin-left--sm') },
              tags.map((g, i) => h('li', { key: i, className: css.tags.tag }, h('a', { href: g.permalink, title: g.description, className: cx(css.tag.tag, css.tag.tagRegular) }, g.label)))))),
      (editUrl || last) &&
        h('div', { className: 'row margin-top--sm theme-blog-footer-edit-meta-row' },
          h('div', { className: 'col' },
            editUrl && h('a', { href: editUrl, target: '_blank', rel: 'noopener noreferrer', className: 'theme-edit-this-page' },
              h('svg', { fill: 'currentColor', height: '20', width: '20', viewBox: edit.viewBox, className: css.edit.iconEdit, 'aria-hidden': 'true' }, h('g', null, ...edit.paths.map((d) => h('path', { d })))),
              t('theme.common.editThisPage', 'Edit this page'))),
          h('div', { className: cx('col', css.meta.lastUpdated) },
            last && h('span', { className: 'theme-last-updated' }, '最后', '由 ', h('b', null, last.by), ' ', '于 ', h('b', null, h('time', { dateTime: last.at.toISOString() }, fmtDate(last.at, 'short'))), ' ', '更新'))),
    );
  }

  // BlogPostPage 在文章后面加的赞赏与版权两行
  function after(A) {
    const icon = (name, alt) => h('div', { className: 'icon-container', style: { marginLeft: '10px' } },
      h('img', { src: staticUrl(`default-icons/${name}.svg`), alt, className: 'icon' }),
      h('img', { src: staticUrl(`img/${name}_qr_code.png`), alt: 'QR Code', className: 'qr-code' }));
    return [
      h('div', { key: 'tip', style: { display: 'flex', justifyContent: 'flex-end', marginTop: '20px', flexWrap: 'wrap', alignItems: 'center', gap: '4px' } }, '请作者喝奶茶:', icon('alipay', 'Alipay Icon'), icon('wechat', 'Alipay Icon')),
      h('div', { key: 'cc', style: { display: 'flex', justifyContent: 'flex-end', flexWrap: 'wrap' } },
        h('span', { style: { fontSize: '12px' } }, '本文遵循 ', h('img', { src: staticUrl('default-icons/cc.svg'), alt: 'CC', style: { width: '14px', verticalAlign: 'middle' } }), ' ',
          h(A, { href: 'https://creativecommons.org/licenses/by-sa/4.0/' }, 'CC 4.0 BY-SA'), ' 版权协议, 转载请标明出处')),
    ];
  }

  // BlogLayout 的正文列与 BlogWithCats 的三层容器; 侧边栏, 目录与导航栏不画
  function layout(article, extra) {
    return h('div', { className: cx('main-wrapper', css.layout.mainWrapper) },
      h('div', { className: 'row', style: { width: '100%', padding: 0, margin: 0 } },
        h('main', { className: 'col', style: { padding: 0 } },
          h('div', { className: 'row', style: { padding: 0, margin: 0 } },
            h('div', { className: 'col', style: { padding: 0, maxWidth: '100%', width: '100%' } },
              h('div', { className: 'blog-container' },
                h('div', { className: 'blog-content-wrapper', style: { maxWidth: '900px' } },
                  h('div', { className: 'blog-content' }, article, extra))))))));
  }

  return { header, footer, after, layout };
}
