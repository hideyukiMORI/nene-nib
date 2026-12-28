# 设置

NeNe Nib 的设置可以通过两种方法更改。一种是按 `Ctrl+,` 打开右侧的“设置”窗格，可以一边查看项目一边用鼠标或键盘更改。另一种是 `:set` 等命令，还可以更改“设置”中没有的项目。本章说明这两种方法的用法，以及主要设置的列表。

> “设置”中没有的项目（如不区分大小写的查找）需要用 `:set` 命令更改。在“标准”模式下，按 `Ctrl+P` 后输入 `:`，也可以使用命令。

## 使用“设置”

| 任务 | 操作 | 结果 |
|---|---|---|
| 打开“设置” | `Ctrl+,`（或在 `F1` 命令列表中选择“设置”） | 在窗口右侧打开“设置”。正文不会被遮住。 |
| 选择项目 | `↑`、`↓`（或 `Tab`） | 所选项目周围显示框。*new in 1.5.0* 列表下方显示所选项目的完整说明（窗口较矮时不显示）。 |
| 打开或关闭 | 按 `Space`，或单击开关 | 立即切换。 |
| 逐个更改值 | `←`、`→` | 配色、字号等的值切换为前一个或后一个值。 |
| 从值的列表中选择 | 单击值，或按 `Enter`、`Space`、`Alt+↓`、`F4` | 打开列表。用 `↑`、`↓` 选择后按 `Enter`，即设为该值。 |
| 转到某一节 | `Ctrl+1` 到 `Ctrl+6` | 转到“显示”“文字”“编辑”“面板”“功能”“语言服务器”各节。 |
| 查找项目 | 在顶部的“搜索设置”中输入文字 | 只保留名称、说明或 `:set` 名称相符的项目。 |
| 恢复为打开时的设置 | 按“还原” | 恢复为打开“设置”时的状态。 |
| 关闭 | `Esc`、`Ctrl+,`、“关闭”、✕，或单击“设置”以外的位置 | 关闭并保存设置。 |

<!-- 画面：“设置”整体的截图（稍后补充） -->

- 更改的设置会立即反映在界面上。保存是在关闭时进行的。
- 单击正文、输入文字或切换标签页时，“设置”也会关闭并保存。在正文上滚动鼠标滚轮，以及按住 `Ctrl` 滚动滚轮时，不会关闭。
- 查找项目期间，`Space` 会作为查找文字中的空格输入。
- 值的列表最多显示 10 行，当前值带有 ✓。按 `Esc`、`Alt+↑`、`F4` 只关闭列表。按 `Tab` 会确定所选的值并关闭列表。输入值的首字符，会跳到以该字符开头的值。

### 节和项目

| 节 | 项目 |
|---|---|
| 显示 | 配色、显示语言、操作提示、缩进参考线及其颜色和宽度、不可见字符及各类标记、闲置动画及其种类 |
| 文字 | 字体（字体名称。仅显示）、字号 |
| 编辑 | 自动换行、自动缩进、光标动画、光标动画时间、输入火花、幽灵文本、输入时补全、输入时补全（Vim）、拖动所选文字、补全代码片段、补全自动导入、Vim 模式按键、Vim 模式按键列表（1.5.0 起）、编辑缩进宽度、缩进（空格 / Tab）、制表符宽度、Vim 复制粘贴使用 Windows 剪贴板 |
| 面板 | 资源管理器（显示在窗口左侧、以树形显示文件的栏。与 Windows 的文件资源管理器不同）、`Ctrl+P` 的预览（“查找面板的预览”）、窗格调整幅度、“Vim 的 Ctrl-w 幅度” |
| 功能 | 匹配括号高亮（始终开启）、缩略图、语言服务器（LSP） |
| 语言服务器 | 各语言的语言服务器（在“语言服务器”一章中说明） |

### 对速度的影响

“功能”一节的上方显示“当前设置下每次按键的估计耗时”。该值是指从按一次键到显示在界面上所需时间的估计值。它是在开发者电脑上测得的基准时间上，加上已开启功能所需的时间。功能的各行用 ● 的数量表示对速度影响的大小。● 的数量也是根据在开发者电脑上测得的数字决定的，并非在你的电脑上测得的时间。

