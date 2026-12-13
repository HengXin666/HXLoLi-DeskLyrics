// 网页 (web/) 与本机之间的桥: 经 QWebChannel 暴露为 hx; 文件, 配置, 新建, 图片, 外部编辑器, 精确预览, 发布, snippets
#pragma once

#include "write/write_config.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QObject>

class QWidget;

namespace hxdl::write {

class ExactPreview;
class Publisher;

class Bridge : public QObject {
    Q_OBJECT
public:
    explicit Bridge(QWidget *window, QObject *parent = nullptr);

    // 命令行 --new <类型> [--title] 交来的请求; 页面没就绪时先存着
    void requestNew(const QString &kind, const QString &title);
    void requestOpen(const QString &rel);
    bool publishing() const;
    void stopPreview();

    Q_INVOKABLE QJsonObject config() const { return cfg_; }
    Q_INVOKABLE QString saveConfig(const QJsonObject &cfg);
    Q_INVOKABLE QJsonObject defaults() const;
    Q_INVOKABLE QJsonObject info() const;
    Q_INVOKABLE QString pickRepo();
    Q_INVOKABLE QJsonArray list(const QString &rel) const;
    Q_INVOKABLE QJsonObject read(const QString &rel) const;
    Q_INVOKABLE QJsonObject write(const QString &rel, const QString &text, double mtime);
    Q_INVOKABLE QJsonObject stat(const QString &rel) const;
    Q_INVOKABLE QJsonObject newPost(const QString &kind, const QString &title);
    Q_INVOKABLE QJsonObject saveAsset(const QString &docRel, const QString &base64, const QString &ext,
                                      const QString &name);
    Q_INVOKABLE QString openInEditor(const QString &rel, int line, int column);
    Q_INVOKABLE void openUrl(const QString &url);
    Q_INVOKABLE QString route(const QString &rel, const QString &text) const;
    Q_INVOKABLE void exactStart(const QString &rel, const QString &text);
    Q_INVOKABLE void exactStop();
    Q_INVOKABLE QString exactUrl(const QString &rel, const QString &text) const;
    Q_INVOKABLE void publish(const QString &rel, bool dryRun);
    Q_INVOKABLE void cancelPublish();
    Q_INVOKABLE QJsonObject publishState() const;
    Q_INVOKABLE void setFullScreen(bool on);
    // 当前 profile 的 snippet 来源原文, 见 write/snippets.h
    Q_INVOKABLE QJsonObject snippets() const;
    Q_INVOKABLE QString clipboardText() const;
    // 页面就绪后取走排队的请求
    Q_INVOKABLE QJsonArray takePending();

signals:
    void request(const QJsonObject &req); // {type: open, rel, line, column, created}
    void exactChanged(const QJsonObject &state);
    void publishChanged(const QJsonObject &state);
    void configChanged();

private:
    void post(const QJsonObject &req);

    QWidget *window_;
    QJsonObject cfg_;
    Profile p_;
    ExactPreview *exact_;
    Publisher *pub_;
    QJsonArray pending_;
    bool pageReady_ = false;
};

} // namespace hxdl::write
