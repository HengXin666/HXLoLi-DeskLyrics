// 写作编辑器的 snippet 来源: profile 自己的文件, 可选的 VSCode 用户目录, HXLoLi 内置; 这里只读原文, 解析在网页里
#pragma once

#include "write/write_config.h"

#include <QJsonObject>

namespace hxdl::write {

// 每个 profile 一个文件, 未配置时为 ~/.config/hxloli-studio/snippets/<id>.code-snippets
QString profileSnippetPath(const Profile &p);
// {files: [{source, path, scope, text}], errors: [..]}; 按优先级排列, 同一前缀以靠前的为准
QJsonObject snippetSources(const Profile &p);

} // namespace hxdl::write
