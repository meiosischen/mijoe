# Rust 语法高亮

- 保留 .rs 自动识别，修复 return/yield 引用的缺失 stmt 状态。
- 补齐 async、await、dyn、union 和常用整数、浮点、布尔、字符与字符串类型。
- Rust 语法文件纳入 macOS 构建来源校验。
- 应用构建及签名校验通过；原生 --rust 测试 11 项通过，检查实际终端 RGB 和源文件不变。
- 已覆盖安装，前端、后端及 rust.jsf 与构建 SHA-256 一致。
- 既有语法规则仍是词法高亮，不等同 Rust 编译器或语义分析器。
