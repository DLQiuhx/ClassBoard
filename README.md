# ClassBoard 课堂白板

> 打开就能写的单文件课堂白板 · 面向 Windows 10 / 11 教室触控一体机、触摸笔记本与手写笔 · 离线、免安装、不需要管理员权限

![主界面](docs/screenshots/main.png)
![无限画布](docs/screenshots/infinite-canvas-v2.0.png)
![圈选与右下翻页](docs/screenshots/selection-v2.1.png)

## 这是什么

ClassBoard 是一个「双击就能用」的课堂白板。整个程序只有一个 HTML 文件（约 2 MB，PDF 引擎已内嵌），不联网、不上传、不写注册表、不需要安装。放在 U 盘里拷到任意一台 Windows 电脑，双击就能上课。

另外提供一个 Windows 10 x64 的 `ClassBoard.exe` 启动器（约 2 MB）：运行后会把内置白板释放到 `%LOCALAPPDATA%\ClassBoard\`，再以 Edge / Chrome 的应用窗口全屏打开，不安装、不占系统。

## 功能

- **圈选**（v2.1 新增）：底部套索按钮或按 `6`，绕一圈选中当前页的笔迹与图形；选中后可整体移动、拖角缩放、顶部圆点自由旋转或按 15° 档旋转，并可一键换色；背景底图、函数图像和橡皮笔迹不会被圈选
- **无限画布**（v2.0 新增）：每一页都可以向四周无限延伸，双指拖动平移、双指捏合缩放（20%–400%），单指仍然书写；鼠标可用滚轮平移、Ctrl+滚轮缩放，键盘 `+` / `-` / `0` 控制比例。翻页、页面总览与新建页固定在右下角，缩放条留在左下角，适合触控一体机站姿操作；每页独立保存画布位置和比例，旧板书仍按原坐标打开
- **函数图像**（v1.6 新增）：输入 `y=f(x)` 表达式（最多三条）自动生成坐标网格、刻度与曲线，支持拖动、缩放、自动/手动范围与等比坐标；随页面保存、导出和复制
- **STP 笔感书写**（v1.5 新增）：硬笔吃压感并带「时间笔锋」，起收笔与快甩末端自然收细；荧光笔等宽半透明；橡皮五档 + 圆形/黑板擦，擦得快时自动放大
- **屏幕批注**（v1.9 新增）：完整版 `ClassBoard.exe` 启动后在托盘常驻，按 `Ctrl+Alt+A` 可在 PPT、网页、视频与桌面之上直接圈画；批注条含 5 色、3 档粗细、橡皮、撤销、清空与保存 PNG，关掉白板后仍可用
- **工具栏精简**（v1.8 新增）：移除软笔入口，硬笔 / 荧光笔 / 橡皮为一组，图形 / 函数图像 / 圈选 / 计时器为一组，中间加分隔线；快捷键顺延为 1–6。旧版软笔笔迹在旧板书里仍按原样显示
- **压感笔开关**（v1.7 新增）：粗细面板可关闭压感，硬笔按所选笔宽等宽书写，适合低价触控笔或投影讲解；「时间笔锋」仍可单独开关
- **粉笔质感书写**：支持压感与笔锋，Windows Ink / Wacom 手写笔的压感粗细可用
- **笔色深浅可调**：调色板下方滑杆由深到浅，另有五档快捷按钮（深墨 / 稍深 / 标准 / 稍浅 / 淡）
- **三种黑板底色**：墨黑 / 墨绿 / 深灰，带粉笔颗粒
- **图形工具**：矩形、椭圆、直线、箭头、文本
- **多页板书**：翻页、页面总览缩略图，一节课一页不挤在一起
- **更多文件导入**（v1.7 新增）：图片（JPG / PNG / WebP / BMP / GIF / SVG / AVIF）可一次多选，PDF 先出第 1 页再后台续排；Word `.docx` 按文字重排，保留标题、加粗、居中、列表、表格文字与内嵌图片；`.txt` / `.md` 自动分页排版；文件可直接拖进白板
- **PDF 导入批注**：直接打开 PDF 讲义，在页面上圈画讲解
- **截屏批注 / 粘贴截图**：把屏幕或剪贴板里的图贴到板书上继续写
- **板中板**：可拖动、可缩放的临时演算板；打开时自动带入当前页的函数图像，可以一边看曲线一边圈画，标题栏「图像」按钮可随时隐藏
- **专注模式**：隐藏多余控件，只留板书
- **课堂计时器**：倒计时 / 秒表，到点响铃，顶部浮标常驻
- **工程文件**：整份板书保存为 `.board`，换电脑继续讲

![函数图像](docs/screenshots/function.png)
![函数图像（墨黑纸）](docs/screenshots/function-dark.png)
![板中板中的函数图像](docs/screenshots/function-mini.png)
![Word 文档导入](docs/screenshots/doc-import.png)
![压感笔开关](docs/screenshots/pressure.png)
![精简后的工具栏](docs/screenshots/toolbar-v1.8.png)
![屏幕批注入口](docs/screenshots/screenpen-entry.png)
![笔色深浅](docs/screenshots/color-level.png)
![页面总览](docs/screenshots/pages.png)

## 下载与使用

到本仓库的 **Releases** 页下载最新版本：

| 包 | 适合 |
| --- | --- |
| `ClassBoard-课堂白板-v2.1-Win10x64.zip` | Windows 10 x64，含 exe 启动器 + 网页版 + 使用说明 |
| `ClassBoard-课堂白板-v2.1-绿色版.zip` | 只要网页版（HTML + bat），不含 exe |

两种打开方式：

1. **双击 `ClassBoard.exe`**（推荐）：首次运行释放网页到 `%LOCALAPPDATA%\ClassBoard\`，之后固定从该路径打开，升级不丢板书和设置
2. **双击 `ClassBoard.html`**：用 Edge / Chrome 打开；Windows 上也可以双击 `启动白板.bat`，以应用窗口全屏启动并关闭双指缩放与边缘返回

详细用法见 [docs/USAGE-zh.txt](docs/USAGE-zh.txt)（完整版）和 [docs/USAGE-portable-zh.txt](docs/USAGE-portable-zh.txt)（绿色版）。

## 兼容性

- Windows 10 19041+ / Windows 11，Microsoft Edge 或 Chrome
- 触控一体机、触摸屏笔记本、手写笔（Windows Ink）
- 手机 / 平板浏览器能打开，但界面是按大屏与手写优化的，不是主要目标

## 隐私

- 完全离线：代码里没有任何网络请求，PDF 渲染引擎（PDF.js）已内嵌进 HTML
- 板书、设置、.board 工程都存在本机浏览器本地，不上传任何内容
- exe 不含 WININET / WINHTTP / Winsock，不联网

## 已知限制

- exe 没有代码签名，Windows Defender / 360 可能提示「未知发布者」，点「更多信息 → 仍要运行」即可
- 板书存在浏览器 localStorage 里，按「浏览器 + 文件路径」隔离；换电脑、换浏览器或清理缓存前，先用「保存工程」导出 `.board`
- 屏幕批注只覆盖主屏幕，暂不支持压感；绿色版（纯 HTML）没有这个功能
- 没有账号、云同步、多人协作

## 从源码构建

```bash
# 1. 单文件 HTML
#    先把 PDF.js 3.11.174 的 pdf.min.js 与 pdf.worker.min.js 放进 pdfjs/（见 pdfjs/README.md）
python3 tools/build_classboard.py     # 输出 dist/ClassBoard.html