可以用下方的 3 个按钮一次性切换多个功能。

| 按钮 | 结果 |
|---|---|
| 速度优先 | 只开启不影响速度的功能。 |
| 推荐 | 只开启对速度影响小的功能。默认为此状态。 |
| 全部开启 | 开启所有功能。 |

## 使用 `:set` 命令

输入命令的位置因模式而异。

| 模式 | 输入方法 |
|---|---|
| “Vim”模式 | 在 NORMAL 下按 `:`，窗口底部会显示 `:`。接着输入 `set ignorecase` 这样的内容并按 `Enter`。 |
| “标准”模式 | 按 `Ctrl+P` 后输入 `:`，会显示命令列表。接着输入 `set ignorecase` 这样的内容，列表会缩小范围，然后按 `Enter`。 |

`Ctrl+P` 的 `:` 列表在“Vim”模式下也可以使用。即使没有记住所有命令，只要输入 `:set`，就会列出可用的命令。`:set scrolloff=3` 这样带值的命令，也可以直接输入并按 `Enter` 使用。以 `=` 结尾的候选（需要值的设置，例如 `:set root=` 和 `:set clipboard=`）只在列表中选中时不会执行，而是把这段文字放进输入行，光标停在 `=` 之后。输入值后按 `Enter` 执行；想让值为空时，直接再按一次 `Enter`。

- 在“Vim”模式的 `:` 行中，可以用 `Tab`、`Shift+Tab` 补全命令和主题名称。按 `Esc` 取消输入。
- 像 `:set ignorecase?` 这样在末尾加 `?`，会显示当前值。
- 像 `:set ignorecase&` 这样在末尾加 `&`，会恢复为默认值。
- 可以像 `:set ic scs` 这样，在一行中并列写 2 个以上的设置。
- 许多设置也可以使用 `ic`（`ignorecase`）这样与 Vim 相同的简写名称。
- `:set` 命令立即生效。需要保存的设置会当场保存。

## 不区分大小写查找

默认情况下，查找时区分大小写。要不区分大小写查找，请打开 `ignorecase`。此设置在“设置”界面和 `F1` 命令列表中都没有，需要用命令更改。

### 在“标准”模式下更改

1. 按 `Ctrl+P`。
2. 输入 `:set ignorecase`。列表中会保留“set ignorecase”。
3. 按 `Enter`。

这样，`Ctrl+F`、`F3`、`Shift+F3` 以及 `Ctrl+H` 替换中查找的文字就不再区分大小写。要恢复时，按同样的步骤选择 `:set noignorecase`。

### 在“Vim”模式下更改

在 NORMAL 下输入 `:set ignorecase`（简写为 `:set ic`）并按 `Enter`。`/`、`?`、`n`、`N` 的查找就不再区分大小写。要恢复时输入 `:set noignorecase`（`:set noic`）。

### 仅在输入大写字母时区分（smartcase）

在 `ignorecase` 的基础上再打开 `smartcase`（简写为 `scs`），则只有当查找文字中含有大写字母时才区分大小写。例如，`nib` 与 `Nib` 和 `NIB` 都匹配，而 `Nib` 只与 `Nib` 匹配。`smartcase` 只在 `ignorecase` 打开时才起作用。

| 查找的文字 | 仅 `ignorecase` | `ignorecase` 和 `smartcase` |
|---|---|---|
| `nib` | 与 `nib`、`Nib`、`NIB` 匹配 | 与 `nib`、`Nib`、`NIB` 匹配 |
| `Nib` | 与 `nib`、`Nib`、`NIB` 匹配 | 只与 `Nib` 匹配 |

两者都会保存，下次启动时仍然有效。`Ctrl+Shift+F` 的项目搜索不受此设置影响，始终不区分大小写查找输入的文字。

## 主要设置列表

在“‘设置’中的项目”列中有名称的设置，也可以在“设置”界面中更改。

### 查找

