# macOS 右键菜单验证（2026-11-11）

## 行为

- 窗口模式和终端模式共用编辑器菜单、字面量选区动作和文件弹窗。
- 选区项顺序：复制、grep、set-hl；固定末两项：切换文件、打开所在目录。未保存文件的目录项不能执行。
- 目录列表包含隐藏文件、二进制和特殊文件名，支持鼠标、滚轮、滚动条、分页及键盘选择。
- 修改未保存时提示保存、保留修改后切换、取消；取消或保存失败不切换。旧修改保留在缓冲区，不隐式丢弃。
- 保留既有二进制识别、大文件阈值和 lazy/normal/cancel 选择流程。
- macOS 终端在 xterm/screen/tmux 类型默认开启鼠标；`--mouse` 可关闭。

## 自动验证

- `python3 tests/context_menu_test.py build/macos/MiJoe-macOS-arm64/bin/joe`：13/13 通过；覆盖窗口鼠标协议、真实无 GUI 管道终端剪贴板、传统 JOE、字面 grep、全文高亮、特殊文件名、二进制、滚动、脏缓冲保护及原只读提示。
- `python3 tools/test_macos_native_view.py`：164 项通过；包括实际 `rightMouseDown:`、系统剪贴板、grep 和 grep 后黄色临时高亮。
- `python3 tests/vim_pty_test.py build/macos/MiJoe-macOS-arm64/bin/joe`：61/61 通过。
- `python3 tests/large_file_test.py build/macos/MiJoe-macOS-arm64/bin/joe`：15/15 通过。
- `tests/recent_test.py`：19/20。旧测试 `test_personal_local_defaults_and_state_use_new_root` 仍期待 `wrapWidth=12`，实际为实时窗口宽度 140；在此次修改前的已安装后端也独立复现同一失败，非本次右键菜单引入，未修改这一无关断言。
- 核心构建、AppKit 构建及 codesign 验证成功；`git diff --check` 通过。

## 可见窗口与安装

- 合成日志选中整句 `a "b" \\ [x].* | 中文` 后右键，五项顺序正确，Visual 选区保留；第二项找到两处字面匹配。
- 文件弹窗显示 47 个文件和滚动条；PageDown 能翻页，选中 `binary.bin` 后切换为 HEX 视图。
- 无选区的新窗口显示最后两项，未命名文件目录项标注“未保存”。
- 已触发打开测试文件目录，但 CUA 自动审批拒绝读取 Finder（`Computer Use was not approved to use Finder`），未声称核验 Finder 窗口内容。
- 最终安装到 `~/Applications/MiJoe.app`，前端 SHA-256 `8b1d59e029c127a1c63ded08d8b0443bd0dce2d0749162d092a9a8cdf9a58e27`；核心 SHA-256 `d86c70c13edf703786bae5ea5256213b10c72eba82f134b12f470ca56268ba40`，均与构建产物一致。
- 最终前端 PID 75285、后端 PID 75287 从已安装路径启动；`/usr/local/bin/mj` 指向已更新的便携包核心。已保留干净空白窗口。

使用和既有长度限制见 [context-menu.md](../../../docs/context-menu.md)。
