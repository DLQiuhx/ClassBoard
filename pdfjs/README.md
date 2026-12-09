# PDF.js 放置目录

`tools/build_classboard.py` 会把这里的两个文件内联进 `dist/ClassBoard.html`，让成品保持单文件、离线可用。

本仓库不提交这两个二进制文件（体积大，且遵循其自身许可证）。请自行放置：

- `pdf.min.js`
- `pdf.worker.min.js`

来源：Mozilla PDF.js **3.11.174**（Apache-2.0）

```bash
# 任选一种方式获取，放到本目录即可
npm pack pdfjs-dist@3.11.174
# 解包后取 build/pdf.min.js 与 build/pdf.worker.min.js
```

或从 <https://github.com/mozilla/pdf.js/releases/tag/v3.11.174> 下载对应构建。

> 换用其它大版本前请先测一遍 PDF 导入：本项目按 3.x 的 API 接入（`pdfjsLib.getDocument`、`GlobalWorkerOptions.workerSrc`）。
