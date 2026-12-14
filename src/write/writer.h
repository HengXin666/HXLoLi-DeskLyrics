// 写作页的本机一侧: 主窗口 QML 里的 writer, 也经 QWebChannel 以 hx 交给编辑器网页 (web/);
// 文件, 配置, 新建, 图片, 外部编辑器, 快速预览与精确预览, 发布, snippets, 编辑器选项;
// 标签页与光标等编辑状态由网页报上来
#pragma once

#include "write/vscode_theme.h"
#include "write/write_config.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QVariantList>

namespace hxdl::write {

class BlogRender;
class ExactPreview;
class GitRepo;
class Publisher;

class Writer : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString profileName READ profileName NOTIFY configChanged)
    Q_PROPERTY(QString repo READ repo NOTIFY configChanged)
    Q_PROPERTY(bool hasRepo READ hasRepo NOTIFY configChanged)
    Q_PROPERTY(QVariantList kinds READ kinds NOTIFY configChanged)
    Q_PROPERTY(QString mergeHint READ mergeHint NOTIFY configChanged)
    Q_PROPERTY(bool hasExact READ hasExact NOTIFY configChanged)
    Q_PROPERTY(QString editorName READ editorName NOTIFY configChanged)
    Q_PROPERTY(QString configFile READ configFile CONSTANT)
    Q_PROPERTY(QString webDir READ webDir CONSTANT)
    // 设置页的写作一节
    Q_PROPERTY(int fontSize READ fontSize WRITE setFontSize NOTIFY configChanged)
    Q_PROPERTY(bool wordWrap READ wordWrap WRITE setWordWrap NOTIFY configChanged)
    Q_PROPERTY(bool timer READ timer WRITE setTimer NOTIFY configChanged)
    Q_PROPERTY(bool snippetSuggest READ snippetSuggest WRITE setSnippetSuggest NOTIFY configChanged)
    Q_PROPERTY(bool snippetVscode READ snippetVscode WRITE setSnippetVscode NOTIFY configChanged)
    Q_PROPERTY(bool followVscode READ followVscode WRITE setFollowVscode NOTIFY configChanged)
    Q_PROPERTY(QString vscodeSettings READ vscodeSettings WRITE setVscodeSettings NOTIFY configChanged)
    Q_PROPERTY(QString vscodeStatus READ vscodeStatus NOTIFY configChanged)
    // VSCode 配色主题给文件树用的部分 {theme, type, colors, icons}; 没沿用或没找到时 theme 为空
    Q_PROPERTY(QJsonObject look READ look NOTIFY lookChanged)
    // 写作页布局 {tree, preview: 像素宽, player: full|mini|hidden}, 记在 write.json 的 ui.layout
    Q_PROPERTY(QJsonObject layout READ layout NOTIFY configChanged)
    // 网页报上来的: 标签 [{rel, name, dirty}] 与其余编辑状态 {active, saved, words, line, column, conflict, ready};
    // 分开是为了光标移动时标签栏不重建
    Q_PROPERTY(QJsonArray tabs READ tabs NOTIFY tabsChanged)
    Q_PROPERTY(QJsonObject doc READ doc NOTIFY docChanged)
    Q_PROPERTY(QJsonObject exact READ exactState NOTIFY exactChanged)
    Q_PROPERTY(QJsonObject publishing READ publishState NOTIFY publishChanged)
    // Git 状态 {files, dirs, under: {rel: 字母}, head, colors: {字母: 颜色}}; 博客目录不是 Git 仓库时没有 files
    Q_PROPERTY(QJsonObject git READ git NOTIFY gitChanged)
