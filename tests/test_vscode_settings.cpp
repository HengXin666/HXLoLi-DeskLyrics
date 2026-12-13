// 写作编辑器沿用 VSCode 设置: JSONC 解析与转成 Monaco 选项
#include "write/vscode_settings.h"

#include <QJsonArray>
#include <QTemporaryDir>
#include <QTest>

using namespace hxdl::write;

class TestVscodeSettings : public QObject {
    Q_OBJECT
private slots:
    void jsoncCommentsAndTrailingCommas() {
        QString err;
        const QByteArray text = "{\n"
                                "  // 行注释\n"
                                "  \"editor.fontFamily\": \"'JetBrainsMono Nerd Font'\", /* 块注释 */\n"
                                "  \"url\": \"https://x.y//z\", // 字符串里的 // 不是注释\n"
                                "  \"esc\": \"a\\\"// b\",\n"
                                "  \"list\": [1, 2,],\n"
                                "}";
        const QJsonObject o = parseJsonc(text, &err);
        QVERIFY2(err.isEmpty(), qPrintable(err));
        QCOMPARE(o["editor.fontFamily"].toString(), QStringLiteral("'JetBrainsMono Nerd Font'"));
        QCOMPARE(o["url"].toString(), QStringLiteral("https://x.y//z"));
        QCOMPARE(o["esc"].toString(), QStringLiteral("a\"// b"));
        QCOMPARE(o["list"].toArray().size(), 2);
    }

    void jsoncError() {
        QString err;
        QVERIFY(parseJsonc("{ \"a\": }", &err).isEmpty());
        QVERIFY(!err.isEmpty());
    }

    void editorKeysBecomeMonacoOptions() {
        const QJsonObject s{
            {"editor.fontSize", 18},
            {"editor.cursorBlinking", "smooth"},
            {"editor.guides.bracketPairs", true},
            {"editor.minimap.enabled", true},     // 写作编辑器自己定, 不沿用
            {"editor.defaultFormatter", "x.y"},   // 不认识
            {"terminal.integrated.fontSize", 12}, // 不是编辑器
            {"[markdown]", QJsonObject{{"editor.wordWrap", "on"}, {"editor.fontSize", 16}}},
            {"[cpp]", QJsonObject{{"editor.tabSize", 2}}},
        };
        const QJsonObject o = monacoOptions(s, QStringLiteral("markdown"));
        QCOMPARE(o["fontSize"].toInt(), 16); // [markdown] 覆盖
        QCOMPARE(o["wordWrap"].toString(), QStringLiteral("on"));
        QCOMPARE(o["cursorBlinking"].toString(), QStringLiteral("smooth"));
        QCOMPARE(o["guides"].toObject()["bracketPairs"].toBool(), true);
        QVERIFY(!o.contains("minimap"));
        QVERIFY(!o.contains("defaultFormatter"));
        QVERIFY(!o.contains("tabSize"));
        QCOMPARE(o.size(), 4);
    }

    void mdxAlsoTakesMarkdownOverrides() {
        const QJsonObject s{
            {"[markdown]", QJsonObject{{"editor.wordWrap", "on"}}},
            {"[mdx]", QJsonObject{{"editor.tabSize", 2}}},
        };
        const QJsonObject o = monacoOptions(s, QStringLiteral("mdx"));
        QCOMPARE(o["wordWrap"].toString(), QStringLiteral("on"));
        QCOMPARE(o["tabSize"].toInt(), 2);
    }

    void readsFileAndReportsMissing() {
        QTemporaryDir dir;
        const QString path = dir.filePath("settings.json");
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("{ // c\n \"editor.lineHeight\": 1.6,\n}");
        f.close();
        const VscodeEditor v = readVscodeEditor(path);
        QVERIFY(v.error.isEmpty());
        QCOMPARE(v.options["lineHeight"].toDouble(), 1.6);
        QVERIFY(!readVscodeEditor(dir.filePath("none.json")).error.isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestVscodeSettings)
#include "test_vscode_settings.moc"