| 任务 | 命令 | “设置”中的项目 | 默认值 |
|---|---|---|---|
| 不区分大小写查找 | `:set ignorecase`（`ic`） | 无 | 关闭 |
| 仅在输入大写字母时区分 | `:set smartcase`（`scs`） | 无 | 关闭 |
| 在“Vim”模式的查找中，为所有找到的位置着色 | `:set hlsearch`（`hls`）、`:set nohlsearch` | 无 | 开启 |
| 在“Vim”模式的查找中，输入过程中就显示找到的位置 | `:set incsearch`（`is`）、`:set noincsearch` | 无 | 开启 |
| 在“Vim”模式的查找中，查找到文档末尾后返回开头继续查找 | `:set wrapscan`（`ws`）、`:set nowrapscan` | 无 | 开启 |

### 显示

| 任务 | 命令 | “设置”中的项目 | 默认值 |
|---|---|---|---|
| 长行自动换行 | `:set wrap`、`:set nowrap` | 自动换行 | 开启 |
| 以距光标所在行的行数显示行号 | `:set relativenumber`（`rnu`） | 无 | 关闭 |
| 在光标上下始终保留 N 行可见 | `:set scrolloff=3`（`so=3`） | 无 | 0 |
| 在空文档和状态栏中显示操作提示 | `:set guide`、`:set noguide` | 操作提示 | 开启 |
| 更改界面语言 | `:set language=ja`、`en`、`zh-hans`、`system` | 显示语言 | 跟随 Windows |
| 更改主题 | `:colorscheme 名称` | 配色 | 跟随 Windows |
| 更改字号 | `:set fontsize=18` | 字号 | 13.5 pt |
| 更改字体 | `:set guifont=名称`（同时更改字号时加 `:h字号`） | 无（“字体”仅显示） | Cascadia Code |
| 在左侧显示资源管理器 | `:set explorer`、`:set noexplorer` | 资源管理器 | 关闭 |
| 在文本上用标记显示换行、Tab、全角空格和空格（1.3.0 起） | `:set list`、`:set nolist` | 不可见字符 | 关闭 |
| 选择显示哪些种类的标记 | `:set listeol`（换行）、`:set listtab`（Tab）、`:set listwidespace`（全角空格），都可以像 `:set nolisttab` 这样加 `no` 关闭 | 换行标记、Tab 标记、全角空格标记 | 开启 |
| 选择空格在哪里显示标记 | `:set listspace=trail`、`all`、`none` | 空格标记 | 仅行尾（`trail`） |

### 编辑与功能

