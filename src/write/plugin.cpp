// 写作插件的入口: 主程序在 --write 进程里用 QLibrary 加载本库, 播放器进程从不加载 QtWebEngine
#include "write/bridge.h"

#include "app/app_names.h"
#include "write/writer_window.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QPointer>
#include <QTimer>
#include <cstdio>
#include <memory>

namespace {

QPointer<hxdl::write::WriterWindow> window;

void apply(const QStringList &args) {
    QCommandLineParser p;
    const QCommandLineOption write(QStringLiteral("write"));
    const QCommandLineOption fresh(QStringLiteral("new"), QString(), QStringLiteral("kind"));
    const QCommandLineOption title(QStringLiteral("title"), QString(), QStringLiteral("title"));
    const QCommandLineOption open(QStringLiteral("open"), QString(), QStringLiteral("rel"));
    p.addOptions({write, fresh, title, open});
    p.parse(args);
    if (p.isSet(fresh))
        window->bridge()->requestNew(p.value(fresh), p.value(title));
    else if (p.isSet(open))
        window->bridge()->requestOpen(p.value(open));
    window->raiseWindow();
}

// HXDL_WRITE_SMOKE=<png>: 等页面就绪, 可选跑 $HXDL_WRITE_SMOKE_JS (它把 window.__hxSmokeDone 置 false, 做完置 true),
// 截图后退出; CI 与无界面验证用
void smoke(const QString &png) {
    auto *t = new QTimer(window);
    auto tries = std::make_shared<int>(0);
    auto ran = std::make_shared<bool>(false);
    QObject::connect(t, &QTimer::timeout, window, [t, tries, ran, png] {
        const QString probe =
            *ran ? QStringLiteral("window.__hxSmokeDone !== false") : QStringLiteral("!!window.__hxReady");
        const bool asked = *ran;
        window->page()->runJavaScript(probe, [t, tries, ran, png, asked](const QVariant &ok) {
            if (asked != *ran || !t->isActive())
                return; // 跑脚本之前发出的探测
            if (!ok.toBool() && ++*tries < 1200)
                return;
            if (ok.toBool() && !*ran && qEnvironmentVariableIsSet("HXDL_WRITE_SMOKE_JS")) {
                *ran = true;
                *tries = 0;
                window->page()->runJavaScript(qEnvironmentVariable("HXDL_WRITE_SMOKE_JS"));
                return;
            }
            t->stop();
            // 给预览一帧时间
            QTimer::singleShot(1500, window, [ok, png] {
                const bool saved = window->grab().save(png);
                std::printf("writer smoke: ok=%d screenshot=%d\n", ok.toBool(), saved);
                std::fflush(stdout);
                QApplication::exit(ok.toBool() ? 0 : 1);
            });
        });
    });
    t->start(500);
}

} // namespace

// 打开窗口并处理参数; 找不到网页资源返回 false
extern "C" Q_DECL_EXPORT bool hxdlWriteStart(const QStringList &args) {
    const QString web = hxdl::write::findWebDir();
    if (web.isEmpty()) {
        std::fprintf(stderr, "%s: writer web assets not found (set HXDL_WRITE_WEB)\n", qPrintable(hxdl::kAppId));
        return false;
    }
    window = new hxdl::write::WriterWindow(web);
    window->setAttribute(Qt::WA_DeleteOnClose);
    apply(args);
    if (const QString png = qEnvironmentVariable("HXDL_WRITE_SMOKE"); !png.isEmpty())
        smoke(png);
    return true;
}

// 事件循环结束后删窗口, 让 QtWebEngine 在 QApplication 之前收尾
extern "C" Q_DECL_EXPORT void hxdlWriteStop() {
    delete window.data();
}

// 已在运行的写作进程收到另一次 --write/--new
extern "C" Q_DECL_EXPORT void hxdlWriteCommand(const QStringList &args) {
    if (window)
        apply(args);
}
