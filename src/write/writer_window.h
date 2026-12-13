// 写作窗口: 一个 QWebEngineView 装着 web/index.html, 桥经 QWebChannel 注册为 hx
#pragma once

#include <QWebEngineView>

namespace hxdl::write {

class Bridge;

class WriterWindow : public QWebEngineView {
    Q_OBJECT
public:
    explicit WriterWindow(const QString &webDir);
    ~WriterWindow() override;
    Bridge *bridge() const { return bridge_; }
    void raiseWindow();

protected:
    void closeEvent(QCloseEvent *e) override;

private:
    Bridge *bridge_;
};

// 网页资源目录: $HXDL_WRITE_WEB, 构建目录的 share/, 安装后的 ../share/
QString findWebDir();

} // namespace hxdl::write