| 任务 | 命令 | “设置”中的项目 | 默认值 |
|---|---|---|---|
| 在“Vim”模式下换行时，沿用上一行的缩进 | `:set autoindent`（`ai`） | 自动缩进 | 关闭 |
| 使用语言服务器 | `:set lsp`、`:set nolsp` | 语言服务器（LSP） | 关闭 |
| 设置“Vim”模式下的 `>` `<` 以及“标准”模式下的 `Tab` `Shift+Tab`（用空格缩进时）移动缩进的列数（“标准”模式 1.4.0 起；在“设置”中为 1 到 16，`:set` 还可以设为 0（跟随制表符宽度）或更大的值，1.4.0 起） | `:set shiftwidth=4`（`sw=4`） | 编辑缩进宽度 | 8 |
| 在“Vim”模式下以及“标准”模式下按 `Tab` 键时，用空格而不是制表符写缩进（1.4.0 起） | `:set expandtab`（`et`）、`:set noexpandtab` | 缩进（空格 / Tab） | 关闭（Tab） |
| 设置制表符的宽度（两种模式；在“设置”中为 1 到 16，`:set` 为 1 到 9999；只改一个文件时用 `:setlocal ts=4`；1.5.0 起） | `:set tabstop=4`（`ts=4`） | 制表符宽度 | 8 |
| 在“Vim”模式下，`>` `<` 把缩进对齐到 `shiftwidth` 的倍数（1.4.0 起） | `:set shiftround`（`sr`） | 无 | 关闭 |
| 在“Vim”模式下，按 C 的写法设置新行的缩进（1.4.0 起） | `:set smartindent`（`si`） | 无 | 关闭 |
| 在“Vim”模式下，INSERT 中 `Tab` 和 `Backspace` 停止的宽度（0 表示不使用，负值跟随 `shiftwidth`，1.4.0 起） | `:set softtabstop=4`（`sts`） | 无 | `0` |
| 在“Vim”模式下，选择在行首、行尾移到相邻行的键（1.4.0 起） | `:set whichwrap=b,s`（`ww`） | 无 | `b,s` |
| 在“Vim”模式的复制和粘贴中使用 Windows 剪贴板 | `:set clipboard=unnamed`、`:set clipboard=`（关闭） | Vim 复制粘贴使用 Windows 剪贴板 | 开启（1.4.0 起） |
| 在“Vim”模式下，在状态栏右侧显示未完成的按键和 VISUAL 选区的大小（*new in 1.5.0*） | `:set showcmd`（`sc`）、`:set noshowcmd` | 显示未完成的按键 | 开启 |
| 在“Vim”模式下用 `J` 和 `:j` 连接行时，在句末（`.` `!` `?`）后插入 2 个空格；`nojoinspaces` 时插入 1 个（*new in 1.5.0*） | `:set joinspaces`（`js`）、`:set nojoinspaces` | 无 | 开启 |
| 在行尾淡色显示补全列表中按 `Tab` 将插入的文字（1.4.0 起） | `:set ghosttext`、`:set noghosttext` | 幽灵文本 | 开启 |
| 开始输入名称时打开补全列表（“标准”模式，语言服务器运行的文档；注释和字符串中不打开，1.4.0 起） | `:set quicksuggest`、`:set noquicksuggest` | 输入时补全 | 开启 |
| 在“Vim”模式的 INSERT 中做同样的事（1.4.0 起） | `:set quicksuggestvim`、`:set noquicksuggestvim` | 输入时补全（Vim） | 关闭 |
| 用鼠标拖动所选文字来移动，松开时按住 `Ctrl` 则复制（“标准”模式，1.4.0 起） | `:set dragdrop`、`:set nodragdrop` | 拖动所选文字 | 开启 |
| 将语言服务器补全的代码片段作为待填位置插入，用 `Tab` 和 `Shift+Tab` 在位置之间移动（1.4.0 起） | `:set snippets`、`:set nosnippets` | 补全代码片段 | 开启 |
| 光标前的词与自定义代码片段的 prefix 相同时，按 `Tab` 展开（“标准”模式，1.4.0 起） | `:set snippettab`、`:set nosnippettab` | 用 Tab 展开代码片段 | 开启 |
| 在“Vim”模式的 INSERT 中做同样的事（1.4.0 起） | `:set snippettabvim`、`:set nosnippettabvim` | 用 Tab 展开代码片段（Vim） | 关闭 |
| 在 HTML、XML、PHP 中用按键（“标准”模式的 `Tab` 和 `Ctrl+E`、“Vim”模式 INSERT 中的 `Ctrl+Y ,`，选择“使用 Windows 按键”时为 `Ctrl+E`）展开 Emmet 缩写。关闭后仍可从 `F1` 列表展开（*new in 1.5.0*） | `:set emmet`、`:set noemmet` | 用按键展开 Emmet | 开启 |
| 在“标准”模式下也用 `Tab` 展开。关闭后按键只有 `Ctrl+E`（*new in 1.5.0*） | `:set emmettab`、`:set noemmettab` | 用 Tab 展开 Emmet | 开启 |
| 在 Markdown 文档中也用按键展开（*new in 1.5.0*） | `:set emmetmarkdown`、`:set noemmetmarkdown` | 在 Markdown 中使用 Emmet | 关闭 |
| `Tab` 只展开行首或 `>` 之后的元素名、别名和含符号的缩写（*new in 1.5.0*） | `:set emmetstrict`、`:set noemmetstrict` | 严格的 Emmet Tab | 关闭 |
| 显示补全列表时，含符号的缩写（如 `ul>li`）之后的 `Tab` 展开 Emmet（*new in 1.5.0*） | `:set emmetfirst`、`:set noemmetfirst` | Emmet 优先于补全 | 关闭 |
| 在 `.jsx` 和 `.tsx` 文档中也用按键以 JSX 形式（`className`、`htmlFor`）展开（*new in 1.5.0*） | `:set emmetjsx`、`:set noemmetjsx` | 在 JSX 和 TSX 中使用 Emmet | 关闭 |
| 在 `.vue` 文档的模板中也用按键展开（`Tab` 在 `<script>`、`<style>` 内不展开，*new in 1.5.0*） | `:set emmetvue`、`:set noemmetvue` | 在 Vue 中使用 Emmet | 开启 |
| 在 `.svelte` 文档的标记中也用按键展开（同上，*new in 1.5.0*） | `:set emmetsvelte`、`:set noemmetsvelte` | 在 Svelte 中使用 Emmet | 开启 |
| 在 HTML、XML、PHP 中，输入 `>` 完成开始标签时插入结束标签，输入 `</` 时补全未关闭的标签名（“标准”模式和“Vim”模式的 INSERT，*new in 1.5.0*） | `:set closetag`、`:set noclosetag` | 自动插入结束标签 | 开启 |
| 确认补全时，一并应用候选附带的其他编辑（例如文件开头的 import），撤销一次即可一起撤回。关闭时，带有其他编辑的候选不出现在列表中（1.4.0 起） | `:set autoimport`、`:set noautoimport` | 补全自动导入 | 开启 |
| 其他应用改写了文件且没有未保存的更改时，不询问直接重新载入；关闭时保存仍会询问（1.4.0 起） | `:set autoread`、`:set noautoread` | 重新载入外部更改 | 开启 |

