# Joe's Own Editor

本仓库默认启用跨平台 Vim 基础操作：Normal、Insert、Visual，移动与组合编辑、
多缓冲区、保存/另存为、撤销/重做及 `.` 重复修改。操作及 UNIX 构建方法见
[`docs/vim.md`](docs/vim.md)。使用 `joe -novim` 可恢复传统 JOE 键位。

超过 512 MiB 的文件先选择只读懒加载、正常打开或取消；二进制文件自动使用 HEX 视图。
只读懒加载使用约 1 MiB 原文件窗口及 64 位偏移，详见 [大文件说明](docs/large-files.md)。

默认主题为 `teasp`，使用 teaspoon.vim 的原始配色；文本和日志识别 `WARN`、`ERROR`。
用 `:colors teasp` 切换，或用 `:colors` 打开主题列表；显式配置及已保存的主题选择优先。

## 从源码编译 MiJoe

以下命令均从仓库根目录开始执行。

### Linux 终端版

需要 C 编译器、Make、Autoconf 和 Automake。以 Debian / Ubuntu 为例，先安装工具及终端开发库：

```sh
sudo apt-get update
sudo apt-get install build-essential autoconf automake libncurses-dev
```

生成构建脚本，在独立目录编译并安装，再启动编辑器。安装位置在仓库内，无需管理员权限。

```sh
sh autojoe
mkdir -p build/unix
cd build/unix
../../configure --prefix="$PWD/install"
make -j4
make install
./install/bin/joe
```

### macOS 原生窗口和终端版

需要 Xcode Command Line Tools、Python 3、Autoconf 和 Automake。首次配置可运行 `xcode-select --install`，安装完成后可用 Homebrew 运行 `brew install python autoconf automake`。

**原生窗口版**会一并构建终端内核。先正常退出已安装的 MiJoe，再编译、安装并打开：

```sh
python3 tools/build_macos_app.py --install --no-command-link
open ~/Applications/MiJoe.app
```

**仅构建终端版**可直接运行：

```sh
python3 tools/build_macos.py --no-command-link
"./build/macos/MiJoe-macOS-$(uname -m)/bin/mijoe" README.md
```

要从任意目录用 `mj` 启动，省略构建命令中的 `--no-command-link`，首次按脚本提示创建 `/usr/local/bin/mj`。详见 [macOS 说明](macos/README.md)。

### Windows 32 位版（Visual C++ 6.0）

安装 Visual C++ 6.0，在已运行其 `VCVARS32.BAT` 的命令提示符中执行以下命令。Release 包含独立程序、主题和离线帮助。

```bat
cd windows\vc6
build.bat Release package
..\bin\vc6\Release\joe.exe
```

使用 VC6 图形界面时，打开 [joewin.dsw](windows/vc6/joewin.dsw)，选择 `joewin - Win32 Release`，按 F7 编译。Debug 和 DLL 的构建方法见 [VC6 说明](windows/vc6/README.md)。