# 2. Windows exe（在 Linux 上交叉编译，需要 mingw-w64）
bash launcher/build_exe.sh            # 输出 dist/ClassBoard.exe
```

目录结构：

```
src/ClassBoard.src.html   白板源码（单个 HTML，含全部 CSS / JS）
tools/build_classboard.py 把 PDF.js 内联进单文件
launcher/                 Win32 启动器（C + .rc + 图标 + 打包脚本）
docs/                     使用说明与截图
pdfjs/                    PDF.js 放置目录（二进制不入库）
dist/                     构建产物
```

## 版本历史

| 版本 | 内容 |
| --- | --- |
| v2.1 | 新增圈选：套索选中笔迹与图形后可改色、整体移动、拖角缩放、自由旋转 / 15° 档旋转，选中操作支持撤销重做；翻页、页面总览、新建页移到右下角，缩放条留在左下角；移除课堂骰子并优化底部与右侧浮层布局 |
| v2.0 | 新增无限画布：双指拖动平移、捏合缩放（20%–400%），单指书写；每页独立保存视图，鼠标滚轮 / Ctrl+滚轮与键盘快捷键辅助；翻页、页面总览、新建页和缩放控件移到左下角底部控制条，适配触控一体机站姿操作；旧板书按原坐标兼容 |
| v1.9 | 新增屏幕批注：ClassBoard.exe 常驻托盘，Ctrl+Alt+A 在 PPT / 网页 / 桌面之上透明批注；支持 5 色、3 档粗细、橡皮、撤销、清空、保存 PNG，退出白板后仍可用 |
| v1.8 | 工具栏精简：移除软笔入口，书写工具与图形 / 教具分组，快捷键顺延为 1–5；旧软笔笔迹继续兼容显示 |
| v1.7 | 文件导入扩展：图片多选与自动压缩、PDF 首屏立即显示并后台续排、Word `.docx` / 文本 `.txt` `.md` 重排分页、拖拽导入；粗细面板新增「压感笔」开关，可关闭压感等宽书写 |
| v1.6 | 新增函数图像：y=f(x) 表达式、三条曲线、坐标网格/刻度、自动范围、等比坐标、拖动缩放，随页面保存与导出；板中板可带入当前页函数图像并直接圈画 |
| v1.5 | 按 STP 笔感重做笔引擎：硬笔压感 + 时间笔锋、等宽软笔、荧光笔等宽半透明、橡皮五档 / 黑板擦 / 笔速放大；笔宽 0.5–20 px；图形快捷键改为 5 |
| v1.4 | 移除激光笔；新增课堂骰子；笔色深浅滑杆与五档快捷；Win10 x64 exe 启动器 |
| v1.3 | 激光笔重做；三种黑板底色；笔色深浅滑杆；课堂计时器；窄屏修复 |
| v1.2 | 图形工具、页面总览、专注模式、截屏批注、粘贴截图、.board 工程、板中板 |
| v1.1 | 交互与手写笔适配打磨 |
| v1.0 | 首个可用版本：书写、橡皮、颜色、清屏 |

## 致谢与参考

- 笔感参数（笔宽、时间笔锋、荧光笔与橡皮档位等）参考了 [SCHOOL_TOOLS_PDF（STP）](https://github.com/me13354091017/SCHOOL_TOOLS_PDF) 的公开行为，ClassBoard 用 JavaScript 独立实现，未复制其 C# 源码。
- 交互方式参考了 [SCHOOL_TOOLS_BOARD（STB）](https://github.com/me13354091017/SCHOOL_TOOLS_BOARD)（作者：周之尧）。本项目是**独立实现**，未使用其源码，也不是它的官方续作或分支。
- PDF 渲染使用 [Mozilla PDF.js](https://github.com/mozilla/pdf.js) 3.11.174（Apache-2.0）。

## License

[MIT](LICENSE)