这里列出的设置会保存，下次启动时仍然有效。但以下 4 个设置不会保存，下次启动时会恢复为默认值。

- `hlsearch`
- `incsearch`
- `wrapscan`
- `joinspaces`

- 以下 22 个设置（`showcmd`、`ghosttext`、`quicksuggest`、`quicksuggestvim`、`dragdrop`、`snippets`、`snippettab`、`snippettabvim`、`emmet`、`emmettab`、`emmetmarkdown`、`emmetstrict`、`emmetfirst`、`emmetjsx`、`emmetvue`、`emmetsvelte`、`closetag`、`autoimport`、`autoread`、`typewriter`、`typewriter_office`、`typewriter_electric`）保存在设置文件的 `features=` 行中。只有与默认值不同时才会写入：默认开启的设置被关闭时，在名称前加 `no_`（如 `features=no_dragdrop`），`quicksuggestvim`、`snippettabvim`、`emmetmarkdown`、`emmetstrict`、`emmetfirst`、`emmetjsx`、`typewriter`、`typewriter_office`、`typewriter_electric` 在开启时写入。
- `scrolloff` 是 0 到 999 的数字，在“标准”模式和“Vim”模式下都起作用。
- `autoindent` 在“Vim”模式的 INSERT 中换行时，以及 `o`、`O`、`cc`、`S` 时起作用。
- 主题、字号、字体、自动换行、行号和特效的设置，在“主题与外观”一章中说明。
- 显示语言也可以在 `F1` 命令列表中通过“选择显示语言”更改。输入 `:set language?`，会显示当前设置和实际使用的语言。
- 不能使用 `:set number` 和 `:set nonumber`。行号始终显示。

## 记住窗口的位置和大小

- 关闭窗口时，会记住窗口的位置、大小和是否最大化，下次启动时在同一位置打开。默认开启。
- 输入 `:set norestorewindow`（或 `:set norsw`）停止记住，输入 `:set restorewindow` 恢复。也可以在 `F1` 命令列表中通过“记住窗口位置和大小”切换。切换会立即保存。
- 如果无法按原来的位置或大小放置窗口（例如拔掉了显示器或更改了屏幕分辨率），窗口会在屏幕中央打开（关闭时为最大化的，则以最大化打开）。
- 记录保存在 `%LOCALAPPDATA%\NeNeNib` 的 `window.v1` 中。同时打开两个窗口时，保留最后关闭的窗口的位置。

## 全屏显示

