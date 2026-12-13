// 写作文件树: VSCode 主题与图标主题的查找, 右键菜单的新建, 重命名, 删除
#include "write/entries.h"
#include "write/vscode_theme.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace hxdl::write;

namespace {

// JSON 用单引号写, 落盘前换成双引号
void put(const QString &path, QByteArray text) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(text.replace('\'', '"'));
}

} // namespace

class TestWriteTree : public QObject {
    Q_OBJECT
private slots:
    void themeAndIconsFromExtensions() {
        QTemporaryDir tmp;
        const QString ext = tmp.filePath("ext");
        put(tmp.filePath("settings.json"),
            "{ // 注释\n \"workbench.colorTheme\": \"Dark Pro\", \"workbench.iconTheme\": \"icons\", }");
        put(ext + "/a.theme-1.0.0/package.json",
            "{'contributes': {'themes': [{'label': 'Dark Pro', 'path': './themes/dark.json'}]}}");
        put(ext + "/a.theme-1.0.0/themes/base.json",
            "{'type': 'dark', 'colors': {'editor.background': '#000000', 'sideBar.background': '#111111'}}");
        put(ext + "/a.theme-1.0.0/themes/dark.json",
            "{'include': './base.json', 'colors': {'editor.background': '#23272e'},"
            " 'tokenColors': [{'scope': 'markup.heading', 'settings': {'foreground': '#e06c75'}}]}");
        put(ext + "/b.icons-2.0.0/package.json",
            "{'contributes': {'iconThemes': [{'id': 'icons', 'path': './dist/theme.json'}]}}");
        put(ext + "/b.icons-2.0.0/dist/theme.json",
            "{'iconDefinitions': {'_file': {'iconPath': '../icons/file.svg'}, '_md': {'iconPath': '../icons/md.svg'},"
            " '_folder': {'iconPath': '../icons/folder.svg'}, '_docs': {'iconPath': '../icons/docs.svg'}},"
            " 'file': '_file', 'folder': '_folder', 'folderExpanded': '_folder',"
            " 'folderNames': {'docs': '_docs'}, 'languageIds': {'markdown': '_md'}}");
        for (const char *svg : {"file", "md", "folder", "docs"})
            put(ext + "/b.icons-2.0.0/icons/" + svg + ".svg", "<svg/>");

        const VscodeLook look = readVscodeLook(tmp.filePath("settings.json"), {ext});
        QVERIFY2(look.error.isEmpty(), qPrintable(look.error));
        QCOMPARE(look.type, QStringLiteral("dark"));
        QCOMPARE(look.colors["editor.background"].toString(), QStringLiteral("#23272e"));
        QCOMPARE(look.colors["sideBar.background"].toString(), QStringLiteral("#111111"));
        QCOMPARE(look.tokenColors.size(), 1);
        QVERIFY(iconUrl(look, "a.md", false, false, false).endsWith("/icons/md.svg"));
        QVERIFY(iconUrl(look, "a.png", false, false, false).endsWith("/icons/file.svg"));
        QVERIFY(iconUrl(look, "Docs", true, false, false).endsWith("/icons/docs.svg"));
        QVERIFY(iconUrl(look, "blog", true, true, false).endsWith("/icons/folder.svg"));
    }

    void missingThemeIsReported() {
        QTemporaryDir tmp;
        put(tmp.filePath("settings.json"), "{'workbench.colorTheme': 'Nope'}");
        const VscodeLook look = readVscodeLook(tmp.filePath("settings.json"), {tmp.filePath("ext")});
        QVERIFY(!look.error.isEmpty());
        QVERIFY(look.colors.isEmpty());
        QVERIFY(iconUrl(look, "a.md", false, false, false).isEmpty());
    }

    void createRenameRemove() {
        QTemporaryDir tmp;
        Profile p;
        p.repo = QDir(tmp.path()).canonicalPath();
        QDir(p.repo).mkpath("blog/2026");

        EntryResult r = createEntry(p, "blog/2026", "hello", false);
        QVERIFY2(r.error.isEmpty(), qPrintable(r.error));
        QCOMPARE(r.rel, QStringLiteral("blog/2026/hello.md"));
        QVERIFY(QFile::exists(p.repo + "/blog/2026/hello.md"));
        QVERIFY(!createEntry(p, "blog/2026", "hello.md", false).error.isEmpty());
        QVERIFY(!createEntry(p, "blog/2026", "../x", false).error.isEmpty());

        r = createEntry(p, "blog/2026", "drafts", true);
        QCOMPARE(r.rel, QStringLiteral("blog/2026/drafts"));
        QVERIFY(QFileInfo(p.repo + "/blog/2026/drafts").isDir());

        r = renameEntry(p, "blog/2026/hello.md", "world.md");
        QCOMPARE(r.rel, QStringLiteral("blog/2026/world.md"));
        QVERIFY(QFile::exists(p.repo + "/blog/2026/world.md"));
        QVERIFY(!QFile::exists(p.repo + "/blog/2026/hello.md"));
        QVERIFY(!renameEntry(p, "blog/2026/world.md", "drafts").error.isEmpty());
        QVERIFY(!renameEntry(p, "blog", "x").error.isEmpty());
        QVERIFY(!removeEntry(p, "blog").error.isEmpty());
        QVERIFY(!removeEntry(p, "blog/2026/none.md").error.isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestWriteTree)
#include "test_write_tree.moc"
