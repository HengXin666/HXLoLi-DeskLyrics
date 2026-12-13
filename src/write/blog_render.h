// 快速预览的渲染进程: node 跑 web/node/render.mjs, 用博客仓库自己的 Docusaurus 配置与 mdx-loader
// 把当前文章编成博客页面的 HTML; 写作页第一次要预览时才起, 仓库或线上地址变了就换一个
#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QObject>
#include <QString>

class QProcess;

namespace hxdl::write {

class BlogRender : public QObject {
    Q_OBJECT
public:
    explicit BlogRender(QObject *parent = nullptr);
    ~BlogRender() override;

    // script: render.mjs; liveBase: 博客线上首页, 取样式表用
    void render(const QString &script, const QString &repo, const QString &liveBase, const QString &rel,
                const QString &text);
    void stop();

signals:
    // 渲染进程的每一行 ({type: css|ready|html|error|cssError|fatal, ...}); 起不来或退出时是 fatal
    void event(const QJsonObject &m);

private:
    bool ensure(const QString &script, const QString &repo, const QString &liveBase);
    void fatal(const QString &text);

    QProcess *proc_ = nullptr;
    QString key_;
    QByteArray out_;
    QString err_;
    int seq_ = 0;
};

} // namespace hxdl::write