public:
    explicit Writer(QObject *parent = nullptr);

    // 命令行 --new <类型> [--title] / --open; 页面没就绪时先存着
    void requestNew(const QString &kind, const QString &title);
    void requestOpen(const QString &rel);
    bool busy() const;

    QString profileName() const { return p_.name; }
    QString repo() const { return p_.repo; }
    bool hasRepo() const;
    QVariantList kinds() const;
    QString mergeHint() const;
    bool hasExact() const { return !p_.exact.command.isEmpty() || !p_.exact.url.isEmpty(); }
    QString editorName() const { return p_.editor.command; }
    QString configFile() const { return configPath(); }
    QString webDir() const { return webDir_; }
    int fontSize() const;
    void setFontSize(int px);
    bool wordWrap() const;
    void setWordWrap(bool on);
    bool timer() const;
    void setTimer(bool on);
    bool snippetSuggest() const;
    void setSnippetSuggest(bool on);
    bool snippetVscode() const { return p_.snippets.vscode; }
    void setSnippetVscode(bool on);
    bool followVscode() const;
    void setFollowVscode(bool on);
    QString vscodeSettings() const;
    void setVscodeSettings(const QString &path);
    QString vscodeStatus() const;
    QJsonObject look() const;
    QJsonObject layout() const { return ui().value(QStringLiteral("layout")).toObject(); }
    QJsonArray tabs() const { return tabs_; }
    QJsonObject doc() const { return doc_; }
    QJsonObject exactState() const;
    QJsonObject publishState() const;
    QJsonObject git() const;

    // 给 QML: 交给网页做的事 ({type: activate|close|reload|overwrite|preview|exact|vscode|publish, ...})
    Q_INVOKABLE void command(const QJsonObject &req) { post(req); }
    // 新建并打开; 出错时发 toast
    Q_INVOKABLE void create(const QString &kind, const QString &title);
    Q_INVOKABLE void setRepo(const QString &dir);
    // 选博客仓库时对当前文件夹的说明 {text, good}
    Q_INVOKABLE QJsonObject describeRepo(const QString &dir) const;
    Q_INVOKABLE QVariantList places() const;
    Q_INVOKABLE void openConfigFile();
    Q_INVOKABLE void resetConfig();
    // 回到窗口时: write.json 可能在外部改过
    Q_INVOKABLE void reload();
    Q_INVOKABLE void cancelPublish();
    // 拖完分隔条, 切换播放器形态时调用; 主窗口与网页都用
    Q_INVOKABLE void setLayout(const QString &key, const QJsonValue &value);

    // 给网页
    Q_INVOKABLE QJsonObject config() const { return cfg_; }
    Q_INVOKABLE QJsonObject info() const;
    // Monaco 选项: 本程序的默认值, 开了沿用 VSCode 时叠上 VSCode 的编辑器设置
    Q_INVOKABLE QJsonObject editorOptions(const QString &language) const;
    // 编辑器用的 VSCode 主题 {name, type, colors, tokenColors}; 没有时为空
    Q_INVOKABLE QJsonObject editorTheme() const;
    // 文件树一行的 VSCode 图标主题图标 (file:// 地址), 没有时为空
    Q_INVOKABLE QString fileIcon(const QString &name, bool dir, bool open, bool root) const;
    Q_INVOKABLE QJsonArray list(const QString &rel) const;
    // 文件树右键菜单: 成功返回 {rel}, 失败返回 {error} 并发 toast; 打开的标签跟着改名或关掉
    Q_INVOKABLE QJsonObject createEntry(const QString &parentRel, const QString &name, bool dir);
    Q_INVOKABLE QJsonObject renameEntry(const QString &rel, const QString &name);
    Q_INVOKABLE QJsonObject removeEntry(const QString &rel);
    Q_INVOKABLE QJsonObject read(const QString &rel) const;
    // 图片的 {url, width, height, bytes, mtime}; 文件树与编辑器悬停用; 不是图片时为 {error}
    Q_INVOKABLE QJsonObject imageInfo(const QString &rel) const;
    // 改名后改其它文档里指向它的链接 (askRelink 问过之后调用)
    Q_INVOKABLE void relink(const QString &from, const QString &to);
    // 编辑器行槽对比用: HEAD 里这篇的内容 {text}; 未跟踪或不是 Git 仓库时为空
    Q_INVOKABLE QJsonObject gitBase(const QString &rel) const;
    Q_INVOKABLE QJsonObject write(const QString &rel, const QString &text, double mtime);
    Q_INVOKABLE QJsonObject stat(const QString &rel) const;
    Q_INVOKABLE QJsonObject saveAsset(const QString &docRel, const QString &base64, const QString &ext,
                                      const QString &name);
    Q_INVOKABLE QString openInEditor(const QString &rel, int line, int column);
    Q_INVOKABLE void openUrl(const QString &url);
    // 快速预览: 交给渲染进程, 结果从 previewEvent 回来
    Q_INVOKABLE void renderPreview(const QString &rel, const QString &text);
    Q_INVOKABLE void exactStart(const QString &rel, const QString &text);
    Q_INVOKABLE void exactStop();
    Q_INVOKABLE QString exactUrl(const QString &rel, const QString &text) const;
    Q_INVOKABLE void publish(const QString &rel, bool dryRun);
    Q_INVOKABLE QJsonObject snippets() const;
    Q_INVOKABLE QString clipboardText() const;
    Q_INVOKABLE void report(const QJsonObject &doc);
    Q_INVOKABLE void notify(const QString &text, bool error);
    Q_INVOKABLE void shortcut(const QString &name) { emit shortcutPressed(name); }
    // 页面就绪后取走排队的请求
    Q_INVOKABLE QJsonArray takePending();

signals:
    void request(const QJsonObject &req); // 交给网页: {type: open, rel, line, column} 及 command() 的各种
    void exactChanged(const QJsonObject &state);
    void previewEvent(const QJsonObject &m); // 渲染进程的输出, 见 write/blog_render.h
    void publishChanged();
    void configChanged();
    void lookChanged();
    void gitChanged();
    void tabsChanged();
    void docChanged();
    void treeChanged(); // 文件树外的写入 (存图) 加了文件
    void toast(const QString &text, bool error);
    void askTitle(const QString &kind); // --new 要标题的类型却没给标题
    // VSCode 的 markdown.updateLinksOnFileMove.enabled 为 prompt 时, 改名后问要不要改 docs 篇文档里的 links 处链接
    void askRelink(const QString &from, const QString &to, int links, int docs);
    void shortcutPressed(const QString &name);

private:
    void post(const QJsonObject &req);
    void openCreated(const QJsonObject &r);
    QJsonObject ui() const { return cfg_.value(QStringLiteral("ui")).toObject(); }
    void setUi(const QString &key, const QJsonValue &v);
    void apply(const QJsonObject &cfg);
    void refreshLook();
    void watchGit();
    void relinkAfterRename(const QString &from, const QString &to);

    QString webDir_;
    QJsonObject cfg_;
    Profile p_;
    ExactPreview *exact_;
    BlogRender *render_;
    Publisher *pub_;
    GitRepo *git_;
    QJsonArray pending_;
    QJsonArray tabs_;
    QJsonObject doc_;
    bool pageReady_ = false;
    VscodeLook look_;
};

// 网页资源目录: $HXDL_WRITE_WEB, 构建目录的 share/, 安装后的 ../share/; 没有时为空
QString findWebDir();

} // namespace hxdl::write
