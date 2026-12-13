#include "write/writer_window.h"

#include "app/app_names.h"

#include "write/bridge.h"

#include <QCloseEvent>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QIcon>
#include <QMessageBox>
#include <QWebChannel>
#include <QWebEnginePage>
#include <QWebEngineProfile>
#include <QWebEngineSettings>

namespace hxdl::write {

QString findWebDir() {
    const QString env = qEnvironmentVariable("HXDL_WRITE_WEB");
    const QString app = QCoreApplication::applicationDirPath();
    for (const QString &d : {env, app + QStringLiteral("/share/") + kAppId + QStringLiteral("/write"),
                             app + QStringLiteral("/../share/") + kAppId + QStringLiteral("/write")})
        if (!d.isEmpty() && QFileInfo::exists(d + QStringLiteral("/index.html")))
            return QDir::cleanPath(d);
    return {};
}

WriterWindow::WriterWindow(const QString &webDir) : bridge_(new Bridge(this, this)) {
    setWindowTitle(QStringLiteral("写作 · ") + QGuiApplication::applicationDisplayName());
    setWindowIcon(QIcon(kAppIcon));
    resize(1320, 840);
    // 持久的 profile: 页面用 localStorage 记住打开的标签与布局
    auto *profile = new QWebEngineProfile(kAppId + QStringLiteral("-write"), this);
    auto *page = new QWebEnginePage(profile, this);
    page->setBackgroundColor(QColor(0x12, 0x12, 0x12));
    QWebEngineSettings *s = page->settings();
    s->setAttribute(QWebEngineSettings::LocalContentCanAccessFileUrls, true);
    s->setAttribute(QWebEngineSettings::LocalContentCanAccessRemoteUrls, true);
    s->setAttribute(QWebEngineSettings::JavascriptCanAccessClipboard, true);
    s->setAttribute(QWebEngineSettings::JavascriptCanPaste, true);
    s->setAttribute(QWebEngineSettings::FullScreenSupportEnabled, true);
    auto *channel = new QWebChannel(page);
    channel->registerObject(QStringLiteral("hx"), bridge_);
    page->setWebChannel(channel);
    setPage(page);
    setUrl(QUrl::fromLocalFile(webDir + QStringLiteral("/index.html")));
}

// 页面要先于 profile 删掉, 否则 profile 析构时页面还在
WriterWindow::~WriterWindow() {
    delete page();
}

void WriterWindow::raiseWindow() {
    show();
    raise();
    activateWindow();
}

void WriterWindow::closeEvent(QCloseEvent *e) {
    if (bridge_->publishing() &&
        QMessageBox::question(this, windowTitle(),
                              QStringLiteral("正在发布, 关闭会中止并删除临时 worktree, 确定关闭?")) !=
            QMessageBox::Yes) {
        e->ignore();
        return;
    }
    bridge_->stopPreview();
    e->accept();
}

} // namespace hxdl::write