- 按 `F11`（“标准”模式和“Vim”模式均可）可让窗口铺满整个显示器。再按一次 `F11` 即可恢复原来的位置和大小；原来是最大化的，则恢复为最大化。也可以在 `F1` 命令列表中通过“切换全屏显示”切换。
- 全屏期间，标签栏、状态栏和资源管理器仍然显示。
- 双击标签栏的空白处，或单击标签栏右侧的 □，也可以恢复。按 `Esc` 不会恢复。全屏期间无法拖动边缘或标签栏来改变窗口大小或位置。
- 最小化后再恢复，仍然是全屏。移到其他显示器时，会铺满该显示器。
- 打开“设置”面板或右键菜单时，`F11` 不起作用（请先关闭）。
- 如果在全屏期间拔下了原来的显示器或降低了分辨率，导致原来的位置和大小无法放入屏幕，恢复时窗口会以默认大小显示在当前屏幕的中央。
- 在全屏状态下关闭窗口时，会记住进入全屏之前的位置和大小。下次启动不会以全屏开始。

## Zen 模式

- 在 `F1` 的列表中选择“切换 Zen 模式”（“标准”模式和“Vim”模式均可），会隐藏标签栏、状态栏、行号、资源管理器和缩略图，并将正文以 80 列的宽度显示在窗口中央。窗口较窄时，宽度为左右各留少许空白后的宽度。
- 底部只保留一行小字：Vim 模式下的模式名、光标所在行（“第 5 行”）以及录制宏时的标记。行号右侧显示文档的字数（“2,184 字”，不计换行）。超过 1 MiB 的文档不显示字数。保存、搜索命中等提示，以及 `:` 和 `/` 的输入行，也显示在同一位置。
- 再次选择“切换 Zen 模式”，或连续按两次不起作用的 `Esc`，即可恢复（Vim 模式下为没有等待中命令的 NORMAL 的 `Esc`，“标准”模式下为没有选择时的 `Esc`。中间按了其他键或点击鼠标，会重新计数）。按住 `Esc` 时的自动连按不算作第二次。退出 INSERT 的 `Esc` 也不计数，因此在 INSERT 中连续按两次 `Esc` 仍保持 Zen 模式。
- 窗口分为两栏时，只显示正在操作的一栏。恢复后仍保持分栏。只显示 Markdown 预览时，预览以同样的宽度显示。
- 隐藏期间，资源管理器和缩略图的设置不会改变。恢复后照原样显示。Zen 模式下，移到资源管理器的 `Ctrl+Shift+E` 也不起作用。
- 拖动窗口上端（原标签栏的高度）可以移动窗口。关闭和最大化请使用 `Alt+F4`、`Win+↑`，或先退出 Zen 模式。
- Zen 模式与全屏（`F11`）分别切换。两者同时使用时，正文显示在整个显示器的中央。
- Zen 模式不会保存。下次启动总是以通常的布局开始。

## 设置的保存

- 在“设置”中更改的设置，会在关闭“设置”时保存。
- 用 `:set` 或 `:colorscheme` 更改的设置，会当场保存。
- 无法保存时，会显示一行消息。如果在关闭“设置”时未能保存，会在关闭窗口时再次保存。
- 设置保存在 `%LOCALAPPDATA%\NeNeNib` 中的 `settings.v9` 中。其位置在“安装与首次启动”一章的末尾说明。

## 手写的自定义文件 `.nibrc` *new in 1.5.0*

放一个文本文件，写上与 `:set`、`:map` 在 `:` 后输入的相同的行，NeNe Nib 每次启动时都会把它叠加在设置之上（用法接近 Vim 的 `vimrc`）。

- 位置是 `%USERPROFILE%\.nibrc`（用户文件夹的正下方）。只有它不存在时，才读取 `%USERPROFILE%\.config\nib\nibrc`。两者都存在时，只读取用户文件夹正下方的那一个。
- 每行写一个命令，与在 `:` 后输入的形式相同。行首的 `:` 可有可无。

```vim
" 以 " 开头的行是注释
set nowrap
set scrolloff=5
set sw=4 et
colorscheme desert
let mapleader=","
nnoremap <leader>w :w<CR>
```

