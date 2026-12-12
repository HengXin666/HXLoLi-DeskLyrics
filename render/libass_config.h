/* fork libass 的 config.h, 手写以固定与 wasm 构建相同的开关:
 * Makefile: --disable-asm --enable-fontconfig; 依赖 freetype/fribidi/harfbuzz/fontconfig; 无 libunibreak;
 * 版本串与 wasm 里的 "tarball: 0.17.0" 相同. */
#ifndef CONFIG_H
#define CONFIG_H

#define CONFIG_FREETYPE 1
#define CONFIG_FRIBIDI 1
#define CONFIG_HARFBUZZ 1
#define CONFIG_FONTCONFIG 1
#define CONFIG_ICONV 1
/* CONFIG_UNIBREAK 不定义: wasm 构建没有 libunibreak */
/* CONFIG_CORETEXT / CONFIG_DIRECTWRITE 不定义 */
#define CONFIG_ASM 0
#define CONFIG_LARGE_TILES 0
#define CONFIG_SOURCEVERSION "tarball: 0.17.0"
#define HAVE_STRDUP 1
#define HAVE_STRNDUP 1

#endif