[User manual](https://sourceforge.net/p/joe-editor/mercurial/ci/default/tree/docs/man.md) 

[Release Notes](https://sourceforge.net/p/joe-editor/mercurial/ci/default/tree/NEWS.md)

[List of Commands](https://sourceforge.net/p/joe-editor/mercurial/ci/default/tree/docs/man.md#list)

[List of Options](https://sourceforge.net/p/joe-editor/mercurial/ci/default/tree/docs/man.md#options)

[JOE for Windows tips](https://sourceforge.net/p/joe-editor/mercurial/ci/windows/tree/docs/windows.md)

[Hacking](https://sourceforge.net/p/joe-editor/mercurial/ci/default/tree/docs/hacking.md)

[Project page](http://www.sourceforge.net/projects/joe-editor)

[Download source](https://sourceforge.net/projects/joe-editor/files/)

[Build instructions](https://sourceforge.net/p/joe-editor/mercurial/ci/default/tree/INSTALL.md)

[History](https://sourceforge.net/p/joe-editor/mercurial/ci/default/tree/docs/history.md)

<p></p>

<p>JOE is a full featured terminal-based screen editor which is distributed
under the GNU General Public License (GPL).  JOE has been around since 1988
and comes standard with many Linux distributions.</p>

<p>JOE is being maintained by its original author Joseph Allen, plus all of
the people who send bug reports, feature suggestions and patches to the
project web site.  JOE is hosted by SourceForge.net and its source code is
controlled under Mercurial.</p>

<p>JOE is a blending of MicroPro's venerable microcomputer word processor
WordStar and Richard Stallman's famous LISP based text editor GNU-EMACS (but
it does not use code from either program): most of the basic editing keys
are the same as in WordStar as is the overall feel of the editor.  JOE also
has some of the key bindings and many of the powerful features of EMACS.</p>

<p>JOE is written in C and its only dependency is libc.  This makes JOE very
easy to build (just "configure" and "make install"), making it feasible to
include on small systems and recovery disks.  The compiled binary is about
300K in x86.  Note that JOE can use either the termcap or terminfo terminal
capabilities databases (or a built-in termcap entry for ANSI terminals).  The
choice is controlled by a "configure" option.  If terminfo is used, a
library is required to access the database (on some systems this library is
ncurses, but JOE does not use curses to control the terminal- it has its own
code for this).</p>

<p>Much of the look and feel of JOE is determined by its configuration
file "joerc". This source tree keeps the default JOE key layout as its
non-modal fallback, adds shared Vim modal editing, and builds only the
"joe" frontend. The configuration name remains
"joerc" even if the executable is renamed. You can customize JOE by
copying the system "joerc" file to your home directory.</p>

<p>Here is a basic screen shot of JOE running in a Cygwin console:</p>
![screen capture](http://joe-editor.sourceforge.net/capture.gif)

<p>Here is a screen shot showing several windows- the first has some example
double-wide characters, the second is the same buffer as the first, but in
hex-dump view mode, the third is a shell window and the fourth shows a
selected rectangular block of numbers and their sum:</p>

![elaborate screen capture](http://joe-editor.sourceforge.net/elaborate.gif)

### JOE has the following features:

* Multi-file search and replace- file list is either given on command line or by a UNIX command (grep/find) run from within JOE.

* Mouse support, including wheel (works best when using xterm).  The mouse can resize windows, scroll windows, select and paste text, and select menu entries.

* Context display on status line: allows you to see name of function cursor is in.

* UTF-8 support, optional auto-detect of UTF-8 files.

* Syntax highlighting for more than 40 languages.

* Hexadecimal edit mode.  Use JOE as a disk editor: joe -overwrite -hex /dev/hda1,0,512 (edit first sector of /dev/hda1).

* Non-destructive editing of binary files even when handling MS-DOS or UNIX line endings.

* Swap file allows editing files larger than memory.

* Context sensitive on-line help.

* Bash-like TAB completion and history for all prompts, or jump into the
completion menu and use it to traverse the file system.

* Complete word in edit buffer by hitting ESC Enter (uses other words in
buffer for dictionary).

* EMACS-compatible file locks and file modification checking.

* Shell windows.

* Multiple-windows onto same or different files.

* Compile and step through errors or Grep and step through finds.

* Goto matching character delimiter "() [] {} <>" which skips comments and
quoted matter.

* Goto matching word delimiter, including XML tags and C preprocessor
directives.

* Ctrl-arrow key block selection.

* Search and replace system, including regular expression and optional
incremental search.  Regular expression key for matching balanced C
expressions.

* Tags file search (tab completion at tags search prompt uses tags file as
database).

* Spell check commands which invoke aspell or ispell.  Language for aspell
can be passed through editor.

* Paragraph format which preserves news/mail quoting indentation
characters.

* Unlimited Undo and Redo.

* Yank buffer allows stepping through and insertion of previously deleted
text.

* State file restores history buffers, yank buffer and last file cursor
positions.

* Cursor position history allows you to step through previously visited areas
of a file.

* Multiple interactive keyboard macros.  Macros can be assigned to key
sequences in joerc file.

* Block move/copy/delete/filter.

* Rectangle (columnar) block mode- search and replace can be narrowed to
the rectangular block.  Rectangular blocks can be filtered through UNIX
commands.

* Overtype/Insert modes.

* Indent/Unindent (shift block left or right).

* Auto-indent mode.

* Picture mode for ASCII graphics.

* Line number mode displays line number of each line.

* Powerful scientific calculator with block statistics functions (sum/standard-deviation/count highlighted block of numbers).

* Termcap/Terminfo support allows JOE to use any terminal or terminal emulator.

* Can accept data from a pipe, for example: ls | joe

<p>JOE does not have these features (yet):</p>
<ul>

<li>Vertical windows</li>

<li>Folding</li>

<li>Right to left editing for Hebrew and Arabic</li>

<li>Direct editing of 16-bit character sets such as UCS-16 and BIG5</li>

<li>All encompassing macro language like elisp in GNU-EMACS</li>

<li>Background spell checking, like Microsoft WORD</li>

<li>Highlight all matching words</li>

<li>Automatic unzip/untar</li>

<li>Built-in FTP</li>

<li>X-Window version (use inside a terminal emulator)</li>

<li>Interface to debugger</li>

</ul>

<p>Here are some other editors to consider:</p>
<a href="http://www.gnu.org/software/emacs">http://www.gnu.org/software/emacs</a>
Richard Stallman's powerful LISP-based editor.

<a href="http://www.jedsoft.org/jed">http://www.jedsoft.org/jed</a> John E.
Davis' version of EMACS using the S-Lang language.

<a href="http://www.jasspa.com">http://www.jasspa.com</a> Micro Emacs

<a href="http://www.vile.cx">http://www.vile.cx</a> Paul Fox's vi clone
(built on top of Micro Emacs).  Now maintained by Tom Dickey and others.

<a href="http://www.nano-editor.org">http://www.nano-editor.org</a> An open
source PICO clone.

<a
href="http://www.washington.edu/pine/faq/whatis.html">http://www.washington.edu.pine/faq/whatis.html</a>
PICO: A simple editor built on Micro Emacs.

<a href="http://www.vim.org">http://www.vim.org</a> Bram Moolenaar's vi
clone</a>

<a href="http://elvis.the-little-red-haired-girl.org/whatiselvis/index.html">
http://elvis.the-little-red-haired-girl.org</a> Elvis: A
small vi clone

<a href="http://www.jedit.org">http://www.jedit.org</a> Powerful editor
written in Java

<a href="http://www.nedit.org">http://www.nedit.org</a> X-Windowing System
editor

<a href="http://www.ibiblio.org/mc">http://www.ibiblio.org/mc</a> Midnight
Commander file manager with built-in text editor with highlighting.  Can
browse ZIP and TAR files.
<br>

<a href="http://www.cs.yorku.ca/~oz/wily">http://www.cs.yorku.ca/~oz/wily</a> A
UNIX/X clone of Rob Pike's Plan9 editor ACME.  Originally written by Gary
Capell, but now maintained by Ozan Yigit.  This is an interesting minimalist
IDE.

<a
href="http://www.eclipse.org/downloads">http://www.eclipse.org/downloads</a>
Huge IDE written in Java.  Performs same function as Wily, but is literally
1300 times larger.

<a href="ftp://netlib.bell-labs.com/netlib/research/sam.shar.gz">ftp://netlib.bell-labs.com/netlib/research/sam.shar.gz</a>
UNIX/X port of Rob Pike's Plan9 editor SAM.  This interesting editor
supports multi-file regular expression search &amp; replace with unlimited
undo.

<a href="http://sed.sourceforge.net">http://sed.sourceforge.net</a>
UNIX Stream EDitor.  If you're on UNIX, you already have this editor, but follow
this link to see the amazing things that can be done with it.