- 可以写 `set`、`colorscheme`、`map` 系列（`nnoremap` 等）和 `let mapleader` 的行。每个打开的文档各自的值（如 `fileformat`）、是否记住窗口（`restorewindow`）以及 `w`、`q` 等命令不能写。`setlocal` 按 `set` 读取（不会成为单个文件的值）。
- 只在启动时读取一次，在显示第一个画面之后、处理任何按键之前读取。运行期间用其他程序修改文件，要到下次启动才生效。
- 有错误的行会被跳过，其余的行照常生效。状态栏会显示第一个出错的行号、原因（有相近的名称时会提示）以及另外跳过的行数。
- 编码为 UTF-8（可以带 BOM；换行用 CRLF 或 LF 都可以）。大小上限为 64 KiB。
- 用 F1 列表中的“打开自定义”可以打开正在生效的 `.nibrc`。两者都没有时，会以用户文件夹正下方的 `.nibrc` 为名，打开写有说明和示例的模板（保存时才创建文件）。
- 打开 `.nibrc` 时，有错误的行会带波浪线，状态栏显示错误和警告的数量。把光标放在波浪线上会显示原因。用 F8 / Shift+F8（Vim 的 `]d` `[d`）可以移到下一个或上一个错误。输入后停下手来，稍等片刻就会重新检查。
- 在 NeNe Nib 中保存正在生效的 `.nibrc` 时，无需重新启动即可立即生效，并同时保存到 `settings.v9`。只要还有错误的行就不会保存：光标会移到第一个错误处，状态栏显示行号和原因（只有警告时仍会保存）。随时可以用其他文件名保存。
- 用 `:set`、`:map` 或“设置”更改设置时，如果 `.nibrc` 中有该设置的行，也会一并改写那一行的值。注释和其他行保持不变，没有对应行的设置不会添加。用 `:setlocal` 只为一个文件更改的值不会写入。无法改写时会显示行号（下次启动时恢复为 `.nibrc` 的值）。
- 在“设置”中，由 `.nibrc` 的行决定的设置，名称旁边会显示 `.nibrc:12` 这样的小标签。点击它即可打开那一行。
- 由 `.nibrc` 的行设定的映射不能用 `:unmap` 取消。请删除所显示行号的那一行。
- 关闭仍有错误的标签页或窗口时，请选择“返回修改”或“放弃更改并关闭”。
- 启动时既不改写 `settings.v9` 也不改写 `.nibrc`。启动后用 `:set` 或“设置”更改设置时，会把当时生效的值（包括 `.nibrc` 叠加的值）保存到 `settings.v9`。

## 深入了解：设置文件与旧版本

- 没有 `settings.v9` 时，会依次读取旧版本的设置文件：1.4.0 的 `settings.v8`、1.3.0 的 `settings.v7`、1.2.0 的 `settings.v6`、1.1.0 的 `settings.v5`、1.0.0 的 `settings.v4`。读取的旧文件不会改写，第一次更改设置时会创建 `settings.v9`。此时，如果读取的是 `settings.v6` 或更旧的文件，不可见字符的 4 种标记（换行、Tab、全角空格、空格）的初始值依次为开启、开启、开启、仅行尾；如果读取的是 `settings.v7` 或更旧的文件，Vim 缩进、`whichwrap` 和剪贴板的初始值为：缩进宽度 8、不用空格、`smartindent` 关闭、`whichwrap=b,s`、使用 Windows 剪贴板（开启）。Tab 宽度和“Vim”模式首次提问的回答的初始值为 8 和“尚未询问”（回答目前只保存）。
- 创建 `settings.v9` 后，如果在 1.4.0 中更改设置，该更改会写入 `settings.v8`，因此不会反映到 1.5.0 中。反之亦然，1.3.0 与更新的版本之间、1.2.0 与更新的版本之间、1.1.0 与更新的版本之间也一样。
- 设置文件的大小上限为 16 KiB。
- 如果设置文件已损坏，会显示消息并以原设置启动，在修正并重新启动之前不会保存设置。
- 用“Vim”模式的 `:map` 创建的按键映射，也保存在 `settings.v9` 中。

下一章“[大文件与字符编码](09-large-files-and-encodings.md)”将说明大文件以及 Shift_JIS 等字符编码的处理。
